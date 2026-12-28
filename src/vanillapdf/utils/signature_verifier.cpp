#include "precompiled.h"

#include "utils/signature_verifier.h"
#include "utils/crypto_utils.h"
#include "utils/misc_utils.h"
#include "utils/exceptions.h"
#include "utils/log.h"
#include "utils/conversion_utils.h"

#include <chrono>
#include <limits>

#if VANILLAPDF_FEATURE_ENCRYPTION
#include <openssl/cms.h>
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>
#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/obj_mac.h>
#endif

namespace vanillapdf {

#if VANILLAPDF_FEATURE_ENCRYPTION

// Helper to check if signature uses weak cryptographic algorithms.
// Called after CMS_verify() so that signer certs are matched to signer infos.
// Returns true if weak algorithm detected, false otherwise.
// Throws CryptoErrorException for logic errors (parsing failures, structure errors).
bool SignatureVerifier::IsWeakAlgorithm(CMS_ContentInfo* cms, SignatureVerificationResultPtr& result) {
    // Get signer info
    STACK_OF(CMS_SignerInfo)* si_stack = CMS_get0_SignerInfos(cms);
    if (!si_stack || sk_CMS_SignerInfo_num(si_stack) == 0) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "No signer info found in CMS signature");
    }

    CMS_SignerInfo* si = sk_CMS_SignerInfo_value(si_stack, 0);
    if (!si) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Signer info is null (CMS structure error)");
    }

    // Retrieve all fields from SignerInfo in one call (must be after CMS_verify() for signer_cert)
    X509* signer_cert = nullptr;
    X509_ALGOR* digest_alg = nullptr;
    X509_ALGOR* sig_alg = nullptr;
    CMS_SignerInfo_get0_algs(si, nullptr, &signer_cert, &digest_alg, &sig_alg);

    // Check digest algorithm (hash only — this field does NOT contain signature algorithms)
    // Signature algorithms like NID_sha1WithRSAEncryption belong in sig_alg
    if (digest_alg && digest_alg->algorithm) {
        int nid = OBJ_obj2nid(digest_alg->algorithm);
        const char* alg_name = OBJ_nid2sn(nid);

        if (nid == NID_md2 || nid == NID_md4 || nid == NID_md5 || nid == NID_sha1 || nid == NID_md5_sha1) {
            spdlog::info("Weak digest algorithm detected: {}", alg_name ? alg_name : "unknown");
            result->SetMessage(fmt::format("Weak digest algorithm: {}", alg_name ? alg_name : "unknown"));
            return true;
        }
    }

    // Check signature algorithm
    // - MD2/MD4/MD5 based: NID_md2WithRSAEncryption, NID_md4WithRSAEncryption, NID_md5WithRSAEncryption, NID_md5WithRSA
    // - SHA-0 based: NID_shaWithRSAEncryption, NID_dsaWithSHA
    // - SHA-1 based: NID_sha1WithRSAEncryption, NID_sha1WithRSA, NID_dsaWithSHA1, NID_dsaWithSHA1_2, NID_ecdsa_with_SHA1
    // - Deprecated: NID_ripemd160WithRSA, NID_mdc2WithRSA
    if (sig_alg && sig_alg->algorithm) {
        int nid = OBJ_obj2nid(sig_alg->algorithm);
        const char* alg_name = OBJ_nid2sn(nid);

        if (nid == NID_md2WithRSAEncryption || nid == NID_md4WithRSAEncryption ||
            nid == NID_md5WithRSAEncryption || nid == NID_md5WithRSA ||
            nid == NID_shaWithRSAEncryption || nid == NID_dsaWithSHA ||
            nid == NID_sha1WithRSAEncryption || nid == NID_sha1WithRSA ||
            nid == NID_dsaWithSHA1 || nid == NID_dsaWithSHA1_2 || nid == NID_ecdsa_with_SHA1 ||
            nid == NID_ripemd160WithRSA || nid == NID_mdc2WithRSA) {
            spdlog::info("Weak signature algorithm detected: {}", alg_name ? alg_name : "unknown");
            result->SetMessage(fmt::format("Weak signature algorithm: {}", alg_name ? alg_name : "unknown"));
            return true;
        }
    }

    // Check public key size using the signer certificate matched by CMS_verify()
    if (!signer_cert) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Signer certificate is null after CMS_verify");
    }

    EVP_PKEY* pkey = X509_get0_pubkey(signer_cert);
    if (!pkey) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to get public key from signer certificate");
    }

    int key_type = EVP_PKEY_base_id(pkey);
    int key_bits = EVP_PKEY_bits(pkey);

    // Check for weak RSA key sizes (< 2048 bits)
    if (key_type == EVP_PKEY_RSA && key_bits < 2048) {
        spdlog::info("Weak RSA key size detected: {} bits", key_bits);
        result->SetMessage(fmt::format("Weak RSA key size: {} bits (minimum 2048)", key_bits));
        return true;
    }

    // Check for weak DSA key sizes (< 2048 bits)
    if (key_type == EVP_PKEY_DSA && key_bits < 2048) {
        spdlog::info("Weak DSA key size detected: {} bits", key_bits);
        result->SetMessage(fmt::format("Weak DSA key size: {} bits (minimum 2048)", key_bits));
        return true;
    }

    // Check for weak EC key sizes (< 256 bits)
    if (key_type == EVP_PKEY_EC && key_bits < 256) {
        spdlog::info("Weak EC key size detected: {} bits", key_bits);
        result->SetMessage(fmt::format("Weak EC key size: {} bits (minimum 256)", key_bits));
        return true;
    }

    return false;  // No weak algorithms detected
}

