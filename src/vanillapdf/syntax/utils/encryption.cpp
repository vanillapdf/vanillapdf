#include "precompiled.h"

#include "utils/misc_utils.h"
#include "utils/math_utils.h"

#include "syntax/utils/encryption.h"
#include "syntax/utils/name_constants.h"
#include "syntax/exceptions/syntax_exceptions.h"

#include <cstring>

#if defined(VANILLAPDF_HAVE_OPENSSL)

#include <openssl/rc4.h>
#include <openssl/aes.h>
#include <openssl/x509.h>
#include <openssl/md5.h>
#include <openssl/sha.h>
#include <openssl/pkcs7.h>
#include <openssl/objects.h>
#include <openssl/evp.h>

// For some interesting reason, openssl pulls in windows.h header
// which defines many unnecessary macros
#include <openssl/rand.h>
#undef max
#undef min
#undef X509_NAME
//-----------------------------

#endif

namespace vanillapdf {
namespace syntax {

    // Hard-coded in PDF specification
const uint8_t HARDCODED_PDF_PAD[] = {
    0x28, 0xBF, 0x4E, 0x5E,
    0x4E, 0x75, 0x8A, 0x41,
    0x64, 0x00, 0x4E, 0x56,
    0xFF, 0xFA, 0x01, 0x08,
    0x2E, 0x2E, 0x00, 0xB6,
    0xD0, 0x68, 0x3E, 0x80,
    0x2F, 0x0C, 0xA9, 0xFE,
    0x64, 0x53, 0x69, 0x7A
};

const uint8_t AES_ADDITIONAL_SALT[] = {
    0x73, 0x41, 0x6C, 0x54
};

const types::size_type AES_CBC_IV_LENGTH = 16;
const types::size_type AES_CBC_BLOCK_SIZE = 16;


BufferPtr EncryptionUtils::ComputeObjectKey(
    const Buffer& key,
    types::big_uint objNumber,
    types::ushort genNumber,
    EncryptionAlgorithm alg) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    BufferPtr object_key = make_deferred_container<Buffer>(MD5_DIGEST_LENGTH);

    uint8_t object_info[5];
    object_info[0] = objNumber & 0xFF;
    object_info[1] = (objNumber >> 8) & 0xFF;
    object_info[2] = (objNumber >> 16) & 0xFF;
    object_info[3] = (genNumber) & 0xFF;
    object_info[4] = (genNumber >> 8) & 0xFF;

    auto evp_md = EVP_md5();
    auto evp_md_ctx = EVP_MD_CTX_new();

    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_MD_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize MD5 digest: {}", openssl_error);
    }

    auto update_key_result = EVP_DigestUpdate(evp_md_ctx, key.data(), key.std_size());
    if (update_key_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    auto update_object_result = EVP_DigestUpdate(evp_md_ctx, object_info, sizeof(object_info));
    if (update_object_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    if (alg == EncryptionAlgorithm::AES) {
        auto update_salt_result = EVP_DigestUpdate(evp_md_ctx, &AES_ADDITIONAL_SALT[0], sizeof(AES_ADDITIONAL_SALT));
        if (update_salt_result != 1) {
            auto openssl_error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
        }
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)object_key->data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize MD5 digest: {}", openssl_error);
    }

    // Confirm the actual output matches  the digest
    assert(final_size == MD5_DIGEST_LENGTH);

    // 7.6.2 General Encryption Algorithm
    // Algorithm 1: Encryption of data using the RC4 or AES algorithms
    // Use the first (n + 5) bytes, up to a maximum of 16,
    // of the output from the MD5 hash as the key for the RC4 or AES symmetric key algorithms,
    // along with the string or stream data to be encrypted.
    types::size_type key_length = std::min<types::size_type>(key.size() + 5, 16);
    return make_deferred_container<Buffer>(object_key.begin(), object_key.begin() + key_length);

#else
    (void) key; (void) objNumber; (void) genNumber; (void) alg;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::PadTruncatePassword(const Buffer& password) {

    // 7.6.3.3 Algorithm 2, step (a): pad or truncate the password string to exactly 32 bytes.
    // A password longer than 32 bytes is truncated and gets no padding.
    types::size_type pad_length = sizeof(HARDCODED_PDF_PAD);
    types::size_type password_length = std::min<types::size_type>(password.size(), pad_length);
    types::size_type padding_length = pad_length - password_length;

    BufferPtr result = make_deferred_container<Buffer>(pad_length);
    std::copy_n(password.begin(), password_length, result.begin());
    std::copy_n(std::begin(HARDCODED_PDF_PAD), padding_length, result.begin() + password_length);
    return result;
}

BufferPtr EncryptionUtils::NormalizeSecurityHandlerValue(
    const Buffer& value,
    types::size_type length,
    const std::string& entry_name,
    ShortValueHandling short_value_handling) {

    if (length <= value.size()) {
        if (length < value.size()) {
            spdlog::debug("The /{} entry of the encryption dictionary has {} bytes, using the first {}", entry_name, value.size(), length);
        }

        return make_deferred_container<Buffer>(value.begin(), value.begin() + length);
    }

    if (short_value_handling != ShortValueHandling::PadWithZeros) {
        LOG_ERROR_AND_THROW(ParseException,
            "The /{} entry of the encryption dictionary has {} bytes, the standard security handler requires {}",
            entry_name, value.size(), length);
    }

    // Other readers (qpdf, Poppler, PDFBox) pad a short value with zeros as well
    spdlog::warn("The /{} entry of the encryption dictionary has {} bytes, padding it with zeros to {}", entry_name, value.size(), length);

    BufferPtr result = make_deferred_container<Buffer>(length);
    std::copy(value.begin(), value.end(), result.begin());
    return result;
}

BufferPtr EncryptionUtils::ComputeRC4(const Buffer& key, const Buffer& data) {
    return ComputeRC4(key, key.size(), data);
}

BufferPtr EncryptionUtils::ComputeRC4(const Buffer& key, types::size_type key_length, const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    BufferPtr result = make_deferred_container<Buffer>(data.size());

    const EVP_CIPHER* evp_cipher = EVP_rc4();
    
    auto evp_cipher_ctx = EVP_CIPHER_CTX_new();
    if (evp_cipher_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }
    
    SCOPE_GUARD([evp_cipher_ctx]() { EVP_CIPHER_CTX_free(evp_cipher_ctx); });

    // This is a trick required by the OpenSSL 3.0 to call EVP_EncryptInit two times

    // The issue is that EVP_rc4 is a variable length and the parameter for the key length cannot be set directly
    // https://www.openssl.org/docs/manmaster/man3/EVP_rc4.html
    // RC4 stream cipher. This is a variable key length cipher with a default key length of 128 bits.

    // In the first call of EVP_EncryptInit leave key empty to just initialize the engine.
    // In the second call of EVP_EncryptInit leave the cipher empty and set only the key.
    // https://github.com/openssl/openssl/issues/22629
    
    auto init_result = EVP_EncryptInit(evp_cipher_ctx, evp_cipher, nullptr, nullptr);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize RC4 digest: {}", openssl_error);
    }

    // Key length is set in bytes and not bits, found this experimentally
    // auto test = EVP_CIPHER_CTX_get_key_length(evp_cipher_ctx);

    auto key_length_converted = ValueConvertUtils::SafeConvert<int>(key_length);
    auto set_key_length_result = EVP_CIPHER_CTX_set_key_length(evp_cipher_ctx, key_length_converted);
    if (set_key_length_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not set RC4 key length: {}", openssl_error);
    }

    auto init_result2 = EVP_EncryptInit(evp_cipher_ctx, nullptr, (unsigned char*)key.data(), nullptr);
    if (init_result2 != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not re-initialize RC4 digest: {}", openssl_error);
    }
    
    int current_offset = 0;
    int total_result_length = 0;

    int data_size = ValueConvertUtils::SafeConvert<int>(data.size());
    
    auto update_result = EVP_EncryptUpdate(
        evp_cipher_ctx,
        (unsigned char*) result->data(),
        &current_offset,
        (unsigned char*) data.data(),
        data_size);
    
    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update RC4 digest: {}", openssl_error);
    }

    total_result_length += current_offset;
    
    auto final_result = EVP_EncryptFinal(evp_cipher_ctx, (unsigned char*)result->data() + current_offset, &current_offset);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize RC4 digest: {}", openssl_error);
    }

    total_result_length += current_offset;

    // Remove trailing zeroes
    result->resize(total_result_length);

    return result;

#else
    (void) key; (void) key_length; (void) data;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::ComputeMD5(const Buffer& data) {
    return ComputeMD5(data, data.size());
}

