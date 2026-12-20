#ifndef _TRUSTED_CERTIFICATE_STORE_H
#define _TRUSTED_CERTIFICATE_STORE_H

#include "utils/utils_fwd.h"
#include "utils/unknown_interface.h"
#include "utils/buffer.h"
#include "utils/crypto_utils.h"

#include <string>
#include <string_view>
#include <memory>

namespace vanillapdf {

/**
* \class TrustedCertificateStore
* \brief Collection of trusted certificates for signature verification
*
* This class manages a collection of trusted X.509 certificates used
* to validate certificate chains during signature verification.
*/
class TrustedCertificateStore : public IUnknown {
public:
    TrustedCertificateStore();
    ~TrustedCertificateStore();

    /**
    * \brief Add a certificate from PEM format
    * \param pem_data PEM-encoded certificate data
    */
    void AddCertificateFromPEM(const Buffer& pem_data);

    /**
    * \brief Add a certificate from DER format
    * \param der_data DER-encoded certificate data
    */
    void AddCertificateFromDER(const Buffer& der_data);

    /**
    * \brief Add a certificate revocation list from PEM format
    * \param pem_data PEM-encoded CRL data, one or more CRLs
    *
    * The CRL is used only when SignatureVerificationSettings::SetCheckRevocationFlag
    * is set. Its signature and validity period are checked at that time.
    */
    void AddCrlFromPEM(const Buffer& pem_data);

    /**
    * \brief Add a certificate revocation list from DER format
    * \param der_data DER-encoded CRL data
    *
    * The CRL is used only when SignatureVerificationSettings::SetCheckRevocationFlag
    * is set. Its signature and validity period are checked at that time.
    */
    void AddCrlFromDER(const Buffer& der_data);

    /**
    * \brief Load certificates from an OpenSSL hashed certificate directory
    * \param directory_path Path to the directory
    *                       Must be UTF-8 encoded on all platforms
    *
    * Passes the path to X509_STORE_load_locations, which OpenSSL reads as a
    * hashed certificate directory (X509_LOOKUP_hash_dir). Commonly used for
    * loading from /etc/ssl/certs on Linux.
    *
    * - Files are found only by the name <hash>.<N> (CRLs <hash>.r<N>), where
    *   <hash> is the subject name hash. Other files are ignored.
    * - Each file holds one certificate or CRL in PEM format. DER is ignored.
    * - A missing or empty directory is not an error. The files are read on
    *   demand during verification and then cached.
    * - The path is a list separated by ';' on Windows and ':' elsewhere.
    *
    * `openssl rehash <directory>` creates the hash names.
    */
    void LoadFromDirectory(const std::string& directory_path);

    /**
    * \brief Load system default trusted certificates
    *
    * On Windows: Uses Windows Certificate Store
    * On Linux/macOS: Uses OpenSSL default paths (/etc/ssl/certs, etc.)
    */
    void LoadSystemDefaults();

#if VANILLAPDF_FEATURE_ENCRYPTION
    /**
    * \brief Get native OpenSSL X509_STORE handle
    * \return Pointer to X509_STORE for OpenSSL operations
    *
    * Internal use only - provides direct access to OpenSSL certificate store.
    * Returns nullptr when OpenSSL support is not compiled in.
    */
    X509_STORE* GetNativeHandle() const;
#endif

private:
    class TrustedCertificateStoreImpl;
    std::shared_ptr<TrustedCertificateStoreImpl> m_impl;
};

} // vanillapdf

#endif /* _TRUSTED_CERTIFICATE_STORE_H */