// Helper to extract certificate chain from CMS signature.
// Must be called after CMS_verify() or CMS_set1_signers_certs(), so that signer
// certs are matched to signer infos.
void SignatureVerifier::ExtractCertificateChain(CMS_ContentInfo* cms, SignatureVerificationResultPtr& result) {
    // Get the first signer's certificate (matched by CMS_verify())
    STACK_OF(CMS_SignerInfo)* si_stack = CMS_get0_SignerInfos(cms);
    if (!si_stack || sk_CMS_SignerInfo_num(si_stack) == 0) {
        spdlog::warn("No signers found in CMS signature");
        return;
    }

    CMS_SignerInfo* si = sk_CMS_SignerInfo_value(si_stack, 0);
    X509* signer_cert = nullptr;
    CMS_SignerInfo_get0_algs(si, nullptr, &signer_cert, nullptr, nullptr);

    if (!signer_cert) {
        spdlog::warn("Signer certificate not matched after CMS_verify");
    } else {
        // Convert signer certificate to DER and record it
        int der_len = i2d_X509(signer_cert, nullptr);
        if (der_len < 0) {
            spdlog::warn("Failed to determine DER length for signer certificate");
        } else {
            BufferPtr cert_buf = make_deferred_container<Buffer>(der_len);
            unsigned char* der_ptr = reinterpret_cast<unsigned char*>(cert_buf->data());
            if (i2d_X509(signer_cert, &der_ptr) < 0) {
                spdlog::warn("Failed to convert signer certificate to DER format");
            } else {
                result->SetSignerCertificate(cert_buf);
                result->AddCertificateToChain(cert_buf);
            }
        }

        // Note: Validity dates (not_before, not_after) will be exposed in a future phase
        ExtractSignerCommonName(signer_cert, result);
    }

    // Add all embedded certificates (intermediate CAs) to the chain.
    // CMS_get1_certs() returns a new STACK with new references; caller must free with sk_X509_pop_free.
    STACK_OF(X509)* embedded_certs = CMS_get1_certs(cms);
    if (!embedded_certs) {
        return;
    }
    SCOPE_GUARD([embedded_certs]() { sk_X509_pop_free(embedded_certs, X509_free); });

    int cert_count = sk_X509_num(embedded_certs);
    for (int i = 0; i < cert_count; i++) {
        X509* cert = sk_X509_value(embedded_certs, i);
        if (!cert) {
            spdlog::warn("Certificate at index {} is null, skipping", i);
            continue;
        }

        // Skip the signer cert — already added above
        if (signer_cert && X509_cmp(cert, signer_cert) == 0) {
            continue;
        }

        // Convert to DER
        int der_len = i2d_X509(cert, nullptr);
        if (der_len < 0) {
            spdlog::error("Failed to determine DER length for certificate at index {}: {}",
                         i, CryptoUtils::GetLastOpensslError());
            continue;
        }

        BufferPtr cert_buf = make_deferred_container<Buffer>(der_len);
        unsigned char* der_ptr = reinterpret_cast<unsigned char*>(cert_buf->data());
        int actual_len = i2d_X509(cert, &der_ptr);
        if (actual_len < 0) {
            spdlog::error("Failed to convert certificate at index {} to DER format: {}",
                         i, CryptoUtils::GetLastOpensslError());
            continue;
        }

        result->AddCertificateToChain(cert_buf);
    }
}