BufferPtr EncryptionUtils::ComputeMD5(const Buffer& data, types::size_type length) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    assert(length <= data.size() && "MD5 prefix length exceeds buffer size");

    auto evp_md = EVP_md5();
    auto evp_md_ctx = EVP_MD_CTX_new();
    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_MD_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    BufferPtr key_digest = make_deferred_container<Buffer>(MD5_DIGEST_LENGTH);

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize MD5 digest: {}", openssl_error);
    }

    auto update_length = ValueConvertUtils::SafeConvert<size_t>(length);
    auto update_document_id_result = EVP_DigestUpdate(evp_md_ctx, data.data(), update_length);
    if (update_document_id_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)key_digest->data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize MD5 digest: {}", openssl_error);
    }

    // Confirm the actual output matches  the digest
    assert(final_size == MD5_DIGEST_LENGTH);

    return key_digest;

#else
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::ComputeSHA256(const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    auto evp_md = EVP_sha256();
    auto evp_md_ctx = EVP_MD_CTX_new();
    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_MD_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    BufferPtr digest = make_deferred_container<Buffer>(SHA256_DIGEST_LENGTH);

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize SHA-256 digest: {}", openssl_error);
    }

    auto update_result = EVP_DigestUpdate(evp_md_ctx, data.data(), data.std_size());
    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update SHA-256 digest: {}", openssl_error);
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)digest->data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize SHA-256 digest: {}", openssl_error);
    }

    assert(final_size == SHA256_DIGEST_LENGTH);

    return digest;

#else
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::ComputeSHA384(const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    constexpr unsigned int SHA384_LEN = 48;

    auto evp_md = EVP_sha384();
    auto evp_md_ctx = EVP_MD_CTX_new();
    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_MD_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    BufferPtr digest = make_deferred_container<Buffer>(SHA384_LEN);

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize SHA-384 digest: {}", openssl_error);
    }

    auto update_result = EVP_DigestUpdate(evp_md_ctx, data.data(), data.std_size());
    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update SHA-384 digest: {}", openssl_error);
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)digest->data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize SHA-384 digest: {}", openssl_error);
    }

    assert(final_size == SHA384_LEN);

    return digest;

#else
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::ComputeSHA512(const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    auto evp_md = EVP_sha512();
    auto evp_md_ctx = EVP_MD_CTX_new();
    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_MD_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    BufferPtr digest = make_deferred_container<Buffer>(SHA512_DIGEST_LENGTH);

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize SHA-512 digest: {}", openssl_error);
    }

    auto update_result = EVP_DigestUpdate(evp_md_ctx, data.data(), data.std_size());
    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update SHA-512 digest: {}", openssl_error);
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)digest->data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize SHA-512 digest: {}", openssl_error);
    }

    assert(final_size == SHA512_DIGEST_LENGTH);

    return digest;

#else
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::AESDecrypt(const Buffer& key, const Buffer& data) {
    return AESDecrypt(key, key.size(), data);
}

BufferPtr EncryptionUtils::AESDecrypt(const Buffer& key, types::size_type key_length, const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    assert(data.size() >= static_cast<size_t>(AES_CBC_IV_LENGTH));
    if (data.size() < static_cast<size_t>(AES_CBC_IV_LENGTH)) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Cannot find IV for encrypted data");
    }

    // There are not data beyond the IV, return immediately
    // It currently works as a HACK for document ID hexadecimal strings
    // There are some leftover object streams after save and the
    // encryption exemption is not working properly
    if (data.size() == AES_CBC_IV_LENGTH) {
        return BufferPtr();
    }

    Buffer iv(data.begin(), data.begin() + AES_CBC_IV_LENGTH);
    BufferPtr result = make_deferred_container<Buffer>(data.size() - AES_CBC_IV_LENGTH);

    const EVP_CIPHER* evp_cipher = nullptr;

    if (key_length == 16) {
        evp_cipher = EVP_aes_128_cbc();
    }

    if (key_length == 32) {
        evp_cipher = EVP_aes_256_cbc();
    }

    if (evp_cipher == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Unknown AES key length: " + std::to_string(key_length));
    }

    auto evp_cipher_ctx = EVP_CIPHER_CTX_new();
    if (evp_cipher_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_cipher_ctx]() { EVP_CIPHER_CTX_free(evp_cipher_ctx); });
    
    auto init_result = EVP_DecryptInit(
        evp_cipher_ctx,
        evp_cipher,
        reinterpret_cast<const unsigned char*>(key.data()),
        reinterpret_cast<const unsigned char*>(iv.data()));

    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize AES digest: {}", openssl_error);
    }

    // OpenSSL PKCS#7 padding is enabled by default — let it handle
    // padding validation and removal during EVP_DecryptFinal.

    int current_offset = 0;
    int total_result_length = 0;

    int data_size = ValueConvertUtils::SafeConvert<int>(data.size() - AES_CBC_IV_LENGTH);

    auto update_result = EVP_DecryptUpdate(
        evp_cipher_ctx,
        reinterpret_cast<unsigned char*>(result->data()),
        &current_offset,
        reinterpret_cast<const unsigned char*>(data.data() + AES_CBC_IV_LENGTH),
        data_size);

    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not decrypt update AES cipher: {}", openssl_error);
    }

    total_result_length += current_offset;

    auto final_result = EVP_DecryptFinal(
        evp_cipher_ctx,
        reinterpret_cast<unsigned char*>(result->data() + current_offset),
        &current_offset);

    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not decrypt finalize AES cipher: {}", openssl_error);
    }

    total_result_length += current_offset;

    // Trim buffer to actual plaintext length (padding bytes removed by EVP_DecryptFinal)
    result->resize(total_result_length);

    return result;

#else
    (void) key; (void) key_length; (void) data;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::AESEncrypt(const Buffer& key, const Buffer& data) {
    return AESEncrypt(key, key.size(), data);
}

BufferPtr EncryptionUtils::AESEncrypt(const Buffer& key, types::size_type key_length, const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    if (data.size() == 0) {
        return BufferPtr();
    }

    Buffer iv(AES_CBC_IV_LENGTH);

    auto rand_result = RAND_bytes((unsigned char*) iv.data(), AES_CBC_IV_LENGTH);
    if (rand_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not generate initialization vector for AES: {}", openssl_error);
    }

    // Allocate IV + data + up to one block of PKCS#7 padding
    BufferPtr result = make_deferred_container<Buffer>(AES_CBC_IV_LENGTH + data.size() + AES_CBC_BLOCK_SIZE);

    const EVP_CIPHER* evp_cipher = nullptr;

    if (key_length == 16) {
        evp_cipher = EVP_aes_128_cbc();
    }

    if (key_length == 32) {
        evp_cipher = EVP_aes_256_cbc();
    }

    if (evp_cipher == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Unknown AES key length: " + std::to_string(key_length));
    }

    auto evp_cipher_ctx = EVP_CIPHER_CTX_new();
    if (evp_cipher_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_cipher_ctx]() { EVP_CIPHER_CTX_free(evp_cipher_ctx); });

    auto init_result = EVP_EncryptInit(
        evp_cipher_ctx,
        evp_cipher,
        reinterpret_cast<const unsigned char*>(key.data()),
        reinterpret_cast<const unsigned char*>(iv.data()));

    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize AES cipher: {}", openssl_error);
    }

    // OpenSSL PKCS#7 padding is enabled by default — let it handle
    // padding during EVP_EncryptFinal.

    // Write IV at the beginning of the result buffer
    std::memcpy(result->data(), iv.data(), AES_CBC_IV_LENGTH);

    int current_offset = 0;
    int total_result_length = AES_CBC_IV_LENGTH;

    int data_size = ValueConvertUtils::SafeConvert<int>(data.size());

    auto update_result = EVP_EncryptUpdate(
        evp_cipher_ctx,
        reinterpret_cast<unsigned char*>(result->data() + AES_CBC_IV_LENGTH),
        &current_offset,
        reinterpret_cast<const unsigned char*>(data.data()),
        data_size);

    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt update AES cipher: {}", openssl_error);
    }

    total_result_length += current_offset;

    auto final_result = EVP_EncryptFinal(
        evp_cipher_ctx,
        reinterpret_cast<unsigned char*>(result->data() + total_result_length),
        &current_offset);

    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt finalize AES cipher: {}", openssl_error);
    }

    total_result_length += current_offset;

    // Trim buffer to actual ciphertext length (IV + encrypted blocks with padding)
    result->resize(total_result_length);

    return result;

