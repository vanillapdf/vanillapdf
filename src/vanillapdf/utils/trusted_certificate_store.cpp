#include "precompiled.h"

#include "utils/trusted_certificate_store.h"
#include "utils/crypto_utils.h"
#include "utils/exceptions.h"

#include <fstream>
#include <filesystem>

#if VANILLAPDF_FEATURE_ENCRYPTION
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>
#include <openssl/pem.h>
#include <openssl/bio.h>
#include <openssl/err.h>
#endif

namespace vanillapdf {

class TrustedCertificateStore::TrustedCertificateStoreImpl {
public:
    TrustedCertificateStoreImpl();
    ~TrustedCertificateStoreImpl();

    void AddCertificateFromPEM(const Buffer& pem_data);
    void AddCertificateFromDER(const Buffer& der_data);
    void AddCrlFromPEM(const Buffer& pem_data);
    void AddCrlFromDER(const Buffer& der_data);
    void LoadFromDirectory(const std::string& directory_path);
    void LoadSystemDefaults();

#if VANILLAPDF_FEATURE_ENCRYPTION
    X509_STORE* GetNativeHandle() const;

private:
    void AddCrl(X509_CRL* crl);

    X509_STORE* m_store = nullptr;
#endif
};

#pragma region Forwards

TrustedCertificateStore::TrustedCertificateStore() {
    m_impl = make_unique<TrustedCertificateStoreImpl>();
}

TrustedCertificateStore::~TrustedCertificateStore() = default;

void TrustedCertificateStore::AddCertificateFromPEM(const Buffer& pem_data) {
    m_impl->AddCertificateFromPEM(pem_data);
}

void TrustedCertificateStore::AddCertificateFromDER(const Buffer& der_data) {
    m_impl->AddCertificateFromDER(der_data);
}

void TrustedCertificateStore::AddCrlFromPEM(const Buffer& pem_data) {
    m_impl->AddCrlFromPEM(pem_data);
}

void TrustedCertificateStore::AddCrlFromDER(const Buffer& der_data) {
    m_impl->AddCrlFromDER(der_data);
}

void TrustedCertificateStore::LoadFromDirectory(const std::string& directory_path) {
    m_impl->LoadFromDirectory(directory_path);
}

void TrustedCertificateStore::LoadSystemDefaults() {
    m_impl->LoadSystemDefaults();
}

#if VANILLAPDF_FEATURE_ENCRYPTION
X509_STORE* TrustedCertificateStore::GetNativeHandle() const {
    return m_impl->GetNativeHandle();
}
#endif

#pragma endregion

// Implementation

#if VANILLAPDF_FEATURE_ENCRYPTION

TrustedCertificateStore::TrustedCertificateStoreImpl::TrustedCertificateStoreImpl() {
    CryptoUtils::EnsureInitialized();

    m_store = X509_STORE_new();
    if (!m_store) {
        LOG_ERROR_AND_THROW(CryptoErrorException,"Failed to create X509_STORE");
    }
}

TrustedCertificateStore::TrustedCertificateStoreImpl::~TrustedCertificateStoreImpl() {
    if (m_store) {
        X509_STORE_free(m_store);
        m_store = nullptr;
    }
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCertificateFromPEM(const Buffer& pem_data) {
    BIO* bio = BIO_new_mem_buf(pem_data.data(), ValueConvertUtils::SafeConvert<int>(pem_data.size()));
    if (!bio) {
        LOG_ERROR_AND_THROW(CryptoErrorException,"Failed to create BIO from PEM data");
    }

    SCOPE_GUARD([bio]() { BIO_free(bio); });

    X509* cert = PEM_read_bio_X509(bio, nullptr, nullptr, nullptr);
    if (!cert) {
        LOG_ERROR_AND_THROW(CryptoErrorException,"Failed to parse PEM certificate");
    }

    SCOPE_GUARD([cert]() { X509_free(cert); });

    int result = X509_STORE_add_cert(m_store, cert);

    if (result != 1) {
        // Ignore duplicate certificate errors
        unsigned long err = ERR_peek_last_error();
        if (ERR_GET_REASON(err) != X509_R_CERT_ALREADY_IN_HASH_TABLE) {
            std::string error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException,"Failed to add PEM certificate to store: {}", error);
        }
    }
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCertificateFromDER(const Buffer& der_data) {
    const unsigned char* data_ptr = reinterpret_cast<const unsigned char*>(der_data.data());
    X509* cert = d2i_X509(nullptr, &data_ptr, ValueConvertUtils::SafeConvert<long>(der_data.size()));

    if (!cert) {
        LOG_ERROR_AND_THROW(CryptoErrorException,"Failed to parse DER certificate");
    }

    SCOPE_GUARD([cert]() { X509_free(cert); });

    int result = X509_STORE_add_cert(m_store, cert);

    if (result != 1) {
        // Ignore duplicate certificate errors
        unsigned long err = ERR_peek_last_error();
        if (ERR_GET_REASON(err) != X509_R_CERT_ALREADY_IN_HASH_TABLE) {
            std::string error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException,"Failed to add DER certificate to store: {}", error);
        }
    }
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCrlFromPEM(const Buffer& pem_data) {
    int pem_data_size = ValueConvertUtils::SafeConvert<int>(pem_data.size());
    BIO* bio = BIO_new_mem_buf(pem_data.data(), pem_data_size);
    if (!bio) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to create BIO from PEM data");
    }

    SCOPE_GUARD([bio]() { BIO_free(bio); });

    // Reads every PEM block, the data can hold several CRLs, for example of the root and of the intermediate.
    // A damaged block fails the whole read, so either all CRLs are added or none.
    STACK_OF(X509_INFO)* pem_items = PEM_X509_INFO_read_bio(bio, nullptr, nullptr, nullptr);
    if (!pem_items) {
        std::string error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to parse PEM CRL data: {}", error);
    }

    SCOPE_GUARD([pem_items]() { sk_X509_INFO_pop_free(pem_items, X509_INFO_free); });

    types::size_type crl_count = 0;
    int pem_item_count = sk_X509_INFO_num(pem_items);
    for (int i = 0; i < pem_item_count; ++i) {
        X509_INFO* pem_item = sk_X509_INFO_value(pem_items, i);

        // A certificate or a key in the same data, not a CRL
        if (pem_item->crl == nullptr) {
            continue;
        }

        AddCrl(pem_item->crl);
        crl_count += 1;
    }

    if (crl_count == 0) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "PEM data contains no CRL");
    }
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCrlFromDER(const Buffer& der_data) {
    const unsigned char* data_ptr = reinterpret_cast<const unsigned char*>(der_data.data());
    long der_data_size = ValueConvertUtils::SafeConvert<long>(der_data.size());
    X509_CRL* crl = d2i_X509_CRL(nullptr, &data_ptr, der_data_size);
    if (!crl) {
        std::string error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to parse DER CRL: {}", error);
    }

    SCOPE_GUARD([crl]() { X509_CRL_free(crl); });

    AddCrl(crl);
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCrl(X509_CRL* crl) {
    // The store takes its own reference, the caller frees its one
    int result = X509_STORE_add_crl(m_store, crl);
    if (result != 1) {
        std::string error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to add CRL to store: {}", error);
    }
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::LoadFromDirectory(const std::string& directory_path) {

    int result = X509_STORE_load_locations(m_store, nullptr, directory_path.c_str());
    if (result != 1) {
        LOG_ERROR_AND_THROW(CryptoErrorException,"Failed to load certificates from directory: {}", directory_path);
    }
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::LoadSystemDefaults() {
    int result = X509_STORE_set_default_paths(m_store);
    if (result != 1) {
        LOG_ERROR_AND_THROW(CryptoErrorException,"Failed to load system default certificates");
    }
}

X509_STORE* TrustedCertificateStore::TrustedCertificateStoreImpl::GetNativeHandle() const {
    return m_store;
}

#else

// Stub implementation when OpenSSL is not available

TrustedCertificateStore::TrustedCertificateStoreImpl::TrustedCertificateStoreImpl() {
    LOG_ERROR_AND_THROW(CryptoErrorException,"TrustedCertificateStore requires OpenSSL support");
}

TrustedCertificateStore::TrustedCertificateStoreImpl::~TrustedCertificateStoreImpl() = default;

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCertificateFromPEM(const std::string&) {
    LOG_ERROR_AND_THROW(CryptoErrorException,"TrustedCertificateStore requires OpenSSL support");
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCertificateFromDER(const Buffer&) {
    LOG_ERROR_AND_THROW(CryptoErrorException,"TrustedCertificateStore requires OpenSSL support");
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCrlFromPEM(const Buffer&) {
    LOG_ERROR_AND_THROW(CryptoErrorException, "TrustedCertificateStore requires OpenSSL support");
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::AddCrlFromDER(const Buffer&) {
    LOG_ERROR_AND_THROW(CryptoErrorException, "TrustedCertificateStore requires OpenSSL support");
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::LoadFromDirectory(const std::string&) {
    LOG_ERROR_AND_THROW(CryptoErrorException,"TrustedCertificateStore requires OpenSSL support");
}

void TrustedCertificateStore::TrustedCertificateStoreImpl::LoadSystemDefaults() {
    LOG_ERROR_AND_THROW(CryptoErrorException,"TrustedCertificateStore requires OpenSSL support");
}

#endif

} // vanillapdf