// Helper to extract common name from the subject of the signing certificate.
// X509_NAME_get_text_by_NID is deprecated since OpenSSL 4.0, so the common name
// is read from its name entry. The get0 accessors return pointers into the
// certificate, which must not be freed.
void SignatureVerifier::ExtractSignerCommonName(X509* signer_cert, SignatureVerificationResultPtr& result) {
    const X509_NAME* subject = X509_get_subject_name(signer_cert);
    if (!subject) {
        spdlog::warn("Common name not found in signing certificate");
        return;
    }

    int cn_index = X509_NAME_get_index_by_NID(subject, NID_commonName, -1);
    if (cn_index < 0) {
        spdlog::warn("Failed to get subject name from signing certificate");
        return;
    }

    const X509_NAME_ENTRY* cn_entry = X509_NAME_get_entry(subject, cn_index);
    const ASN1_STRING* cn_string = X509_NAME_ENTRY_get_data(cn_entry);

    // The common name can be any of the directory string types: UTF8String,
    // PrintableString, T61String, BMPString (UCS-2) or UniversalString (UCS-4).
    // Convert it to UTF-8, so a BMPString name does not come back as its raw
    // two byte characters. The converted text is allocated by OpenSSL.
    unsigned char* cn_utf8 = nullptr;
    int cn_utf8_length = ASN1_STRING_to_UTF8(&cn_utf8, cn_string);
    if (cn_utf8_length < 0) {
        spdlog::warn("Failed to convert the common name of the signing certificate to UTF-8: {}", CryptoUtils::GetLastOpensslError());
        return;
    }

    SCOPE_GUARD([cn_utf8]() { OPENSSL_free(cn_utf8); });

    auto cn_utf8_length_converted = ValueConvertUtils::SafeConvert<size_t>(cn_utf8_length);

    auto cn_buffer = make_deferred_container<Buffer>(cn_utf8, cn_utf8_length_converted);
    result->SetSignerCommonName(cn_buffer);
}