#else
    (void) key; (void) key_length; (void) data;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::AESEncryptCBC_ZeroIV(const Buffer& key, const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    CryptoUtils::InitializeOpenSSL();

    auto evp_cipher_ctx = EVP_CIPHER_CTX_new();
    if (evp_cipher_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_cipher_ctx]() { EVP_CIPHER_CTX_free(evp_cipher_ctx); });

    unsigned char zero_iv[AES_CBC_IV_LENGTH] = {0};

    auto init_result = EVP_EncryptInit(evp_cipher_ctx, EVP_aes_256_cbc(), reinterpret_cast<const unsigned char*>(key.data()), zero_iv);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize AES-256-CBC cipher: {}", openssl_error);
    }

    EVP_CIPHER_CTX_set_padding(evp_cipher_ctx, 0);

    int data_size = ValueConvertUtils::SafeConvert<int>(data.size());
    BufferPtr result = make_deferred_container<Buffer>(data_size + AES_CBC_BLOCK_SIZE);

    int current_offset = 0;
    auto update_result = EVP_EncryptUpdate(evp_cipher_ctx, reinterpret_cast<unsigned char*>(result->data()), &current_offset,
        reinterpret_cast<const unsigned char*>(data.data()), data_size);
    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt update AES-256-CBC cipher: {}", openssl_error);
    }

    int total_result_length = current_offset;

    auto final_result = EVP_EncryptFinal(evp_cipher_ctx, reinterpret_cast<unsigned char*>(result->data() + current_offset), &current_offset);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt finalize AES-256-CBC cipher: {}", openssl_error);
    }

    total_result_length += current_offset;
    result->resize(total_result_length);

    return result;

#else
    (void) key; (void) data;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::AESDecryptCBC_ZeroIV(const Buffer& key, const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    CryptoUtils::InitializeOpenSSL();

    auto evp_cipher_ctx = EVP_CIPHER_CTX_new();
    if (evp_cipher_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_cipher_ctx]() { EVP_CIPHER_CTX_free(evp_cipher_ctx); });

    unsigned char zero_iv[AES_CBC_IV_LENGTH] = {0};

    auto init_result = EVP_DecryptInit(evp_cipher_ctx, EVP_aes_256_cbc(), reinterpret_cast<const unsigned char*>(key.data()), zero_iv);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize AES-256-CBC decrypt cipher: {}", openssl_error);
    }

    EVP_CIPHER_CTX_set_padding(evp_cipher_ctx, 0);

    int data_size = ValueConvertUtils::SafeConvert<int>(data.size());
    BufferPtr result = make_deferred_container<Buffer>(data_size + AES_CBC_BLOCK_SIZE);

    int current_offset = 0;
    auto update_result = EVP_DecryptUpdate(evp_cipher_ctx, reinterpret_cast<unsigned char*>(result->data()), &current_offset,
        reinterpret_cast<const unsigned char*>(data.data()), data_size);
    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not decrypt update AES-256-CBC cipher: {}", openssl_error);
    }

    int total_result_length = current_offset;

    auto final_result = EVP_DecryptFinal(evp_cipher_ctx, reinterpret_cast<unsigned char*>(result->data() + current_offset), &current_offset);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not decrypt finalize AES-256-CBC cipher: {}", openssl_error);
    }

    total_result_length += current_offset;
    result->resize(total_result_length);

    return result;

#else
    (void) key; (void) data;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::AESEncryptECB(const Buffer& key, const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    CryptoUtils::InitializeOpenSSL();

    auto evp_cipher_ctx = EVP_CIPHER_CTX_new();
    if (evp_cipher_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_cipher_ctx]() { EVP_CIPHER_CTX_free(evp_cipher_ctx); });

    auto init_result = EVP_EncryptInit(evp_cipher_ctx, EVP_aes_256_ecb(), reinterpret_cast<const unsigned char*>(key.data()), nullptr);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize AES-256-ECB cipher: {}", openssl_error);
    }

    EVP_CIPHER_CTX_set_padding(evp_cipher_ctx, 0);

    int data_size = ValueConvertUtils::SafeConvert<int>(data.size());
    BufferPtr result = make_deferred_container<Buffer>(data_size + AES_CBC_BLOCK_SIZE);

    int current_offset = 0;
    auto update_result = EVP_EncryptUpdate(evp_cipher_ctx, reinterpret_cast<unsigned char*>(result->data()), &current_offset,
        reinterpret_cast<const unsigned char*>(data.data()), data_size);
    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt update AES-256-ECB cipher: {}", openssl_error);
    }

    int total_result_length = current_offset;

    auto final_result = EVP_EncryptFinal(evp_cipher_ctx, reinterpret_cast<unsigned char*>(result->data() + current_offset), &current_offset);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt finalize AES-256-ECB cipher: {}", openssl_error);
    }

    total_result_length += current_offset;
    result->resize(total_result_length);

    return result;

#else
    (void) key; (void) data;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::AESDecryptECB(const Buffer& key, const Buffer& data) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    CryptoUtils::InitializeOpenSSL();

    auto evp_cipher_ctx = EVP_CIPHER_CTX_new();
    if (evp_cipher_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_cipher_ctx]() { EVP_CIPHER_CTX_free(evp_cipher_ctx); });

    auto init_result = EVP_DecryptInit(evp_cipher_ctx, EVP_aes_256_ecb(), reinterpret_cast<const unsigned char*>(key.data()), nullptr);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize AES-256-ECB decrypt cipher: {}", openssl_error);
    }

    EVP_CIPHER_CTX_set_padding(evp_cipher_ctx, 0);

    int data_size = ValueConvertUtils::SafeConvert<int>(data.size());
    BufferPtr result = make_deferred_container<Buffer>(data_size + AES_CBC_BLOCK_SIZE);

    int current_offset = 0;
    auto update_result = EVP_DecryptUpdate(evp_cipher_ctx, reinterpret_cast<unsigned char*>(result->data()), &current_offset,
        reinterpret_cast<const unsigned char*>(data.data()), data_size);
    if (update_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not decrypt update AES-256-ECB cipher: {}", openssl_error);
    }

    int total_result_length = current_offset;

    auto final_result = EVP_DecryptFinal(evp_cipher_ctx, reinterpret_cast<unsigned char*>(result->data() + current_offset), &current_offset);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not decrypt finalize AES-256-ECB cipher: {}", openssl_error);
    }

    total_result_length += current_offset;
    result->resize(total_result_length);

    return result;

#else
    (void) key; (void) data;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

// Reject algorithm and key length combinations the standard security handler cannot
// express. Encrypting with an algorithm other than the one requested would misrepresent
// the strength of the resulting document, so fail instead of silently substituting.
static void ValidateEncryptionSettings(EncryptionAlgorithm algorithm, int32_t key_length) {
    if (algorithm == EncryptionAlgorithm::AES) {
        if (key_length != 128 && key_length != 256) {
            LOG_ERROR_AND_THROW(InvalidParameterException,
                "AES supports only 128-bit and 256-bit keys, got {}", key_length);
        }
    } else if (algorithm == EncryptionAlgorithm::RC4) {
        if (key_length < 40 || key_length > 128 || (key_length % 8) != 0) {
            LOG_ERROR_AND_THROW(InvalidParameterException,
                "RC4 supports only 40 to 128 bit keys in 8-bit steps, got {}", key_length);
        }
    } else {
        LOG_ERROR_AND_THROW(InvalidParameterException,
            "Unsupported encryption algorithm: {}", static_cast<int32_t>(algorithm));
    }
}

// Table 20 and 21 - the entries every standard security handler dictionary carries.
static syntax::DictionaryObjectPtr CreateCommonEntries(
    int32_t algorithm_version,
    int32_t security_revision,
    int32_t key_length,
    int32_t permissions) {

    syntax::DictionaryObjectPtr encryption_dictionary;

    encryption_dictionary->Insert(constant::Name::Filter, NameObject::CreateFromDecoded("Standard"));
    encryption_dictionary->Insert(constant::Name::V, make_deferred<IntegerObject>(algorithm_version));
    encryption_dictionary->Insert(constant::Name::Length, make_deferred<IntegerObject>(key_length));
    encryption_dictionary->Insert(constant::Name::R, make_deferred<IntegerObject>(security_revision));
    encryption_dictionary->Insert(constant::Name::P, make_deferred<IntegerObject>(permissions));

    return encryption_dictionary;
}

// Table 25 - Both AES variants are selected through a crypt filter:
// /CF << /StdCF << /CFM /AESV2 or /AESV3 /AuthEvent /DocOpen /Length n >> >>
// The /Length inside a crypt filter is in bytes, unlike the /Length above it, which is in bits.
static void InsertCryptFilter(
    syntax::DictionaryObjectPtr encryption_dictionary,
    int32_t key_length) {

    const auto& crypt_filter_method = (key_length == 256 ? constant::Name::AESV3 : constant::Name::AESV2);

    DictionaryObjectPtr std_cf_dict;
    std_cf_dict->Insert(constant::Name::CFM, make_deferred<NameObject>(crypt_filter_method));
    std_cf_dict->Insert(constant::Name::AuthEvent, make_deferred<NameObject>(constant::Name::DocOpen));
    std_cf_dict->Insert(constant::Name::Length, make_deferred<IntegerObject>(key_length / 8));

    DictionaryObjectPtr cf_dict;
    cf_dict->Insert(constant::Name::StdCF, std_cf_dict);

    encryption_dictionary->Insert(constant::Name::CF, cf_dict);
    encryption_dictionary->Insert(constant::Name::StmF, make_deferred<NameObject>(constant::Name::StdCF));
    encryption_dictionary->Insert(constant::Name::StrF, make_deferred<NameObject>(constant::Name::StdCF));
}

// AES-256 (ISO 32000-2, /V 5 /R 6). Derives the password entries with SHA-256 (Algorithm 2.B)
// and stores the file encryption key itself in /OE and /UE. The document ID is not involved.
static syntax::DictionaryObjectPtr CreateRevision6Dictionary(
    const Buffer& user_password,
    const Buffer& owner_password,
    int32_t permissions) {

    auto encryption_dictionary = CreateCommonEntries(5, 6, 256, permissions);
    auto r6_data = EncryptionUtils::GenerateEncryptionDataR6(user_password, owner_password, permissions);

    encryption_dictionary->Insert(constant::Name::O, HexadecimalStringObject::CreateFromDecoded(r6_data.o_value));
    encryption_dictionary->Insert(constant::Name::U, HexadecimalStringObject::CreateFromDecoded(r6_data.u_value));
    encryption_dictionary->Insert(constant::Name::OE, HexadecimalStringObject::CreateFromDecoded(r6_data.oe_value));
    encryption_dictionary->Insert(constant::Name::UE, HexadecimalStringObject::CreateFromDecoded(r6_data.ue_value));
    encryption_dictionary->Insert(constant::Name::Perms, HexadecimalStringObject::CreateFromDecoded(r6_data.perms_value));
    encryption_dictionary->Insert(constant::Name::EncryptMetadata, make_deferred<BooleanObject>(true));

    InsertCryptFilter(encryption_dictionary, 256);

    return encryption_dictionary;
}

// RC4 (any length) and AES-128, which derive the password entries with MD5 (Algorithm 2)
// from the document ID.
static syntax::DictionaryObjectPtr CreateLegacyDictionary(
    const Buffer& document_id,
    const Buffer& user_password,
    const Buffer& owner_password,
    EncryptionAlgorithm algorithm,
    int32_t key_length,
    int32_t permissions) {

    int32_t algorithm_version = 0;
    int32_t security_revision = 0;

    if (algorithm == EncryptionAlgorithm::AES) {

        // /V 1 and /V 2 always mean RC4 - there is no way to request AES within them. AES-128 is
        // only expressible through a crypt filter (ISO 32000-1 7.6.5), which requires /V 4 and
        // /R 4 with /CFM /AESV2. Key derivation is unchanged: /R 4 takes the "revision 3 or
        // greater" path in Algorithm 2.
        algorithm_version = 4;
        security_revision = 4;
    } else if (key_length > 40) {

        // There is some bug preventing to use security handler revision 2 with keys longer than 40.
        // I have tried multiple tweaks, however either Acrobat or Foxit are not able to open such file.
        // Since we have a solution, that works with both, let's not spend more time on this.
        algorithm_version = 2;
        security_revision = 3;
    } else {

        // (PDF 1.4) "Algorithm 1: Encryption of data using the RC4 or AES algorithms"in 7.6.2,
        // "General Encryption Algorithm," but permitting encryption key lengths greater than 40 bits.
        algorithm_version = 1;
        security_revision = 2;
    }

    auto encryption_dictionary = CreateCommonEntries(algorithm_version, security_revision, key_length, permissions);

    auto owner_key_buffer = EncryptionUtils::GenerateOwnerEncryptionKey(
        document_id, owner_password, user_password,
        algorithm, key_length, permissions, security_revision);

    auto user_key_buffer = EncryptionUtils::GenerateUserEncryptionKey(
        document_id, user_password, owner_key_buffer,
        algorithm, key_length, permissions, security_revision);

    encryption_dictionary->Insert(constant::Name::O, HexadecimalStringObject::CreateFromDecoded(owner_key_buffer));
    encryption_dictionary->Insert(constant::Name::U, HexadecimalStringObject::CreateFromDecoded(user_key_buffer));

    if (algorithm == EncryptionAlgorithm::AES) {
        InsertCryptFilter(encryption_dictionary, key_length);
    }

    return encryption_dictionary;
}

syntax::DictionaryObjectPtr EncryptionUtils::CreateEncryptionDictionary(
    const Buffer& document_id,
    const Buffer& user_password,
    const Buffer& owner_password,
    EncryptionAlgorithm algorithm,
    int32_t key_length,
    int32_t permissions) {

    ValidateEncryptionSettings(algorithm, key_length);

    // An empty owner password is replaced with the user password, for revision 6 as well
    auto effective_owner_password = GetEffectiveOwnerPassword(user_password, owner_password);

    // AES-256 is the only combination using the SHA-256 based key derivation of ISO 32000-2.
    if (algorithm == EncryptionAlgorithm::AES && key_length == 256) {
        return CreateRevision6Dictionary(user_password, effective_owner_password, permissions);
    }

    return CreateLegacyDictionary(document_id, user_password, effective_owner_password, algorithm, key_length, permissions);
}

BufferPtr EncryptionUtils::GetEffectiveOwnerPassword(const Buffer& user_password, const Buffer& owner_password) {
    if (owner_password.empty()) {
        return make_deferred_container<Buffer>(user_password.begin(), user_password.end());
    }

    return make_deferred_container<Buffer>(owner_password.begin(), owner_password.end());
}

BufferPtr EncryptionUtils::GenerateOwnerEncryptionKey(
    const Buffer& document_id,
    const Buffer& owner_password,
    const Buffer& user_password,
    EncryptionAlgorithm algorithm,
    int32_t key_length,
    uint32_t permissions,
    int32_t revision) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    // These parameters are not used, however I prefer to keep the interface similar to GenerateUserEncryptionKey
    (void)document_id; (void)permissions;

    // Initialize algorithms is required for any calculations
    CryptoUtils::InitializeOpenSSL();

    if (algorithm == EncryptionAlgorithm::Undefined) {
        throw CryptoErrorException("Could not generate encryption key for Undefined encryption algorithm");
    }

    if (algorithm == EncryptionAlgorithm::None) {
        throw CryptoErrorException("Could not generate encryption key for None encryption algorithm");
    }

    if (algorithm == EncryptionAlgorithm::RC4 ||
        algorithm == EncryptionAlgorithm::AES) {

        // Pad or truncate the owner password string as described in step (a) of "Algorithm 2: Computing an encryption key".
        // The step also says to use the user password if there is no owner password.
        // CreateEncryptionDictionary substitutes it, here an empty password is an actual password to check.
        BufferPtr pad_owner_password = EncryptionUtils::PadTruncatePassword(owner_password);

        // Initialize the MD5 hash function and pass the result of step (a) as input to this function.
        BufferPtr stepb = ComputeMD5(pad_owner_password);

        // Create an RC4 encryption key using the first n bytes of the output from the final MD5 hash,
        // where n shall always be 5 for security handlers of revision 2 but, for security handlers of revision 3 or greater,
        // shall depend on the value of the encryption dictionary's Length entry.
        decltype(key_length) rc4_key_length = 5;
        if (revision >= 3) {
            rc4_key_length = (key_length / 8);
        }

        auto rc4_key_length_converted = ValueConvertUtils::SafeConvert<types::size_type>(rc4_key_length);

        // (Security handlers of revision 3 or greater) Do the following 50 times:
        // Take the first n bytes of the output from the previous MD5 hash and pass them as input into a new MD5 hash.
        // The specification text for this step omits the "first n bytes" wording, but Adobe, qpdf and this library's
        // own owner-authentication path (ComputeAuthenticationOwnerData) all truncate to n. Hashing the full 16-byte
        // digest instead breaks owner authentication for sub-128-bit keys (n == 16 for the common 128-bit case, so
        // that path is unaffected).
        BufferPtr stepc = stepb;

        if (revision >= 3) {
            for (int i = 0; i < 50; ++i) {
                stepc = ComputeMD5(stepc, rc4_key_length_converted);
            }
        }

        // Pad or truncate the user password string as described in step (a) of "Algorithm 2: Computing an encryption key".
        BufferPtr pad_user_password = EncryptionUtils::PadTruncatePassword(user_password);

        // Encrypt the result of step (e), using an RC4 encryption function with the encryption key obtained in step (d).
        BufferPtr stepf = EncryptionUtils::ComputeRC4(stepc, rc4_key_length_converted, pad_user_password);

        // (Security handlers of revision 3 or greater) Do the following 19 times:
        // Take the output from the previous invocation of the RC4 function and pass it as input to a new invocation of the function;
        // use an encryption key generated by taking each byte of the encryption key obtained in step (d)
        // and performing an XOR (exclusive or) operation between that byte and the single-byte value of the iteration counter (from 1 to 19).
        BufferPtr stepg = stepf;

        if (revision >= 3) {
            // The RC4 key is the first rc4_key_length bytes (n), matching step (f) above. Using the
            // full digest here would break owner-string generation for sub-128-bit keys.
            for (int i = 1; i < 20; ++i) {
                BufferPtr key = make_deferred_container<Buffer>(rc4_key_length_converted);

                for (decltype(rc4_key_length_converted) j = 0; j < rc4_key_length_converted; ++j) {
                    key[j] = (stepc[j] ^ i) & 0xFF;
                }

                stepg = EncryptionUtils::ComputeRC4(key, key->size(), stepg);
            }
        }

        // Store the output from the final invocation of the RC4 function as the value of the O entry in the encryption dictionary.
        return stepg;
    }

    throw NotSupportedException("Unknown encryption algorithm: " + std::to_string(static_cast<int>(algorithm)));