// Helper to extract signing time from CMS authenticated attributes.
// Returns true if signing time was found and extracted, false if not present (valid per spec).
// Throws CryptoErrorException for logic errors (parsing failures, memory allocation, etc.)
bool SignatureVerifier::ExtractSigningTime(CMS_ContentInfo* cms, time_t* signing_time) {
    if (!signing_time) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "signing_time parameter is null");
    }

    // Get signer info
    STACK_OF(CMS_SignerInfo)* si_stack = CMS_get0_SignerInfos(cms);
    if (!si_stack || sk_CMS_SignerInfo_num(si_stack) == 0) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "No signer info found in CMS signature");
    }

    CMS_SignerInfo* si = sk_CMS_SignerInfo_value(si_stack, 0);
    if (!si) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Signer info is null (CMS structure error)");
    }

    // Look for signing time attribute (NID_pkcs9_signingTime) in signed attributes
    int idx = CMS_signed_get_attr_by_NID(si, NID_pkcs9_signingTime, -1);
    if (idx < 0) {
        // Signing time attribute not present - this is valid per spec
        spdlog::debug("Signing time attribute not found in authenticated attributes");
        return false;
    }

    X509_ATTRIBUTE* attr = CMS_signed_get_attr(si, idx);
    if (!attr) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to get signing time attribute (CMS_signed_get_attr returned null)");
    }

    // Get the ASN1_TYPE from the attribute
    const ASN1_TYPE* asn1_time = X509_ATTRIBUTE_get0_type(attr, 0);
    if (!asn1_time) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to get ASN1_TYPE from signing time attribute");
    }

    // Get ASN1_TIME from ASN1_TYPE
    ASN1_TIME* time_value = nullptr;
    if (asn1_time->type == V_ASN1_UTCTIME || asn1_time->type == V_ASN1_GENERALIZEDTIME) {
        time_value = asn1_time->value.asn1_string;
    }

    if (!time_value) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Signing time has unexpected ASN1 type: {}", asn1_time->type);
    }

    // Use ASN1_TIME_diff to convert to time_t (avoids timezone/DST/leap second complexity)
    // Create epoch time (1970-01-01 00:00:00 UTC)
    ASN1_TIME* epoch = ASN1_TIME_new();
    if (!epoch) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to create ASN1_TIME for epoch: {}", CryptoUtils::GetLastOpensslError());
    }
    SCOPE_GUARD([epoch]() { ASN1_TIME_free(epoch); });

    // Set epoch using time_t(0) instead of string
    if (!ASN1_TIME_set(epoch, 0)) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to set epoch time: {}", CryptoUtils::GetLastOpensslError());
    }

    // Calculate difference between signing time and epoch
    int days = 0;
    int seconds = 0;
    if (!ASN1_TIME_diff(&days, &seconds, epoch, time_value)) {
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to calculate time difference: {}", CryptoUtils::GetLastOpensslError());
    }

    // Convert to time_t using chrono for clean duration calculation
    auto duration = std::chrono::hours(days * 24) + std::chrono::seconds(seconds);
    *signing_time = std::chrono::duration_cast<std::chrono::seconds>(duration).count();

    spdlog::info("Extracted signing time: {} (days={}, seconds={})", *signing_time, days, seconds);
    return true;
}

SignatureVerificationStatus SignatureVerifier::TakeVerifyFailure(std::string& message) {
    bool is_mismatch = false;

    // The whole queue is read and emptied: the reason that tells a mismatch
    // from a signature that cannot be checked is not always the oldest error,
    // and errors left in the queue would show up in a later call of this thread
    while (true) {
        auto error_code = ERR_get_error();
        if (error_code == 0) {
            break;
        }

        char error_text[256] = {};
        ERR_error_string_n(error_code, error_text, sizeof(error_text));

        if (!message.empty()) {
            message += "; ";
        }

        message += error_text;

        // OpenSSL raises CMS_R_VERIFICATION_FAILURE only after it computed the check:
        //
        // messageDigest attribute -> differs from the digest of the signed bytes
        // signature value -> does not verify with the signer key
        //
        // An unknown algorithm or a missing attribute fail before that,
        // with other reasons, and prove nothing about the signed bytes.
        auto error_library = ERR_GET_LIB(error_code);
        auto error_reason = ERR_GET_REASON(error_code);
        if (error_library == ERR_LIB_CMS && error_reason == CMS_R_VERIFICATION_FAILURE) {
            is_mismatch = true;
        }
    }

    if (is_mismatch) {
        return SignatureVerificationStatus::Invalid;
    }

    return SignatureVerificationStatus::MalformedSignature;
}

bool SignatureVerifier::IsRevocationError(int error) noexcept {
    switch (error) {
        case X509_V_ERR_CERT_REVOKED:
        case X509_V_ERR_UNABLE_TO_GET_CRL:
        case X509_V_ERR_UNABLE_TO_GET_CRL_ISSUER:
        case X509_V_ERR_UNABLE_TO_DECRYPT_CRL_SIGNATURE:
        case X509_V_ERR_CRL_SIGNATURE_FAILURE:
        case X509_V_ERR_CRL_NOT_YET_VALID:
        case X509_V_ERR_CRL_HAS_EXPIRED:
        case X509_V_ERR_ERROR_IN_CRL_LAST_UPDATE_FIELD:
        case X509_V_ERR_ERROR_IN_CRL_NEXT_UPDATE_FIELD:
        case X509_V_ERR_KEYUSAGE_NO_CRL_SIGN:
        case X509_V_ERR_UNHANDLED_CRITICAL_CRL_EXTENSION:
        case X509_V_ERR_DIFFERENT_CRL_SCOPE:
        case X509_V_ERR_CRL_PATH_VALIDATION_ERROR:
            return true;
        default:
            return false;
    }
}