#else
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif
}

BufferPtr EncryptionUtils::GenerateUserEncryptionKey(
    const Buffer& document_id,
    const Buffer& user_password,
    const Buffer& owner_data,
    EncryptionAlgorithm algorithm,
    int32_t key_length,
    int32_t permissions,
    int32_t revision) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    // Initialize algorithms is required for any calculations
    CryptoUtils::InitializeOpenSSL();

    if (algorithm == EncryptionAlgorithm::Undefined) {
        throw CryptoErrorException("Could not generate encryption key for Undefined encryption algorithm");
    }

    if (algorithm == EncryptionAlgorithm::None) {
        throw CryptoErrorException("Could not generate encryption key for None encryption algorithm");
    }

    if (algorithm == EncryptionAlgorithm::RC4 ||
        algorithm == EncryptionAlgorithm::AES) {
        BufferPtr padPassword = EncryptionUtils::PadTruncatePassword(user_password);
        auto decryption_key_digest = CalculateDecryptionKeyDigest(padPassword, document_id, owner_data, permissions);

        if (revision >= 3) {
            return CalculateDecryptionCompareDataV3(decryption_key_digest, document_id, key_length);
        }

        Buffer hardcoded_pad(std::begin(HARDCODED_PDF_PAD), sizeof(HARDCODED_PDF_PAD));
        return EncryptionUtils::ComputeRC4(decryption_key_digest, 5, hardcoded_pad);
    }

    throw NotSupportedException("Unknown encryption algorithm: " + std::to_string(static_cast<int>(algorithm)));

#else
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif
}

bool EncryptionUtils::CheckKey(
    const Buffer& input,
    const Buffer& document_id,
    const Buffer& owner_data,
    const Buffer& user_data,
    uint32_t permissions,
    int32_t revision,
    int32_t key_length,
    Buffer& decryption_key) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    auto decryption_key_digest = CalculateDecryptionKeyDigest(input, document_id, owner_data, permissions);

    auto length_bytes = ValueConvertUtils::SafeConvert<size_t>(key_length / 8);
    size_t decryption_key_length = std::min(length_bytes, decryption_key_digest->std_size());

    BufferPtr compare_data;
    if (revision >= 3) {
        compare_data = CalculateDecryptionCompareDataV3(decryption_key_digest, document_id, key_length);
    } else {
        Buffer hardcoded_pad(std::begin(HARDCODED_PDF_PAD), sizeof(HARDCODED_PDF_PAD));
        compare_data = EncryptionUtils::ComputeRC4(decryption_key_digest, 5, hardcoded_pad);
    }

    types::size_type compare_length = (revision >= 3 ? 16 : 32);

    // The caller brings /U to 32 bytes with NormalizeSecurityHandlerValue
    if (user_data.size() < compare_length) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "User validation data has {} bytes, {} are compared", user_data.size(), compare_length);
    }

    if (std::equal(compare_data.begin(), compare_data.begin() + compare_length, user_data.begin())) {
        decryption_key = make_deferred_container<Buffer>(decryption_key_digest.begin(), decryption_key_digest.begin() + decryption_key_length);
        return true;
    }

    return false;

#else
    (void) input; (void) document_id; (void) owner_data;
    (void) user_data; (void) permissions; (void) revision;
    (void) key_length; (void) decryption_key;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::CalculateDecryptionCompareDataV3(
    BufferPtr decryption_key_digest,
    const Buffer& document_id,
    int32_t key_length) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    auto evp_md = EVP_md5();
    auto evp_md_ctx = EVP_MD_CTX_new();
    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    auto length_bytes = ValueConvertUtils::SafeConvert<size_t>(key_length / 8);
    size_t decryption_key_length = std::min(length_bytes, decryption_key_digest->std_size());

    Buffer temporary_digest(MD5_DIGEST_LENGTH);

    for (int i = 0; i < 50; ++i) {

        auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
        if (init_result != 1) {
            auto openssl_error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize MD5 cipher: {}", openssl_error);
        }

        auto update_result = EVP_DigestUpdate(evp_md_ctx, decryption_key_digest->data(), decryption_key_length);
        if (update_result != 1) {
            auto openssl_error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 cipher: {}", openssl_error);
        }

        unsigned int final_size = 0;
        auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)temporary_digest.data(), &final_size);
        if (final_result != 1) {
            auto openssl_error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize MD5 cipher: {}", openssl_error);
        }

        // Confirm the actual output matches  the digest
        assert(final_size == MD5_DIGEST_LENGTH);

        std::copy_n(temporary_digest.begin(), decryption_key_length, decryption_key_digest.begin());
    }

    Buffer key_digest(MD5_DIGEST_LENGTH);

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize MD5 digest: {}", openssl_error);
    }

    auto update_pad_result = EVP_DigestUpdate(evp_md_ctx, HARDCODED_PDF_PAD, sizeof(HARDCODED_PDF_PAD));
    if (update_pad_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    auto update_document_id_result = EVP_DigestUpdate(evp_md_ctx, document_id.data(), document_id.std_size());
    if (update_document_id_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)key_digest.data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize MD5 digest: {}", openssl_error);
    }

    // Confirm the actual output matches  the digest
    assert(final_size == MD5_DIGEST_LENGTH);

    // Encrypt the 16-byte result of the hash,
    // using an RC4 encryption function with the encryption key from step (a).
    // The key length is n bytes (key_length / 8), which is 5 for revision 2 but depends on the
    // Length entry for revision 3 or greater. The digest buffer is always MD5_DIGEST_LENGTH (16),
    // so we must restrict the RC4 key to the first decryption_key_length bytes; otherwise files
    // with a sub-128-bit key (e.g. Adobe's inconsistent /V 1 /R 3 /Length 40) fail to authenticate.
    BufferPtr compare_data = EncryptionUtils::ComputeRC4(decryption_key_digest, decryption_key_length, key_digest);

    // Do the following 19 times: Take the output from the previous invocation of the RC4 function and pass it as
    // input to a new invocation of the function; use an encryption key generated by taking each byte of the
    // original encryption key obtained in step(a) and performing an XOR(exclusive or ) operation between that
    // byte and the single - byte value of the iteration counter(from 1 to 19).
    for (Buffer::value_type i = 1; i < 20; ++i) {
        BufferPtr key = make_deferred_container<Buffer>(decryption_key_length);

        for (decltype(decryption_key_length) j = 0; j < decryption_key_length; ++j) {
            key[j] = (decryption_key_digest[j] ^ i);
        }

        compare_data = EncryptionUtils::ComputeRC4(key, compare_data);
    }

    // Append 16 bytes of arbitrary padding to the output from the final invocation of the RC4 function and
    // store the 32-byte result as the value of the U entry in the encryption dictionary.
    BufferPtr arbitrary_padding = EncryptionUtils::GenerateRandomData(16);

    compare_data->insert(compare_data.end(), arbitrary_padding->begin(), arbitrary_padding->end());

    return compare_data;

#else
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif
}

BufferPtr EncryptionUtils::CalculateDecryptionKeyDigest(
    const Buffer& input,
    const Buffer& document_id,
    const Buffer& owner_data,
    uint32_t permissions) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    BufferPtr decryption_key_digest = make_deferred_container<Buffer>(MD5_DIGEST_LENGTH);

    auto evp_md = EVP_md5();
    auto evp_md_ctx = EVP_MD_CTX_new();
    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize MD5 digest: {}", openssl_error);
    }

    auto update_input_result = EVP_DigestUpdate(evp_md_ctx, input.data(), input.std_size());
    if (update_input_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    auto update_owner_result = EVP_DigestUpdate(evp_md_ctx, owner_data.data(), owner_data.std_size());
    if (update_owner_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    uint8_t permissions_array[sizeof(permissions)];

    for (size_t i = 0; i < sizeof(permissions); ++i) {
        permissions_array[i] = (permissions >> (i * 8)) & 0xFF;
    }

    auto update_permissions_result = EVP_DigestUpdate(evp_md_ctx, permissions_array, sizeof(permissions_array));
    if (update_permissions_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    auto update_document_id_result = EVP_DigestUpdate(evp_md_ctx, document_id.data(), document_id.std_size());
    if (update_document_id_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)decryption_key_digest->data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize MD5 digest: {}", openssl_error);
    }

    return decryption_key_digest;

#else
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::GetRecipientKey
(const syntax::ArrayObject<syntax::StringObjectPtr>& enveloped_data,
    const syntax::IntegerObject& length_bits,
    EncryptionAlgorithm algorithm,
    IEncryptionKey& key) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    const EVP_MD* evp_md = nullptr;
    unsigned int expected_final_digest_size = 0;

    BufferPtr decrypted_key;
    if (length_bits == 256 && algorithm == EncryptionAlgorithm::AES) {
        evp_md = EVP_sha256();
        decrypted_key->resize(SHA256_DIGEST_LENGTH);
        expected_final_digest_size = SHA256_DIGEST_LENGTH;
    }
    else {
        evp_md = EVP_sha1();
        decrypted_key->resize(SHA_DIGEST_LENGTH);
        expected_final_digest_size = SHA_DIGEST_LENGTH;
    }

    auto evp_md_ctx = EVP_MD_CTX_new();
    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize SHA digest: {}", openssl_error);
    }

    // ISO 32000 7.6.5.2: the enveloped data is a 20-byte seed,
    // followed by 4 bytes of the user access permissions of the recipient
    auto decrypted_data = EncryptionUtils::DecryptEnvelopedData(enveloped_data, key);
    if (decrypted_data->size() < RECIPIENT_ENVELOPED_DATA_LENGTH) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "The enveloped data shall contain {} bytes, but contains {} bytes",
            RECIPIENT_ENVELOPED_DATA_LENGTH, decrypted_data->size());
    }

    auto update_key_result = EVP_DigestUpdate(evp_md_ctx, decrypted_data->data(), RECIPIENT_SEED_LENGTH);
    if (update_key_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update SHA digest: {}", openssl_error);
    }

    auto length = enveloped_data.GetSize();
    for (decltype(length) i = 0; i < length; ++i) {
        auto enveloped_bytes = enveloped_data.GetValue(i);
        auto enveloped_buffer = enveloped_bytes->GetValue();

        auto update_enveloped_result = EVP_DigestUpdate(evp_md_ctx, enveloped_buffer->data(), enveloped_buffer->std_size());
        if (update_enveloped_result != 1) {
            auto openssl_error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update SHA digest: {}", openssl_error);
        }
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)decrypted_key->data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize SHA digest: {}", openssl_error);
    }

    // Confirm the actual output matches  the digest
    assert(final_size == expected_final_digest_size); (void)expected_final_digest_size;

    auto length_bytes = ValueConvertUtils::SafeConvert<Buffer::size_type>(length_bits.GetIntegerValue() / 8);

    if (length_bytes < decrypted_key->size()) {
        decrypted_key->resize(length_bytes);
    }

    return decrypted_key;

#else
    (void) enveloped_data; (void) length_bits; (void) algorithm; (void) key;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::DecryptEnvelopedData(const syntax::ArrayObject<syntax::StringObjectPtr>& enveloped_data, IEncryptionKey& key) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    auto length = enveloped_data.GetSize();
    for (decltype(length) i = 0; i < length; ++i) {
        auto enveloped_bytes = enveloped_data.GetValue(i);

        auto enveloped_bytes_data = enveloped_bytes->GetValue()->data();
        auto enveloped_bytes_size = enveloped_bytes->GetValue()->size();

        BIO* enveloped_bytes_bio = BIO_new_mem_buf(enveloped_bytes_data, ValueConvertUtils::SafeConvert<int>(enveloped_bytes_size));
        SCOPE_GUARD_CAPTURE_REFERENCES(BIO_free(enveloped_bytes_bio));
        if (nullptr == enveloped_bytes_bio) {
            spdlog::error("Could not create BIO structure from enveloped data");
            continue;
        }

        PKCS7* p7 = d2i_PKCS7_bio(enveloped_bytes_bio, nullptr);
        SCOPE_GUARD_CAPTURE_REFERENCES(PKCS7_free(p7));
        if (nullptr == p7) {
            spdlog::error("Could not parse PKCS#7 structure from enveloped data");
            continue;
        }

        assert(PKCS7_type_is_enveloped(p7) && "PKCS#7 container is not enveloped");
        if (!PKCS7_type_is_enveloped(p7)) {
            spdlog::error("PKCS#7 container is not enveloped");
            continue;
        }

        PKCS7_ENVELOPE* envelope = p7->d.enveloped;

        auto pkcs7_recipient_count = sk_PKCS7_RECIP_INFO_num(envelope->recipientinfo);
        for (decltype(pkcs7_recipient_count) j = 0; j < pkcs7_recipient_count; ++j) {
            PKCS7_RECIP_INFO* pkcs7_recipient = sk_PKCS7_RECIP_INFO_value(envelope->recipientinfo, j);

            X509_NAME *issuer = pkcs7_recipient->issuer_and_serial->issuer;
            ASN1_INTEGER *serial = pkcs7_recipient->issuer_and_serial->serial;

            // Convert issuer to null terminated string
            char* oneline = X509_NAME_oneline(issuer, nullptr, 0);
            SCOPE_GUARD([oneline]() {OPENSSL_free(oneline); });

            if (oneline == nullptr) {
                spdlog::error("Could not print issuer to buffer");
                continue;
            }

            // ASN1_STRING is opaque since OpenSSL 4.0. The get0 accessor
            // returns a pointer into the string, which must not be freed.
            const unsigned char* serial_data = ASN1_STRING_get0_data(serial);
            auto serial_length = CryptoUtils::GetStringLength(serial);

            Buffer issuer_buffer(oneline);
            Buffer serial_buffer(serial_data, serial_length);
            if (!key.ContainsPrivateKey(issuer_buffer, serial_buffer)) {
                continue;
            }

            const unsigned char* encrypted_key_data = ASN1_STRING_get0_data(pkcs7_recipient->enc_key);
            auto encrypted_key_length = CryptoUtils::GetStringLength(pkcs7_recipient->enc_key);

            Buffer encrypted_recipient_key(encrypted_key_data, encrypted_key_length);
            Buffer decrypted_recipient_key = key.Decrypt(encrypted_recipient_key);

            BIO* etmp = BIO_new(BIO_f_cipher());
            SCOPE_GUARD_CAPTURE_REFERENCES(BIO_free(etmp));

            const EVP_CIPHER *evp_cipher = EVP_get_cipherbyobj(envelope->enc_data->algorithm->algorithm);
            assert(nullptr != evp_cipher && "EVP cipher is null");

            int rv;
            EVP_CIPHER_CTX *evp_ctx = nullptr;
            rv = BIO_get_cipher_ctx(etmp, &evp_ctx);
            if (1 != rv || nullptr == evp_ctx) {
                spdlog::error("Could not obtain cipher context");
                continue;
            }

            rv = EVP_CipherInit_ex(evp_ctx, evp_cipher, NULL, NULL, NULL, 0);
            if (1 != rv) {
                spdlog::error("Could not initialize cipher");
                continue;
            }

            rv = EVP_CIPHER_asn1_to_param(evp_ctx, envelope->enc_data->algorithm->parameter);
            if (rv <= 0) {
                spdlog::error("Could not convert asn1 to parameter");
                continue;
            }

            //if (decrypted_recipient_key->size() != EVP_CIPHER_CTX_key_length(evp_ctx)) {
            //	/*
            //	* Some S/MIME clients don't use the same key and effective key
            //	* length. The key length is determined by the size of the
            //	* decrypted RSA key.
            //	*/
            //	EVP_CIPHER_CTX_set_key_length(evp_ctx, decrypted_recipient_key->size());
            //}

            rv = EVP_CipherInit_ex(evp_ctx, NULL, NULL, (unsigned char *) decrypted_recipient_key.data(), NULL, 0);
            if (1 != rv) {
                spdlog::error("Could not decrypt enveloped data");
                continue;
            }

            const unsigned char* encrypted_content_data = ASN1_STRING_get0_data(envelope->enc_data->enc_data);
            auto encrypted_content_length = CryptoUtils::GetStringLength(envelope->enc_data->enc_data);
            auto encrypted_content_length_converted = ValueConvertUtils::SafeConvert<int>(encrypted_content_length);

            auto out = BIO_new_mem_buf(encrypted_content_data, encrypted_content_length_converted);
            SCOPE_GUARD_CAPTURE_REFERENCES(BIO_free(out));
            if (nullptr == out) {
                spdlog::error("Could not create BIO structure for decrypted data");
                continue;
            }

            BIO_push(etmp, out);

            BufferPtr decrypted_data;
            Buffer copy_buffer(constant::BUFFER_SIZE);
            for (;;) {
                void* data = copy_buffer.data();
                int data_length = ValueConvertUtils::SafeConvert<int>(copy_buffer.size());

                int result = BIO_read(etmp, data, data_length);
                if (result <= 0) {
                    break;
                }

                decrypted_data->insert(decrypted_data.end(), copy_buffer.begin(), copy_buffer.begin() + result);
            }

            return decrypted_data;
        }
    }

    throw CryptoErrorException("Could not find matching certificate");