int SignatureVerifier::SkipTrustedRevocationCallback(int ok, X509_STORE_CTX* ctx) noexcept {
    if (ok == 1) {
        return ok;
    }

    int error = X509_STORE_CTX_get_error(ctx);
    if (!IsRevocationError(error)) {
        return ok;
    }

    // The chain holds the untrusted certificates first: depth 0 is the signer.
    // A depth from num_untrusted on is a certificate of the trust store.
    int depth = X509_STORE_CTX_get_error_depth(ctx);
    int num_untrusted = X509_STORE_CTX_get_num_untrusted(ctx);
    if (depth < num_untrusted) {
        return ok;
    }

    // OpenSSL calls this function from C code, so no exception may leave it.
    // The log line is only information, the verification continues without it.
    try {
        const char* error_string = X509_verify_cert_error_string(error);
        spdlog::info("Skipping the revocation check of trusted certificate at depth {}: {}", depth, error_string);
    } catch (...) {
        // Intentionally empty: an exception must not unwind through the C code of OpenSSL.
        // Losing the log line is harmless, the certificate is skipped either way.
    }

    return 1;
}

// Helper to verify certificate chain.
// Must be called after CMS_verify() so that signer certs are matched to signer infos.
bool SignatureVerifier::VerifyCertificateChain(CMS_ContentInfo* cms, X509_STORE* store,
                                               SignatureVerificationResultPtr& result,
                                               SignatureVerificationSettingsPtr settings) {
    X509_STORE_CTX* ctx = X509_STORE_CTX_new();
    if (!ctx) {
        spdlog::error("Failed to create X509_STORE_CTX: {}", CryptoUtils::GetLastOpensslError());

        result->SetStatus(SignatureVerificationStatus::CertificateUntrusted);
        result->SetMessage("Failed to initialize certificate verification context");
        result->SetCertificateTrusted(false);
        return false;
    }

    SCOPE_GUARD([ctx]() { X509_STORE_CTX_free(ctx); });

    // Get signer certificate (matched by CMS_verify())
    STACK_OF(CMS_SignerInfo)* si_stack = CMS_get0_SignerInfos(cms);
    if (!si_stack || sk_CMS_SignerInfo_num(si_stack) == 0) {
        spdlog::error("No signer info found in CMS signature");

        result->SetStatus(SignatureVerificationStatus::CertificateUntrusted);
        result->SetMessage("Failed to extract signer certificates from signature");
        result->SetCertificateTrusted(false);
        return false;
    }

    CMS_SignerInfo* si = sk_CMS_SignerInfo_value(si_stack, 0);
    X509* signer_cert = nullptr;
    CMS_SignerInfo_get0_algs(si, nullptr, &signer_cert, nullptr, nullptr);

    if (!signer_cert) {
        spdlog::error("Signer certificate is null after CMS_verify");

        result->SetStatus(SignatureVerificationStatus::CertificateUntrusted);
        result->SetMessage("Invalid signer certificate");
        result->SetCertificateTrusted(false);
        return false;
    }

    // Get certificate chain from CMS (untrusted certs for chain building).
    // CMS_get1_certs() returns a new STACK with new references; caller must free with sk_X509_pop_free.
    STACK_OF(X509)* cert_chain = CMS_get1_certs(cms);
    SCOPE_GUARD([cert_chain]() { if (cert_chain) sk_X509_pop_free(cert_chain, X509_free); });

    // Initialize verification context
    if (!X509_STORE_CTX_init(ctx, store, signer_cert, cert_chain)) {
        spdlog::error("Failed to initialize X509_STORE_CTX: {}", CryptoUtils::GetLastOpensslError());

        result->SetStatus(SignatureVerificationStatus::CertificateUntrusted);
        result->SetMessage("Failed to initialize certificate verification context");
        result->SetCertificateTrusted(false);
        return false;
    }

    // Check if signing time validation is requested
    if (!settings.empty() && settings->GetCheckSigningTimeFlag()) {
        time_t signing_time = 0;
        if (!SignatureVerifier::ExtractSigningTime(cms, &signing_time)) {
            // CheckSigningTimeFlag is set but signing time is not present in signature
            spdlog::error("CheckSigningTimeFlag is enabled but signing time not found in signature");
            result->SetStatus(SignatureVerificationStatus::Invalid);
            result->SetMessage("Signing time validation requested but signing time not found in signature");
            result->SetCertificateTrusted(false);
            return false;
        }

        // Validate certificate chain at signing time instead of current time
        X509_STORE_CTX_set_time(ctx, 0, signing_time);
        spdlog::info("Validating certificate chain at signing time: {}", signing_time);
    }

    // Accept any certificate in the trust store as the end of the chain.
    // Set on the context, not on the store, because the store can be shared
    // between verifications that use different settings.
    if (!settings.empty() && settings->GetAllowPartialChainFlag()) {
        X509_STORE_CTX_set_flags(ctx, X509_V_FLAG_PARTIAL_CHAIN);
        spdlog::info("AllowPartialChainFlag is enabled, a trusted intermediate certificate can end the chain");
    }

    // Check every certificate of the chain against the CRLs of the trust store.
    // Set on the context for the same reason as the partial chain flag.
    if (!settings.empty() && settings->GetCheckRevocationFlag()) {
        X509_STORE_CTX_set_flags(ctx, X509_V_FLAG_CRL_CHECK | X509_V_FLAG_CRL_CHECK_ALL);
        spdlog::info("CheckRevocationFlag is enabled, every certificate of the chain is checked against the CRLs");
    }

    // With a partial chain, the chain ends at a trusted intermediate certificate.
    // Its CRL is issued by a root that is not in the store, so it never verifies,
    // and every verification would give RevocationUnknown.
    // RFC 5280 does not check the revocation of the trust anchor, and OpenSSL 4.1 skips it.
    // Older versions check it, so the callback skips it for them.
    //
    // See also: https://github.com/openssl/openssl/pull/30945
    if (!settings.empty() && settings->GetAllowPartialChainFlag() && settings->GetCheckRevocationFlag()) {
        X509_STORE_CTX_set_verify_cb(ctx, SkipTrustedRevocationCallback);
    }

    // Check if certificate validation should be skipped
    if (!settings.empty() && settings->GetSkipCertificateValidation()) {
        spdlog::info("SkipCertificateValidation is enabled, bypassing X509 chain validation");
        result->SetCertificateTrusted(false);  // Mark as not trusted since validation was skipped
        return true;  // Allow verification to proceed without chain validation
    }

    // Verify the chain
    int verify_result = X509_verify_cert(ctx);

    if (verify_result != 1) {
        int error = X509_STORE_CTX_get_error(ctx);
        const char* error_str = X509_verify_cert_error_string(error);

        spdlog::info("Certificate chain validation failed: {}", error_str);

        // Set appropriate status based on error
        switch (error) {
            case X509_V_ERR_CERT_HAS_EXPIRED:
                result->SetStatus(SignatureVerificationStatus::CertificateExpired);
                break;
            case X509_V_ERR_CERT_NOT_YET_VALID:
                result->SetStatus(SignatureVerificationStatus::CertificateNotYetValid);
                break;
            case X509_V_ERR_CERT_REVOKED:
                result->SetStatus(SignatureVerificationStatus::CertificateRevoked);
                break;
            case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT:
            case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY:
            case X509_V_ERR_SELF_SIGNED_CERT_IN_CHAIN:
            case X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT:
                result->SetStatus(SignatureVerificationStatus::CertificateUntrusted);
                break;
            default:
                // Revocation checking is on, but no usable CRL says whether
                // the certificate is revoked. The revoked certificate has its own case above.
                if (IsRevocationError(error)) {
                    result->SetStatus(SignatureVerificationStatus::RevocationUnknown);
                    break;
                }

                result->SetStatus(SignatureVerificationStatus::CertificateUntrusted);
                break;
        }

        result->SetMessage(fmt::format("Certificate validation failed: {}", error_str));
        result->SetCertificateTrusted(false);

        return false;
    }

    result->SetCertificateTrusted(true);
    return true;
}