#else
    (void) enveloped_data; (void) key;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::ComputeAuthenticationOwnerData(const Buffer& pad_password, const syntax::DictionaryObject& encryption_dictionary) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    // Initialize algorithms is required for any calculations
    CryptoUtils::InitializeOpenSSL();

    auto user_value = encryption_dictionary.FindAs<syntax::StringObjectPtr>(constant::Name::U);
    auto owner_value = encryption_dictionary.FindAs<syntax::StringObjectPtr>(constant::Name::O);
    auto permissions = encryption_dictionary.FindAs<syntax::IntegerObjectPtr>(constant::Name::P);
    auto revision = encryption_dictionary.FindAs<syntax::IntegerObjectPtr>(constant::Name::R);
    auto version = encryption_dictionary.FindAs<syntax::IntegerObjectPtr>(constant::Name::V);

    syntax::IntegerObjectPtr length_bits = make_deferred<IntegerObject>(40);
    if (encryption_dictionary.Contains(constant::Name::Length)) {
        length_bits = encryption_dictionary.FindAs<syntax::IntegerObjectPtr>(constant::Name::Length);
        assert(length_bits->GetIntegerValue() % 8 == 0 && "Key length is not multiplier of 8");
    }

    // The same 32 bytes of /O that File::SetEncryptionPassword passes to CheckKey
    auto owner_value_data = owner_value->GetValue();
    auto owner_value_normalized = NormalizeSecurityHandlerValue(
        owner_value_data, VALIDATION_VALUE_LENGTH, "O", ShortValueHandling::PadWithZeros);

    // check owner key
    Buffer password_digest(MD5_DIGEST_LENGTH);

    auto evp_md = EVP_md5();
    auto evp_md_ctx = EVP_MD_CTX_new();
    if (evp_md_ctx == nullptr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
    }

    SCOPE_GUARD([evp_md_ctx]() { EVP_MD_CTX_free(evp_md_ctx); });

    auto init_result = EVP_DigestInit(evp_md_ctx, evp_md);
    if (init_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize MD5 digest: {}", openssl_error);
    }

    auto update_password_result = EVP_DigestUpdate(evp_md_ctx, pad_password.data(), pad_password.std_size());
    if (update_password_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
    }

    unsigned int final_size = 0;
    auto final_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)password_digest.data(), &final_size);
    if (final_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize MD5 digest: {}", openssl_error);
    }

    // Confirm the actual output matches  the digest
    assert(final_size == MD5_DIGEST_LENGTH);

    if (*revision >= 3) {

        Buffer temporary_digest(MD5_DIGEST_LENGTH);

        auto length_bytes = ValueConvertUtils::SafeConvert<size_t>(length_bits->GetIntegerValue() / 8);
        auto password_length = std::min(length_bytes, password_digest.std_size());

        for (int i = 0; i < 50; ++i) {

            auto init_loop_result = EVP_DigestInit(evp_md_ctx, evp_md);
            if (init_loop_result != 1) {
                auto openssl_error = CryptoUtils::GetLastOpensslError();
                LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize MD5 digest: {}", openssl_error);
            }

            auto update_loop_result = EVP_DigestUpdate(evp_md_ctx, password_digest.data(), password_length);
            if (update_loop_result != 1) {
                auto openssl_error = CryptoUtils::GetLastOpensslError();
                LOG_ERROR_AND_THROW(CryptoErrorException, "Could not update MD5 digest: {}", openssl_error);
            }

            unsigned int final_loop_size = 0;
            auto final_loop_result = EVP_DigestFinal(evp_md_ctx, (unsigned char*)temporary_digest.data(), &final_loop_size);
            if (final_loop_result != 1) {
                auto openssl_error = CryptoUtils::GetLastOpensslError();
                LOG_ERROR_AND_THROW(CryptoErrorException, "Could not finalize MD5 digest: {}", openssl_error);
            }

            // Confirm the actual output matches  the digest
            assert(final_loop_size == MD5_DIGEST_LENGTH);

            std::copy_n(temporary_digest.begin(), password_length, password_digest.begin());
        }

        // (Security handlers of revision 3 or greater) Do the following 20 times: Decrypt the value of the encryption
        // dictionary's O entry (first iteration) or the output from the previous iteration (all subsequent iterations),
        // using an RC4 encryption function with a different encryption key at each iteration. The key shall be
        // generated by taking the original key (obtained in step (a)) and performing an XOR (exclusive or) operation
        // between each byte of the key and the single-byte value of the iteration counter (from 19 to 0).
        BufferPtr encrypted_owner_data = owner_value_normalized;

        // The RC4 key is n bytes (password_length), not the full 16-byte digest. Using the full
        // digest breaks owner authentication for sub-128-bit keys (e.g. /V 1 /R 3 /Length 40).
        for (int i = 19; i >= 0; --i) {
            BufferPtr key = make_deferred_container<Buffer>(password_length);
            auto current_iteration = ValueConvertUtils::SafeConvert<Buffer::value_type>(i);

            for (decltype(password_length) j = 0; j < password_length; ++j) {
                key[j] = (password_digest[j] ^ current_iteration);
            }

            encrypted_owner_data = EncryptionUtils::ComputeRC4(key, encrypted_owner_data);
        }

        return encrypted_owner_data;
    }

    return EncryptionUtils::ComputeRC4(password_digest, 5, owner_value_normalized);

#else
    (void) pad_password; (void) encryption_dictionary;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

BufferPtr EncryptionUtils::GenerateRandomData(int length) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    // Initialize algorithms is required for any calculations
    CryptoUtils::InitializeOpenSSL();

    BufferPtr result = make_deferred_container<Buffer>(length);

    auto rand_result = RAND_bytes((unsigned char*)result->data(), length);
    if (rand_result != 1) {
        auto openssl_error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Could not generate random data: {}", openssl_error);
    }

    return result;

#else
    (void)length;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

// ISO 32000-2:2020 Algorithm 2.B - Computing a hash (R=6)
BufferPtr EncryptionUtils::ComputeHashR6(
    const Buffer& password,
    const Buffer& salt,
    const Buffer& u_value) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    CryptoUtils::InitializeOpenSSL();

    // Step 1: K = SHA-256(password + salt + u_value)
    Buffer initial_input;
    initial_input.reserve(password.size() + salt.size() + u_value.size());
    initial_input.insert(initial_input.end(), password.begin(), password.end());
    initial_input.insert(initial_input.end(), salt.begin(), salt.end());
    initial_input.insert(initial_input.end(), u_value.begin(), u_value.end());

    BufferPtr k = ComputeSHA256(initial_input);

    // Step 2: Iterative round loop. Rounds are numbered from 1, as the specification does,
    // so the termination test below can be read straight out of Algorithm 2.B.
    for (int round = 1; ; ++round) {

        // Build K1 = (password + K + u_value) repeated 64 times. K is the full hash
        // from the previous round, which is 32, 48 or 64 bytes (SHA-256/384/512).
        Buffer single_sequence;
        single_sequence.reserve(password.size() + k->size() + u_value.size());
        single_sequence.insert(single_sequence.end(), password.begin(), password.end());
        single_sequence.insert(single_sequence.end(), k.begin(), k.end());
        single_sequence.insert(single_sequence.end(), u_value.begin(), u_value.end());

        Buffer k1;
        k1.reserve(single_sequence.size() * 64);
        for (int i = 0; i < 64; ++i) {
            k1.insert(k1.end(), single_sequence.begin(), single_sequence.end());
        }

        // E = AES-128-CBC(key=K[0..15], iv=K[16..31], data=K1), no padding
        auto evp_cipher_ctx = EVP_CIPHER_CTX_new();
        if (evp_cipher_ctx == nullptr) {
            LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to allocate new EVP_CIPHER_CTX");
        }

        SCOPE_GUARD([evp_cipher_ctx]() { EVP_CIPHER_CTX_free(evp_cipher_ctx); });

        auto init_result = EVP_EncryptInit(evp_cipher_ctx, EVP_aes_128_cbc(),
            reinterpret_cast<const unsigned char*>(k->data()),
            reinterpret_cast<const unsigned char*>(k->data() + 16));
        if (init_result != 1) {
            auto openssl_error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException, "Could not initialize AES-128-CBC cipher for R6 hash: {}", openssl_error);
        }

        EVP_CIPHER_CTX_set_padding(evp_cipher_ctx, 0);

        int k1_size = ValueConvertUtils::SafeConvert<int>(k1.size());
        BufferPtr e = make_deferred_container<Buffer>(k1_size + AES_CBC_BLOCK_SIZE);

        int current_offset = 0;
        auto update_result = EVP_EncryptUpdate(evp_cipher_ctx,
            reinterpret_cast<unsigned char*>(e->data()), &current_offset,
            reinterpret_cast<const unsigned char*>(k1.data()), k1_size);
        if (update_result != 1) {
            auto openssl_error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt update AES-128-CBC for R6 hash: {}", openssl_error);
        }

        int total_length = current_offset;

        int final_offset = 0;
        auto final_result = EVP_EncryptFinal(evp_cipher_ctx,
            reinterpret_cast<unsigned char*>(e->data() + current_offset), &final_offset);
        if (final_result != 1) {
            auto openssl_error = CryptoUtils::GetLastOpensslError();
            LOG_ERROR_AND_THROW(CryptoErrorException, "Could not encrypt finalize AES-128-CBC for R6 hash: {}", openssl_error);
        }

        total_length += final_offset;
        e->resize(total_length);

        // Step (c): select the next hash from the first 16 bytes of E interpreted
        // as an unsigned big-endian integer, modulo 3 (ISO 32000-2, Algorithm 2.B).
        unsigned int remainder = 0;
        for (int i = 0; i < 16; ++i) {
            remainder = (remainder * 256u + static_cast<uint8_t>((*e)[i])) % 3;
        }

        if (remainder == 0) {
            k = ComputeSHA256(e);
        } else if (remainder == 1) {
            k = ComputeSHA384(e);
        } else {
            k = ComputeSHA512(e);
        }

        // Step (d) termination: perform at least 64 rounds, then stop once the last byte of E
        // is less than or equal to the round number minus 32.
        uint8_t last_byte = static_cast<uint8_t>(e->back());
        if (round >= 64 && last_byte <= round - 32) {
            break;
        }
    }

    // Return first 32 bytes
    BufferPtr result = make_deferred_container<Buffer>(k.begin(), k.begin() + 32);
    return result;

#else
    (void) password; (void) salt; (void) u_value;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

// ISO 32000-2:2020 Algorithm 2.A - Generating encryption data for R=6
EncryptionUtils::EncryptionDataR6 EncryptionUtils::GenerateEncryptionDataR6(
    const Buffer& user_password,
    const Buffer& owner_password,
    int32_t permissions) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    CryptoUtils::InitializeOpenSSL();

    // Truncate passwords to 127 bytes max (UTF-8, SASLprep skipped for now)
    // TODO: Add SASLprep (RFC 4013) normalization for full Unicode support
    Buffer user_password_truncated(user_password.begin(), user_password.begin() + std::min<types::size_type>(user_password.size(), 127));
    Buffer owner_password_truncated(owner_password.begin(), owner_password.begin() + std::min<types::size_type>(owner_password.size(), 127));

    EncryptionDataR6 result;

    // Generate 32-byte file encryption key
    result.file_encryption_key = GenerateRandomData(32);

    // Generate user validation salt (8 bytes) and user key salt (8 bytes)
    BufferPtr user_validation_salt = GenerateRandomData(8);
    BufferPtr user_key_salt = GenerateRandomData(8);

    // Compute U (48 bytes): hash + validation salt + key salt
    Buffer empty_u;
    BufferPtr u_hash = ComputeHashR6(user_password_truncated, user_validation_salt, empty_u);

    result.u_value = make_deferred_container<Buffer>(48);
    std::copy_n(u_hash.begin(), 32, result.u_value.begin());
    std::copy_n(user_validation_salt.begin(), 8, result.u_value.begin() + 32);
    std::copy_n(user_key_salt.begin(), 8, result.u_value.begin() + 40);

    // Compute UE (32 bytes): AES-256-CBC encrypt FEK with key derived from user key salt
    BufferPtr ue_key = ComputeHashR6(user_password_truncated, user_key_salt, empty_u);
    result.ue_value = AESEncryptCBC_ZeroIV(ue_key, result.file_encryption_key);

    // Generate owner validation salt (8 bytes) and owner key salt (8 bytes)
    BufferPtr owner_validation_salt = GenerateRandomData(8);
    BufferPtr owner_key_salt = GenerateRandomData(8);

    // Compute O (48 bytes): hash + validation salt + key salt
    BufferPtr o_hash = ComputeHashR6(owner_password_truncated, owner_validation_salt, result.u_value);

    result.o_value = make_deferred_container<Buffer>(48);
    std::copy_n(o_hash.begin(), 32, result.o_value.begin());
    std::copy_n(owner_validation_salt.begin(), 8, result.o_value.begin() + 32);
    std::copy_n(owner_key_salt.begin(), 8, result.o_value.begin() + 40);

    // Compute OE (32 bytes): AES-256-CBC encrypt FEK with key derived from owner key salt
    BufferPtr oe_key = ComputeHashR6(owner_password_truncated, owner_key_salt, result.u_value);
    result.oe_value = AESEncryptCBC_ZeroIV(oe_key, result.file_encryption_key);

    // Compute Perms (16 bytes)
    Buffer perms_block(16);
    auto p = static_cast<uint32_t>(permissions);
    perms_block[0] = static_cast<uint8_t>(p & 0xFF);
    perms_block[1] = static_cast<uint8_t>((p >> 8) & 0xFF);
    perms_block[2] = static_cast<uint8_t>((p >> 16) & 0xFF);
    perms_block[3] = static_cast<uint8_t>((p >> 24) & 0xFF);
    perms_block[4] = static_cast<char>(0xFF);
    perms_block[5] = static_cast<char>(0xFF);
    perms_block[6] = static_cast<char>(0xFF);
    perms_block[7] = static_cast<char>(0xFF);
    perms_block[8] = 'T';  // EncryptMetadata = true
    perms_block[9] = 'a';
    perms_block[10] = 'd';
    perms_block[11] = 'b';

    auto random_tail = GenerateRandomData(4);
    std::copy_n(random_tail.begin(), 4, perms_block.begin() + 12);

    result.perms_value = AESEncryptECB(result.file_encryption_key, perms_block);

    return result;

#else
    (void) user_password; (void) owner_password; (void) permissions;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

// Validate the Perms entry by decrypting with the candidate file encryption key
// and checking for the "adb" sentinel at bytes 9-11 (ISO 32000-2, Table 21)
static bool VerifyPermsEntry(const BufferPtr& fek, const Buffer& perms_value) {
    BufferPtr decrypted = EncryptionUtils::AESDecryptECB(fek, perms_value);
    if (decrypted->size() < 12) {
        return false;
    }

    return decrypted[9] == 'a' && decrypted[10] == 'd' && decrypted[11] == 'b';
}

// Try to recover the file encryption key using a password against a credential entry (U or O).
// The credential_value contains: 32-byte hash + 8-byte validation salt + 8-byte key salt.
// The u_for_hash parameter is empty for user password checks, or the full U value for owner checks.
static bool TryRecoverKeyR6(
    const Buffer& password,
    const Buffer& credential_value,
    const Buffer& encrypted_key,
    const Buffer& perms_value,
    const Buffer& u_for_hash,
    Buffer& decryption_key) {

    if (credential_value.size() < 48) {
        return false;
    }

    Buffer validation_salt(credential_value.begin() + 32, credential_value.begin() + 40);
    Buffer key_salt(credential_value.begin() + 40, credential_value.begin() + 48);

    BufferPtr hash = EncryptionUtils::ComputeHashR6(password, validation_salt, u_for_hash);
    if (!std::equal(hash.begin(), hash.begin() + 32, credential_value.begin())) {
        return false;
    }

    BufferPtr key = EncryptionUtils::ComputeHashR6(password, key_salt, u_for_hash);
    BufferPtr fek = EncryptionUtils::AESDecryptCBC_ZeroIV(key, encrypted_key);

    if (!VerifyPermsEntry(fek, perms_value)) {
        return false;
    }

    decryption_key = make_deferred_container<Buffer>(fek.begin(), fek.end());
    return true;
}

// ISO 32000-2:2020 - Password verification for R=6
bool EncryptionUtils::CheckKeyR6(
    const Buffer& password,
    const Buffer& u_value,
    const Buffer& ue_value,
    const Buffer& o_value,
    const Buffer& oe_value,
    const Buffer& perms_value,
    Buffer& decryption_key) {

#if defined(VANILLAPDF_HAVE_OPENSSL)

    CryptoUtils::InitializeOpenSSL();

    // Truncate password to 127 bytes
    Buffer password_truncated(password.begin(), password.begin() + std::min<types::size_type>(password.size(), 127));
    Buffer empty_u;

    // Try user password (u_for_hash is empty for user checks)
    if (TryRecoverKeyR6(password_truncated, u_value, ue_value, perms_value, empty_u, decryption_key)) {
        return true;
    }

    // Try owner password (u_for_hash is the full U value for owner checks)
    return TryRecoverKeyR6(password_truncated, o_value, oe_value, perms_value, u_value, decryption_key);

#else
    (void) password; (void) u_value; (void) ue_value;
    (void) o_value; (void) oe_value; (void) perms_value;
    (void) decryption_key;
    throw NotSupportedException("This library was compiled without OpenSSL support");
#endif

}

} // syntax
} // vanillapdf