#endif

SignatureVerificationResultPtr SignatureVerifier::Verify(
    const Buffer& signed_data,
    const Buffer& signature_contents,
    TrustedCertificateStorePtr trusted_store,
    SignatureVerificationSettingsPtr settings) {

    auto result = make_deferred<SignatureVerificationResult>();

    // Settings are passed to verification functions for validation behavior control
    // Currently implemented: SkipCertificateValidation, AllowWeakAlgorithmsFlag, CheckSigningTimeFlag, AllowPartialChainFlag,
    // CheckRevocationFlag (CRLs of the trust store only)
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/157

#if VANILLAPDF_FEATURE_ENCRYPTION

    CryptoUtils::EnsureInitialized();

    // Parse CMS signature
    const unsigned char* sig_ptr = reinterpret_cast<const unsigned char*>(signature_contents.data());
    CMS_ContentInfo* cms = d2i_CMS_ContentInfo(nullptr, &sig_ptr, static_cast<long>(signature_contents.size()));

    if (!cms) {
        // A value that cannot be read proves nothing about the signed bytes
        std::string error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "Failed to parse CMS signature: {}", error);
    }

    SCOPE_GUARD([cms]() { CMS_ContentInfo_free(cms); });

    // Check the structure before the cryptographic verification, so that
    // only a real mismatch of the signed bytes is reported as Invalid
    const ASN1_OBJECT* content_type = CMS_get0_type(cms);
    int content_type_nid = OBJ_obj2nid(content_type);
    if (content_type_nid != NID_pkcs7_signed) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "CMS signature is not a SignedData, content type: {}", content_type_nid);
    }

    STACK_OF(CMS_SignerInfo)* signer_infos = CMS_get0_SignerInfos(cms);
    int signer_info_count = sk_CMS_SignerInfo_num(signer_infos);
    if (signer_info_count <= 0) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "CMS signature contains no signer");
    }

    // A detached signature has no encapsulated content. The encapsulated forms
    // (adbe.pkcs7.sha1 signs a digest, ETSI.RFC3161 a TSTInfo) are not supported.
    //
    // The call returns -1 only for a content type without content. SignedData
    // is checked above, so it returns 1 or 0 here.
    int is_detached = CMS_is_detached(cms);
    if (is_detached != 1) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::UnsupportedSignatureFormat,
            "CMS signature encapsulates its content, only detached signatures are supported");
    }

    // Match every signer with its certificate from the CMS. A signer without
    // a certificate has no key to check the signature with, so nothing is
    // proven about the signed bytes. Matched here rather than read from the
    // error of CMS_verify(), as MuPDF and PoDoFo do.
    //
    // The call returns -1 only when the CMS is not SignedData, checked above.
    // It counts only the signers it matched now, so each signer is checked.
    int matched_signers = CMS_set1_signers_certs(cms, nullptr, 0);
    if (matched_signers < 0) {
        std::string error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MalformedSignature,
            "Could not match the signer certificates: {}", error);
    }

    for (int signer_index = 0; signer_index < signer_info_count; signer_index++) {
        CMS_SignerInfo* signer_info = sk_CMS_SignerInfo_value(signer_infos, signer_index);

        X509* signer_certificate = nullptr;
        CMS_SignerInfo_get0_algs(signer_info, nullptr, &signer_certificate, nullptr, nullptr);
        if (signer_certificate == nullptr) {
            LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::MissingCertificate,
                "The CMS signature does not carry the certificate of signer {}", signer_index);
        }
    }

    // A memory BIO takes an int length. A longer length would wrap around,
    // and the signature would be checked against other bytes.
    auto signed_data_size = signed_data.size();
    if (!ValueConvertUtils::IsInRange<int>(signed_data_size)) {
        LOG_ERROR_AND_RETURN_RESULT(SignatureVerificationStatus::Unknown,
            "Signed data of {} bytes is larger than the {} bytes that can be verified", signed_data_size, std::numeric_limits<int>::max());
    }

    auto signed_data_size_converted = ValueConvertUtils::SafeConvert<int>(signed_data_size);

    // A failed allocation says nothing about the signature
    BIO* data_bio = BIO_new_mem_buf(signed_data.data(), signed_data_size_converted);
    if (!data_bio) {
        std::string error = CryptoUtils::GetLastOpensslError();
        LOG_ERROR_AND_THROW(CryptoErrorException, "Failed to create BIO from signed data: {}", error);
    }

    SCOPE_GUARD([data_bio]() { BIO_free(data_bio); });

    // Verify the signature cryptographically (certificate chain validated separately below).
    // CMS_DETACHED: content is supplied separately (PDF detached signatures).
    // CMS_BINARY: no MIME canonicalization (required for binary PDF data).
    // CMS_NOVERIFY: skip certificate chain validation (done separately below).
    int verify_result = CMS_verify(cms, nullptr, nullptr, data_bio, nullptr,
                                   CMS_DETACHED | CMS_BINARY | CMS_NOVERIFY);

    if (verify_result != 1) {
        std::string error;
        auto failure_status = SignatureVerifier::TakeVerifyFailure(error);

        spdlog::error("Cryptographic signature verification failed: {}", error);

        result->SetSignatureValid(false);
        result->SetStatus(failure_status);
        result->SetMessage(fmt::format("Signature verification failed: {}", error));

        // The signer is still reported, so that the caller can name who signed
        // a document that changed after signing. The signer certificates were
        // matched before CMS_verify().
        SignatureVerifier::ExtractCertificateChain(cms, result);
        return result;
    }

    result->SetSignatureValid(true);
    result->SetDocumentIntact(true);

    // Extract certificate chain (must be after CMS_verify() so signer cert is matched to signer info)
    SignatureVerifier::ExtractCertificateChain(cms, result);

    // Verify certificate chain with provided trusted store
    if (trusted_store.empty()) {
        spdlog::error("Trusted certificate store is required for signature verification");

        result->SetStatus(SignatureVerificationStatus::CertificateUntrusted);
        result->SetMessage("Trusted certificate store is required");
        return result;
    }

    X509_STORE* store = trusted_store->GetNativeHandle();
    if (!store) {
        spdlog::error("Trusted store native handle is null");

        result->SetStatus(SignatureVerificationStatus::CertificateUntrusted);
        result->SetMessage("Invalid trusted certificate store");
        return result;
    }

    bool chain_valid = SignatureVerifier::VerifyCertificateChain(cms, store, result, settings);
    if (!chain_valid) {
        // Status already set by VerifyCertificateChain
        return result;
    }

    // Check for weak cryptographic algorithms (MD5, SHA-1, weak key sizes)
    bool has_weak_algorithm = SignatureVerifier::IsWeakAlgorithm(cms, result);
    if (has_weak_algorithm) {
        // Check if weak algorithms are allowed by settings
        if (settings.empty() || !settings->GetAllowWeakAlgorithmsFlag()) {
            spdlog::info("Weak algorithm detected and AllowWeakAlgorithmsFlag is disabled");
            result->SetStatus(SignatureVerificationStatus::WeakAlgorithm);
            // Message already set by IsWeakAlgorithm
            return result;
        }
        spdlog::info("Weak algorithm detected but AllowWeakAlgorithmsFlag is enabled, continuing");
    }

    // All checks passed
    result->SetStatus(SignatureVerificationStatus::Valid);
    result->SetMessage("Signature is valid");

#else

    // No OpenSSL support
    (void)signed_data;
    (void)signature_contents;
    (void)trusted_store;

    spdlog::warn("Signature verification not available - OpenSSL support not compiled");
    result->SetStatus(SignatureVerificationStatus::Unknown);
    result->SetMessage("Signature verification requires OpenSSL support");

#endif

    return result;
}

} // vanillapdf
