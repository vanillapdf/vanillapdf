#include "unittest.h"
#include "test_data.h"
#include "test_certificates.h"
#include "test_fixtures.h"
#include "handle_guard.h"

#include <cstring>

// The common name buffer holds exactly the name, with no trailing null, so
// the length is checked explicitly and the contents compared element wise.
static void ExpectBufferContent(BufferHandle* handle, const char* expected) {
    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(handle, &data, &size), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(size, strlen(expected));

    for (size_type i = 0; i < size; ++i) {
        EXPECT_EQ(data[i], expected[i]);
    }
}

#if VANILLAPDF_FEATURE_ENCRYPTION
#include <openssl/opensslv.h>
#endif

namespace signature_verification {

// Test certificate info for parameterized tests
struct CertificateTestInfo {
    const unsigned char* data;
    size_t size;
    const char* name;
    const char* password;
    const char* expected_cn;
    MessageDigestAlgorithmType digest;
};

// Define test certificates using the CMake-generated header
// All test certificates use password "test"
// CN values match the certificate Subject CN field
static const CertificateTestInfo TEST_CERTIFICATES[] = {
    {TEST_2KDSA_SHA256_CERTIFICATE, TEST_2KDSA_SHA256_CERTIFICATE_SIZE, "2kDSA_SHA256", "test", "Test_2kDSA_SHA256", MessageDigestAlgorithmType_SHA256},
    {TEST_4KRSA_SHA3_512_CERTIFICATE, TEST_4KRSA_SHA3_512_CERTIFICATE_SIZE, "4kRSA_SHA3_512", "test", "Test_4kRSA_SHA3_512", MessageDigestAlgorithmType_SHA256},
    {TEST_EC384_SHA512_CERTIFICATE, TEST_EC384_SHA512_CERTIFICATE_SIZE, "EC384_SHA512", "test", "Test_EC384_SHA512", MessageDigestAlgorithmType_SHA256},

    // The SHA-3 family as the CMS digest (ISO/TS 32001). OpenSSL does not
    // combine DSA with SHA-3 in CMS, so DSA keys are left out.
    {TEST_4KRSA_SHA3_512_CERTIFICATE, TEST_4KRSA_SHA3_512_CERTIFICATE_SIZE, "4kRSA_SHA3_512_DigestSHA3_256", "test", "Test_4kRSA_SHA3_512", MessageDigestAlgorithmType_SHA3_256},
    {TEST_4KRSA_SHA3_512_CERTIFICATE, TEST_4KRSA_SHA3_512_CERTIFICATE_SIZE, "4kRSA_SHA3_512_DigestSHA3_512", "test", "Test_4kRSA_SHA3_512", MessageDigestAlgorithmType_SHA3_512},
    {TEST_EC384_SHA512_CERTIFICATE, TEST_EC384_SHA512_CERTIFICATE_SIZE, "EC384_SHA512_DigestSHA3_384", "test", "Test_EC384_SHA512", MessageDigestAlgorithmType_SHA3_384},

    // Ed25519 CMS signing requires OpenSSL >= 3.2. Older versions (e.g. Ubuntu
    // system 3.0.x) fail in eddsa_digest_signverify_init when SHA-512 is passed as
    // the CMS digest algorithm. On OpenSSL >= 3.2 the signature uses SHA-512 as
    // RFC 8419 requires and is externally verifiable (e.g. pyhanko).
#if VANILLAPDF_FEATURE_ENCRYPTION && OPENSSL_VERSION_NUMBER >= 0x30200000L
    {TEST_ED25519_CERTIFICATE, TEST_ED25519_CERTIFICATE_SIZE, "ED25519", "test", "Test_ED25519", MessageDigestAlgorithmType_SHA512},
#endif

    // ML-DSA (FIPS 204) requires OpenSSL >= 3.5. The signature uses SHA-512 as
    // the CMS digest, which RFC 9882 recommends for every ML-DSA parameter set.
#if VANILLAPDF_FEATURE_ENCRYPTION && OPENSSL_VERSION_NUMBER >= 0x30500000L
    {TEST_MLDSA65_CERTIFICATE, TEST_MLDSA65_CERTIFICATE_SIZE, "MLDSA65", "test", "Test_MLDSA65", MessageDigestAlgorithmType_SHA512},
#endif

    // Ed448 signing is rejected as not supported until #320 (see
    // SigningKey.Ed448SignNotSupported). With signed attributes RFC 8419 3.1
    // requires the id-shake256-len digest algorithm, which no OpenSSL release
    // implements: OpenSSL 3.x would label the digest with the parameterless
    // id-shake256 of ISO/TS 32002 instead, and OpenSSL 4 refuses the signer.
    // RFC 8419 compliant Ed448 signatures (e.g. from pyhanko) cannot be verified
    // through CMS_verify on any version either.
    //{TEST_ED448_CERTIFICATE, TEST_ED448_CERTIFICATE_SIZE, "ED448", "test", "Test_ED448", MessageDigestAlgorithmType_Undefined},
};

// TrustedCertificateStore Tests

TEST(TrustedCertificateStore, CreateRelease) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(store.get(), nullptr);
}

TEST(TrustedCertificateStore, NullCheck) {
    EXPECT_EQ(TrustedCertificateStore_Create(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(TrustedCertificateStore_Release(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(TrustedCertificateStore, AddCertificateFromPEM_NullChecks) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    HandleGuard<BufferHandle, Buffer_Release> pem_buffer;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_Create(pem_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    // Null store check
    EXPECT_EQ(TrustedCertificateStore_AddCertificateFromPEM(nullptr, pem_buffer),
              VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null buffer check
    EXPECT_EQ(TrustedCertificateStore_AddCertificateFromPEM(store, nullptr),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(TrustedCertificateStore, AddCertificateFromDER_NullChecks) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    HandleGuard<BufferHandle, Buffer_Release> der_buffer;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_Create(der_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    // Null store check
    EXPECT_EQ(TrustedCertificateStore_AddCertificateFromDER(nullptr, der_buffer),
              VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null buffer check
    EXPECT_EQ(TrustedCertificateStore_AddCertificateFromDER(store, nullptr),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(TrustedCertificateStore, LoadFromDirectory_NullChecks) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);

    // Null store check
    EXPECT_EQ(TrustedCertificateStore_LoadFromDirectory(nullptr, "some_path"),
              VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null path check
    EXPECT_EQ(TrustedCertificateStore_LoadFromDirectory(store, nullptr),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(TrustedCertificateStore, LoadSystemDefaults_NullCheck) {
    EXPECT_EQ(TrustedCertificateStore_LoadSystemDefaults(nullptr),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(TrustedCertificateStore, ToUnknown_FromUnknown) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    HandleGuard<IUnknownHandle, IUnknown_Release> unknown;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store_back;

    // Create a TrustedCertificateStore
    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(store.get(), nullptr);

    // Convert to IUnknown
    ASSERT_EQ(TrustedCertificateStore_ToUnknown(store, unknown.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown.get(), nullptr);

    // Convert back to TrustedCertificateStore
    ASSERT_EQ(TrustedCertificateStore_FromUnknown(unknown, store_back.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(store_back.get(), nullptr);

    // The pointers should be the same (same underlying object)
    EXPECT_EQ(store.get(), store_back.get());

    // Cleanup - each conversion (ToUnknown/FromUnknown) adds a reference,
    // so we need to release: unknown (from ToUnknown), store_back (from FromUnknown),
    // and store (from original Create call)
}

TEST(TrustedCertificateStore, ToUnknown_NullChecks) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    IUnknownHandle* unknown = nullptr;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);

    // Null handle check
    EXPECT_EQ(TrustedCertificateStore_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null result check
    EXPECT_EQ(TrustedCertificateStore_ToUnknown(store, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(TrustedCertificateStore, FromUnknown_NullChecks) {
    TrustedCertificateStoreHandle* store = nullptr;

    // Null handle check
    EXPECT_EQ(TrustedCertificateStore_FromUnknown(nullptr, &store), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// SignatureVerifier Tests

TEST(SignatureVerifier, Verify_NullChecks) {
    HandleGuard<BufferHandle, Buffer_Release> signed_data;
    HandleGuard<BufferHandle, Buffer_Release> signature_contents;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    SignatureVerificationResultHandle* result = nullptr;

    ASSERT_EQ(Buffer_Create(signed_data.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_Create(signature_contents.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);

    // Null signed_data check
    EXPECT_EQ(SignatureVerifier_Verify(nullptr, signature_contents, store,
              nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null signature_contents check
    EXPECT_EQ(SignatureVerifier_Verify(signed_data, nullptr, store,
              nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null store check
    EXPECT_EQ(SignatureVerifier_Verify(signed_data, signature_contents, nullptr,
              nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null result check
    EXPECT_EQ(SignatureVerifier_Verify(signed_data, signature_contents, store,
              nullptr, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// SignatureVerificationResult Tests

TEST(SignatureVerificationResult, GetStatus_NullChecks) {
    SignatureVerificationStatusType status = SignatureStatus_Undefined;

    EXPECT_EQ(SignatureVerificationResult_GetStatus(nullptr, &status),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, GetMessage_NullChecks) {
    BufferHandle* message = nullptr;

    EXPECT_EQ(SignatureVerificationResult_GetMessage(nullptr, &message),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, IsSignatureValid_NullChecks) {
    boolean_type is_valid = VANILLAPDF_RV_FALSE;

    EXPECT_EQ(SignatureVerificationResult_IsSignatureValid(nullptr, &is_valid),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, IsDocumentIntact_NullChecks) {
    boolean_type is_intact = VANILLAPDF_RV_FALSE;

    EXPECT_EQ(SignatureVerificationResult_IsDocumentIntact(nullptr, &is_intact),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, IsCertificateTrusted_NullChecks) {
    boolean_type is_trusted = VANILLAPDF_RV_FALSE;

    EXPECT_EQ(SignatureVerificationResult_IsCertificateTrusted(nullptr, &is_trusted),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, GetSignerCertificate_NullChecks) {
    BufferHandle* cert = nullptr;

    EXPECT_EQ(SignatureVerificationResult_GetSignerCertificate(nullptr, &cert),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, GetSignerCommonName_NullChecks) {
    BufferHandle* common_name = nullptr;

    EXPECT_EQ(SignatureVerificationResult_GetSignerCommonName(nullptr, &common_name),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, GetCertificateChainCount_NullChecks) {
    size_type count = 0;

    EXPECT_EQ(SignatureVerificationResult_GetCertificateChainCount(nullptr, &count),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, GetCertificateChainAt_NullChecks) {
    BufferHandle* cert = nullptr;

    EXPECT_EQ(SignatureVerificationResult_GetCertificateChainAt(nullptr, 0, &cert),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, Release_NullCheck) {
    EXPECT_EQ(SignatureVerificationResult_Release(nullptr),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, ToUnknown_FromUnknown) {
    // Create a SignatureVerificationResult by performing a signature verification
    const char* test_message = "Test message for ToUnknown/FromUnknown";
    const size_t test_message_len = strlen(test_message);

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Step 1: Create signing key from test certificate
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_buffer.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_key.get(), nullptr);

    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key.get(), nullptr);

    // Step 2: Create signature
    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(test_message, test_message_len, message_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(message_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    // Step 3: Create trust store
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(trust_store.get(), nullptr);

    // Step 4: Verify signature to get a SignatureVerificationResult
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    // Step 5: Test ToUnknown/FromUnknown conversion
    HandleGuard<IUnknownHandle, IUnknown_Release> unknown;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> result_back;

    // Convert to IUnknown
    ASSERT_EQ(SignatureVerificationResult_ToUnknown(verify_result, unknown.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown.get(), nullptr);

    // Convert back to SignatureVerificationResult
    ASSERT_EQ(SignatureVerificationResult_FromUnknown(unknown, result_back.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(result_back.get(), nullptr);

    // The pointers should be the same (same underlying object)
    EXPECT_EQ(verify_result.get(), result_back.get());

    // Cleanup - each conversion (ToUnknown/FromUnknown) adds a reference,
    // so we need to release: unknown (from ToUnknown), result_back (from FromUnknown),
    // and verify_result (from original Verify call)
}

TEST(SignatureVerificationResult, ToUnknown_NullChecks) {
    // Create a SignatureVerificationResult for null checks
    const char* test_message = "Test message for null checks";
    const size_t test_message_len = strlen(test_message);

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Create a verification result
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(test_message, test_message_len, message_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    IUnknownHandle* unknown = nullptr;

    // Null handle check
    EXPECT_EQ(SignatureVerificationResult_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null result check
    EXPECT_EQ(SignatureVerificationResult_ToUnknown(verify_result, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationResult, FromUnknown_NullChecks) {
    SignatureVerificationResultHandle* result = nullptr;

    // Null handle check
    EXPECT_EQ(SignatureVerificationResult_FromUnknown(nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// SignatureVerificationSettings Tests

TEST(SignatureVerificationSettings, CreateAndGetDefaults) {
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;

    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    // Check default values (should all be false/disabled)
    boolean_type skip_cert_validation = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationSettings_GetSkipCertificateValidation(settings, &skip_cert_validation),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(skip_cert_validation, VANILLAPDF_RV_FALSE);

    boolean_type check_signing_time = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationSettings_GetCheckSigningTimeFlag(settings, &check_signing_time),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(check_signing_time, VANILLAPDF_RV_FALSE);

    boolean_type allow_weak = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationSettings_GetAllowWeakAlgorithmsFlag(settings, &allow_weak),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(allow_weak, VANILLAPDF_RV_FALSE);
}

TEST(SignatureVerificationSettings, SetAndGetSkipCertificateValidation) {
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;

    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    // Set to true
    ASSERT_EQ(SignatureVerificationSettings_SetSkipCertificateValidation(settings, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_SUCCESS);

    // Verify it was set
    boolean_type skip_cert_validation = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationSettings_GetSkipCertificateValidation(settings, &skip_cert_validation),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(skip_cert_validation, VANILLAPDF_RV_TRUE);

    // Set back to false
    ASSERT_EQ(SignatureVerificationSettings_SetSkipCertificateValidation(settings, VANILLAPDF_RV_FALSE),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SignatureVerificationSettings_GetSkipCertificateValidation(settings, &skip_cert_validation),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(skip_cert_validation, VANILLAPDF_RV_FALSE);
}

TEST(SignatureVerifier, SkipCertificateValidation_ExpiredCert_Integration) {
    // Note: EXPIRED_CERTIFICATE is an expired certificate
    // Test that SkipCertificateValidation allows verification despite expiration
    const char* test_message = "Test message for expired cert verification";
    const size_t test_message_len = strlen(test_message);

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Step 1: Create signing key from expired certificate
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(EXPIRED_CERTIFICATE),
                                     EXPIRED_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_buffer.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_key.get(), nullptr);

    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key.get(), nullptr);

    // Step 2: Create signature
    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(test_message),
                                     test_message_len, message_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(message_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignCleanup(signing_key),
              VANILLAPDF_ERROR_SUCCESS);

    // Step 3: Create trust store and add the signer certificate
    // (SIGNING_CERTIFICATE is self-signed, so we add it as a trusted root to isolate
    // expiration testing from trust issues)
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(trust_store.get(), nullptr);

    // Get certificate from the PKCS12 and add to trust store
    {
        HandleGuard<BufferHandle, Buffer_Release> cert_buffer;
        ASSERT_EQ(PKCS12Key_GetCertificate(pkcs12_key, cert_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(cert_buffer.get(), nullptr);

        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, cert_buffer),
                  VANILLAPDF_ERROR_SUCCESS);
    }

    // Step 4: Verify with default settings (SkipCertificateValidation disabled)
    // Should fail with CertificateExpired status
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    // Must explicitly fail with CertificateExpired (not just any failure)
    EXPECT_EQ(status, SignatureStatus_CertificateExpired);

    boolean_type is_cert_trusted = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationResult_IsCertificateTrusted(verify_result, &is_cert_trusted),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_cert_trusted, VANILLAPDF_RV_FALSE);  // Not trusted due to expiration

    verify_result = HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release>();

    // Step 5: Create settings with SkipCertificateValidation enabled
    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    ASSERT_EQ(SignatureVerificationSettings_SetSkipCertificateValidation(settings, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_SUCCESS);

    // Step 6: Verify again with SkipCertificateValidation enabled
    // Should now succeed since certificate validation is skipped
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              settings, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    // With SkipCertificateValidation, certificate errors are bypassed - must be Valid
    EXPECT_EQ(status, SignatureStatus_Valid);

    boolean_type is_signature_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);

    is_cert_trusted = VANILLAPDF_RV_FALSE;  // Reuse from Step 4
    ASSERT_EQ(SignatureVerificationResult_IsCertificateTrusted(verify_result, &is_cert_trusted),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_cert_trusted, VANILLAPDF_RV_FALSE);  // Still not trusted since validation was skipped
}

TEST(SignatureVerifier, SkipCertificateValidation_UntrustedRoot_Integration) {
    // Test self-signed certificate validation with SkipCertificateValidation
    const char* test_message = "Test message for self-signed cert verification";
    const size_t test_message_len = strlen(test_message);

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Step 1: Create signing key from test certificate (self-signed)
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_buffer.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_key.get(), nullptr);

    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key.get(), nullptr);

    // Step 2: Create signature
    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(test_message, test_message_len, message_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(message_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    // Step 3: Create empty trust store (certificate is self-signed, not in store)
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(trust_store.get(), nullptr);

    // Step 4: Verify with default settings (SkipCertificateValidation disabled - STRICT by default)
    // Should FAIL with CertificateUntrusted (secure by default)
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    // Should be CertificateUntrusted (strict by default - secure)
    EXPECT_EQ(status, SignatureStatus_CertificateUntrusted);

    boolean_type is_signature_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);  // Cryptographically valid

    boolean_type is_cert_trusted = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationResult_IsCertificateTrusted(verify_result, &is_cert_trusted),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_cert_trusted, VANILLAPDF_RV_FALSE);  // Not trusted (self-signed)

    verify_result = HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release>();

    // Step 5: Create settings with SkipCertificateValidation enabled
    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    ASSERT_EQ(SignatureVerificationSettings_SetSkipCertificateValidation(settings, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_SUCCESS);

    // Step 6: Verify again with SkipCertificateValidation enabled
    // Should now SUCCEED since certificate validation is skipped
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              settings, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    // With SkipCertificateValidation, certificate errors are bypassed
    EXPECT_EQ(status, SignatureStatus_Valid);

    is_signature_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);

    is_cert_trusted = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationResult_IsCertificateTrusted(verify_result, &is_cert_trusted),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_cert_trusted, VANILLAPDF_RV_FALSE);  // Still marked as not trusted
}

// Test CheckSigningTimeFlag - validates certificate chain at signing time
// TODO: Add negative test case - need ability to set custom signing time during signature creation
// Negative case: Sign with future date (beyond cert validity), verify should fail when CheckSigningTimeFlag enabled
TEST(SignatureVerifier, CheckSigningTimeFlag_Integration) {
    const char* test_message = "Test message for signing time verification";
    const size_t test_message_len = strlen(test_message);

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Step 1: Create signing key from test certificate
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_buffer.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_key.get(), nullptr);

    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key.get(), nullptr);

    // Step 2: Create message buffer
    ASSERT_EQ(Buffer_CreateFromData(test_message, test_message_len, message_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(message_buffer.get(), nullptr);

    // Step 3: Sign the message (includes signing time attribute with current time)
    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_buffer.get(), nullptr);
    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    // Step 4: Create trust store with self-signed certificate
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(trust_store.get(), nullptr);

    {
        HandleGuard<BufferHandle, Buffer_Release> cert_buffer;
        ASSERT_EQ(PKCS12Key_GetCertificate(pkcs12_key, cert_buffer.out()),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(cert_buffer.get(), nullptr);

        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, cert_buffer),
                  VANILLAPDF_ERROR_SUCCESS);
    }

    // Step 5: Verify WITHOUT CheckSigningTimeFlag (default behavior)
    // Since certificate is self-signed and added to trust store, it should pass
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    SignatureVerificationStatusType status;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(status, SignatureStatus_Valid);

    verify_result = HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release>();

    // Step 6: Verify WITH CheckSigningTimeFlag enabled
    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    ASSERT_EQ(SignatureVerificationSettings_SetCheckSigningTimeFlag(settings, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              settings, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(status, SignatureStatus_Valid);

    // Both pass since certificate is valid both now and at signing time
    // This test exercises the code path but doesn't test the negative scenario
    // TODO: To fully test, we need ability to sign with custom signing time:
    //   - Sign with date beyond cert validity (e.g., year 2100)
    //   - Without flag: validates at current time (2025) -> cert valid -> PASS
    //   - With flag: validates at signing time (2100) -> cert expired -> FAIL
}

// Parameterized test for weak algorithm detection
class WeakAlgorithmTest : public ::testing::TestWithParam<MessageDigestAlgorithmType> {
};

TEST_P(WeakAlgorithmTest, AllowWeakAlgorithmsFlag_Integration) {
    MessageDigestAlgorithmType weak_algorithm = GetParam();

    const char* test_message = "Test message for weak algorithm verification";
    const size_t test_message_len = strlen(test_message);

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Step 1: Create signing key from test certificate
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_buffer.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_key.get(), nullptr);

    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key.get(), nullptr);

    // Step 2: Create signature with weak algorithm
    ASSERT_EQ(SigningKey_SignInitialize(signing_key, weak_algorithm),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(test_message, test_message_len, message_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(message_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    // Step 3: Create trust store and add the signer certificate
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(trust_store.get(), nullptr);

    {
        HandleGuard<BufferHandle, Buffer_Release> cert_buffer;
        ASSERT_EQ(PKCS12Key_GetCertificate(pkcs12_key, cert_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(cert_buffer.get(), nullptr);

        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, cert_buffer),
                  VANILLAPDF_ERROR_SUCCESS);
    }

    // Step 4: Verify with default settings (AllowWeakAlgorithmsFlag disabled)
    // Should fail with WeakAlgorithm status
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    // Must fail with WeakAlgorithm status
    EXPECT_EQ(status, SignatureStatus_WeakAlgorithm);

    // The message must not count a null terminator in its size
    HandleGuard<BufferHandle, Buffer_Release> verification_message;
    ASSERT_EQ(SignatureVerificationResult_GetMessage(verify_result, verification_message.out()),
              VANILLAPDF_ERROR_SUCCESS);

    string_type verification_message_data = nullptr;
    size_type verification_message_size = 0;
    ASSERT_EQ(Buffer_GetData(verification_message, &verification_message_data, &verification_message_size),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_NE(verification_message_data, nullptr);
    ASSERT_GT(verification_message_size, static_cast<size_type>(0));
    EXPECT_NE(verification_message_data[verification_message_size - 1], '\0');

    boolean_type is_signature_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);  // Cryptographically valid, just weak

    verify_result = HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release>();

    // Step 5: Create settings with AllowWeakAlgorithmsFlag enabled
    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    ASSERT_EQ(SignatureVerificationSettings_SetAllowWeakAlgorithmsFlag(settings, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_SUCCESS);

    // Step 6: Verify again with AllowWeakAlgorithmsFlag enabled
    // Should now succeed despite weak algorithm
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              settings, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    // With AllowWeakAlgorithmsFlag, weak algorithms are allowed - must be Valid
    EXPECT_EQ(status, SignatureStatus_Valid);

    is_signature_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);
}

// Instantiate the parameterized test with different weak digest algorithms
// Note: This tests weak digest algorithms (si->digest_alg). The signature algorithm
// (si->digest_enc_alg) is determined by the key type + digest and is also checked.
// MD2 is excluded because it's disabled in modern OpenSSL builds.
static const MessageDigestAlgorithmType WEAK_DIGEST_ALGORITHMS[] = {
#if defined(VANILLAPDF_TEST_OPENSSL_LEGACY_PROVIDER)
    // MD4 is provided only by the OpenSSL legacy provider
    MessageDigestAlgorithmType_MD4,
#endif
    MessageDigestAlgorithmType_MD5,
    MessageDigestAlgorithmType_SHA1
};

INSTANTIATE_TEST_SUITE_P(
    WeakAlgorithms,
    WeakAlgorithmTest,
    ::testing::ValuesIn(WEAK_DIGEST_ALGORITHMS),
    [](const ::testing::TestParamInfo<MessageDigestAlgorithmType>& info) {
        switch (info.param) {
            case MessageDigestAlgorithmType_MD4:  return "MD4";
            case MessageDigestAlgorithmType_MD5:  return "MD5";
            case MessageDigestAlgorithmType_SHA1: return "SHA1";
            default: return "Unknown";
        }
    }
);

// AllowPartialChainFlag tests
//
// The chain is Test_Chain_Root -> Test_Chain_Intermediate -> Test_Chain_Leaf
// (scripts/generate_chain_certificates.py). The leaf PKCS#12 bag holds the
// intermediate, so the signature embeds it. The root is never embedded.

TEST(SignatureVerificationSettings, SetAndGetAllowPartialChainFlag) {
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;

    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    // Disabled by default, the same as OpenSSL
    boolean_type allow_partial_chain = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationSettings_GetAllowPartialChainFlag(settings, &allow_partial_chain),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(allow_partial_chain, VANILLAPDF_RV_FALSE);

    ASSERT_EQ(SignatureVerificationSettings_SetAllowPartialChainFlag(settings, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerificationSettings_GetAllowPartialChainFlag(settings, &allow_partial_chain),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(allow_partial_chain, VANILLAPDF_RV_TRUE);

    ASSERT_EQ(SignatureVerificationSettings_SetAllowPartialChainFlag(settings, VANILLAPDF_RV_FALSE),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerificationSettings_GetAllowPartialChainFlag(settings, &allow_partial_chain),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(allow_partial_chain, VANILLAPDF_RV_FALSE);
}

TEST(SignatureVerificationSettings, AllowPartialChainFlag_NullChecks) {
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type allow_partial_chain = VANILLAPDF_RV_FALSE;
    EXPECT_EQ(SignatureVerificationSettings_GetAllowPartialChainFlag(nullptr, &allow_partial_chain),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(SignatureVerificationSettings_GetAllowPartialChainFlag(settings, nullptr),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(SignatureVerificationSettings_SetAllowPartialChainFlag(nullptr, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

class PartialChainTest : public ::testing::Test {
protected:
    void SetUp() override {
        const char* test_message = "Test message for partial chain verification";
        const size_t test_message_len = strlen(test_message);

        HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
        HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
        HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;

        ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(TEST_CHAIN_LEAF_CERTIFICATE),
                                         TEST_CHAIN_LEAF_CERTIFICATE_SIZE, pkcs12_buffer.out()),
                  VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, "test", pkcs12_key.out()),
                  VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
                  VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(Buffer_CreateFromData(test_message, test_message_len, m_message.out()),
                  VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(SigningKey_SignUpdate(signing_key, m_message), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SigningKey_SignFinal(signing_key, m_signature.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(TrustedCertificateStore_Create(m_trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    }

    void Trust(const unsigned char* certificate, size_t certificate_size) {
        HandleGuard<BufferHandle, Buffer_Release> certificate_buffer;
        ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(certificate),
                                         certificate_size, certificate_buffer.out()),
                  VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(m_trust_store, certificate_buffer),
                  VANILLAPDF_ERROR_SUCCESS);
    }

    void Verify(boolean_type allow_partial_chain,
                SignatureVerificationStatusType expected_status,
                boolean_type expected_trusted) {
        HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
        HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

        ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SignatureVerificationSettings_SetAllowPartialChainFlag(settings, allow_partial_chain),
                  VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(SignatureVerifier_Verify(m_message, m_signature, m_trust_store,
                  settings, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(verify_result.get(), nullptr);

        SignatureVerificationStatusType status = SignatureStatus_Undefined;
        ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(status, expected_status);

        boolean_type is_signature_valid = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
                  VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);

        boolean_type is_certificate_trusted = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(SignatureVerificationResult_IsCertificateTrusted(verify_result, &is_certificate_trusted),
                  VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(is_certificate_trusted, expected_trusted);
    }

    HandleGuard<BufferHandle, Buffer_Release> m_message;
    HandleGuard<BufferHandle, Buffer_Release> m_signature;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> m_trust_store;
};

TEST_F(PartialChainTest, IntermediateOnly_FlagOff_Untrusted) {
    Trust(TEST_CHAIN_INTERMEDIATE_CERTIFICATE, TEST_CHAIN_INTERMEDIATE_CERTIFICATE_SIZE);
    Verify(VANILLAPDF_RV_FALSE, SignatureStatus_CertificateUntrusted, VANILLAPDF_RV_FALSE);
}

TEST_F(PartialChainTest, IntermediateOnly_FlagOn_Trusted) {
    Trust(TEST_CHAIN_INTERMEDIATE_CERTIFICATE, TEST_CHAIN_INTERMEDIATE_CERTIFICATE_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_Valid, VANILLAPDF_RV_TRUE);
}

TEST_F(PartialChainTest, IssuerNotInStore_FlagOn_Untrusted) {
    // Trust only an unrelated self-signed certificate: the flag must not
    // trust a chain that never reaches a certificate in the store
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<BufferHandle, Buffer_Release> unrelated_certificate;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_GetCertificate(pkcs12_key, unrelated_certificate.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(m_trust_store, unrelated_certificate),
              VANILLAPDF_ERROR_SUCCESS);

    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_CertificateUntrusted, VANILLAPDF_RV_FALSE);
}

TEST_F(PartialChainTest, RootInStore_FlagOff_Trusted) {
    Trust(TEST_CHAIN_ROOT_CERTIFICATE, TEST_CHAIN_ROOT_CERTIFICATE_SIZE);
    Verify(VANILLAPDF_RV_FALSE, SignatureStatus_Valid, VANILLAPDF_RV_TRUE);
}

TEST_F(PartialChainTest, RootInStore_FlagOn_Trusted) {
    Trust(TEST_CHAIN_ROOT_CERTIFICATE, TEST_CHAIN_ROOT_CERTIFICATE_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_Valid, VANILLAPDF_RV_TRUE);
}

// CheckRevocationFlag tests
//
// The chain is Test_Revocation_Root -> Test_Revocation_Intermediate ->
// Test_Revocation_Good and Test_Revocation_Revoked
// (scripts/generate_revocation_certificates.py). Test_Revocation_Root.crl
// covers the intermediate, Test_Revocation_Intermediate.crl covers the leaves
// and revokes Test_Revocation_Revoked. Test_Revocation_Expired.crl is an
// intermediate CRL that expired in 2000. Test_Revocation_Intermediate_PEM.crl
// is the intermediate CRL in PEM.

TEST(SignatureVerificationSettings, SetAndGetCheckRevocationFlag) {
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;

    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    // Disabled by default, so existing callers see no change
    boolean_type check_revocation = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationSettings_GetCheckRevocationFlag(settings, &check_revocation),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(check_revocation, VANILLAPDF_RV_FALSE);

    ASSERT_EQ(SignatureVerificationSettings_SetCheckRevocationFlag(settings, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerificationSettings_GetCheckRevocationFlag(settings, &check_revocation),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(check_revocation, VANILLAPDF_RV_TRUE);

    ASSERT_EQ(SignatureVerificationSettings_SetCheckRevocationFlag(settings, VANILLAPDF_RV_FALSE),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerificationSettings_GetCheckRevocationFlag(settings, &check_revocation),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(check_revocation, VANILLAPDF_RV_FALSE);
}

TEST(SignatureVerificationSettings, CheckRevocationFlag_NullChecks) {
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type check_revocation = VANILLAPDF_RV_FALSE;
    EXPECT_EQ(SignatureVerificationSettings_GetCheckRevocationFlag(nullptr, &check_revocation),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(SignatureVerificationSettings_GetCheckRevocationFlag(settings, nullptr),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(SignatureVerificationSettings_SetCheckRevocationFlag(nullptr, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(TrustedCertificateStore, AddCrl_NullChecks) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    HandleGuard<BufferHandle, Buffer_Release> crl_buffer;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_Create(crl_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(TrustedCertificateStore_AddCrlFromPEM(nullptr, crl_buffer), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(TrustedCertificateStore_AddCrlFromPEM(store, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(TrustedCertificateStore_AddCrlFromDER(nullptr, crl_buffer), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(TrustedCertificateStore_AddCrlFromDER(store, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(TrustedCertificateStore, AddCrl_NotACrl) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    HandleGuard<BufferHandle, Buffer_Release> certificate_buffer;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);

    // A certificate is valid DER and PEM input, but not a CRL
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(TEST_REVOCATION_ROOT_CERTIFICATE),
                                     TEST_REVOCATION_ROOT_CERTIFICATE_SIZE, certificate_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);

    EXPECT_NE(TrustedCertificateStore_AddCrlFromDER(store, certificate_buffer), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(TrustedCertificateStore_AddCrlFromPEM(store, certificate_buffer), VANILLAPDF_ERROR_SUCCESS);
}

TEST(TrustedCertificateStore, AddCrlFromPEM_DamagedSecondCrl) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    HandleGuard<BufferHandle, Buffer_Release> crl_buffer;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);

    // A valid CRL, then a PEM block whose content is not a CRL
    std::string pem_data(reinterpret_cast<const char*>(TEST_REVOCATION_INTERMEDIATE_PEM_CRL),
                         TEST_REVOCATION_INTERMEDIATE_PEM_CRL_SIZE);
    pem_data += "-----BEGIN X509 CRL-----\nAAAA\n-----END X509 CRL-----\n";

    ASSERT_EQ(Buffer_CreateFromData(pem_data.data(), pem_data.size(), crl_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_NE(TrustedCertificateStore_AddCrlFromPEM(store, crl_buffer), VANILLAPDF_ERROR_SUCCESS);
}

class RevocationTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_EQ(TrustedCertificateStore_Create(m_trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
        TrustCertificate(TEST_REVOCATION_ROOT_CERTIFICATE, TEST_REVOCATION_ROOT_CERTIFICATE_SIZE);
    }

    void TrustCertificate(const unsigned char* certificate, size_t certificate_size) {
        HandleGuard<BufferHandle, Buffer_Release> certificate_buffer;
        ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(certificate),
                                         certificate_size, certificate_buffer.out()),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(m_trust_store, certificate_buffer),
                  VANILLAPDF_ERROR_SUCCESS);
    }

    void Sign(const unsigned char* pkcs12, size_t pkcs12_size) {
        const char* test_message = "Test message for revocation checking";
        const size_t test_message_length = strlen(test_message);

        HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
        HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
        HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;

        ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(pkcs12), pkcs12_size, pkcs12_buffer.out()),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, "test", pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Buffer_CreateFromData(test_message, test_message_length, m_message.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SigningKey_SignUpdate(signing_key, m_message), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SigningKey_SignFinal(signing_key, m_signature.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);
    }

    void AddCrl(const unsigned char* crl, size_t crl_size) {
        HandleGuard<BufferHandle, Buffer_Release> crl_buffer;
        ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(crl), crl_size, crl_buffer.out()),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(TrustedCertificateStore_AddCrlFromDER(m_trust_store, crl_buffer), VANILLAPDF_ERROR_SUCCESS);
    }

    void AddCrlFromPem(const unsigned char* crl, size_t crl_size) {
        HandleGuard<BufferHandle, Buffer_Release> crl_buffer;
        ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(crl), crl_size, crl_buffer.out()),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(TrustedCertificateStore_AddCrlFromPEM(m_trust_store, crl_buffer), VANILLAPDF_ERROR_SUCCESS);
    }

    void AddAllCrls() {
        AddCrl(TEST_REVOCATION_ROOT_CRL, TEST_REVOCATION_ROOT_CRL_SIZE);
        AddCrl(TEST_REVOCATION_INTERMEDIATE_CRL, TEST_REVOCATION_INTERMEDIATE_CRL_SIZE);
    }

    void Verify(boolean_type check_revocation,
                SignatureVerificationStatusType expected_status,
                boolean_type expected_trusted,
                boolean_type skip_certificate_validation = VANILLAPDF_RV_FALSE) {
        HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
        HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

        ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SignatureVerificationSettings_SetCheckRevocationFlag(settings, check_revocation),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SignatureVerificationSettings_SetSkipCertificateValidation(settings, skip_certificate_validation),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SignatureVerificationSettings_SetAllowPartialChainFlag(settings, m_allow_partial_chain),
                  VANILLAPDF_ERROR_SUCCESS);

        ASSERT_EQ(SignatureVerifier_Verify(m_message, m_signature, m_trust_store,
                  settings, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(verify_result.get(), nullptr);

        SignatureVerificationStatusType status = SignatureStatus_Undefined;
        ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(status, expected_status);

        // Revocation never changes the cryptographic result
        boolean_type is_signature_valid = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
                  VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);

        boolean_type is_certificate_trusted = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(SignatureVerificationResult_IsCertificateTrusted(verify_result, &is_certificate_trusted),
                  VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(is_certificate_trusted, expected_trusted);
    }

    HandleGuard<BufferHandle, Buffer_Release> m_message;
    HandleGuard<BufferHandle, Buffer_Release> m_signature;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> m_trust_store;
    boolean_type m_allow_partial_chain = VANILLAPDF_RV_FALSE;
};

// The store trusts the intermediate only, without its root, as with the EU trusted lists.
// The CRL of the root, which covers the intermediate, cannot be verified without the root.
// The trusted intermediate is not checked, the leaf is.
//
// See also: https://github.com/openssl/openssl/pull/30945
class PartialChainRevocationTest : public RevocationTest {
protected:
    void SetUp() override {
        ASSERT_EQ(TrustedCertificateStore_Create(m_trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
        TrustCertificate(TEST_REVOCATION_INTERMEDIATE_CERTIFICATE, TEST_REVOCATION_INTERMEDIATE_CERTIFICATE_SIZE);
        m_allow_partial_chain = VANILLAPDF_RV_TRUE;
    }
};

TEST_F(PartialChainRevocationTest, Good_IntermediateCrl_Valid) {
    Sign(TEST_REVOCATION_GOOD_CERTIFICATE, TEST_REVOCATION_GOOD_CERTIFICATE_SIZE);
    AddCrl(TEST_REVOCATION_INTERMEDIATE_CRL, TEST_REVOCATION_INTERMEDIATE_CRL_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_Valid, VANILLAPDF_RV_TRUE);
}

TEST_F(PartialChainRevocationTest, Revoked_IntermediateCrl_Revoked) {
    Sign(TEST_REVOCATION_REVOKED_CERTIFICATE, TEST_REVOCATION_REVOKED_CERTIFICATE_SIZE);
    AddCrl(TEST_REVOCATION_INTERMEDIATE_CRL, TEST_REVOCATION_INTERMEDIATE_CRL_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_CertificateRevoked, VANILLAPDF_RV_FALSE);
}

TEST_F(PartialChainRevocationTest, Good_NoCrls_RevocationUnknown) {
    // The leaf is still checked, it needs the CRL of the intermediate
    Sign(TEST_REVOCATION_GOOD_CERTIFICATE, TEST_REVOCATION_GOOD_CERTIFICATE_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_RevocationUnknown, VANILLAPDF_RV_FALSE);
}

TEST_F(PartialChainRevocationTest, Good_ExpiredCrl_RevocationUnknown) {
    Sign(TEST_REVOCATION_GOOD_CERTIFICATE, TEST_REVOCATION_GOOD_CERTIFICATE_SIZE);
    AddCrl(TEST_REVOCATION_EXPIRED_CRL, TEST_REVOCATION_EXPIRED_CRL_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_RevocationUnknown, VANILLAPDF_RV_FALSE);
}

TEST_F(RevocationTest, Revoked_FlagOff_Valid) {
    // The default does not check revocation, even with the CRLs in the store
    Sign(TEST_REVOCATION_REVOKED_CERTIFICATE, TEST_REVOCATION_REVOKED_CERTIFICATE_SIZE);
    AddAllCrls();
    Verify(VANILLAPDF_RV_FALSE, SignatureStatus_Valid, VANILLAPDF_RV_TRUE);
}

TEST_F(RevocationTest, Good_AllCrls_Valid) {
    Sign(TEST_REVOCATION_GOOD_CERTIFICATE, TEST_REVOCATION_GOOD_CERTIFICATE_SIZE);
    AddAllCrls();
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_Valid, VANILLAPDF_RV_TRUE);
}

TEST_F(RevocationTest, Revoked_AllCrls_Revoked) {
    Sign(TEST_REVOCATION_REVOKED_CERTIFICATE, TEST_REVOCATION_REVOKED_CERTIFICATE_SIZE);
    AddAllCrls();
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_CertificateRevoked, VANILLAPDF_RV_FALSE);
}

TEST_F(RevocationTest, Revoked_PemCrl_Revoked) {
    // The CRL of the intermediate in PEM, the CRL of the root in DER
    Sign(TEST_REVOCATION_REVOKED_CERTIFICATE, TEST_REVOCATION_REVOKED_CERTIFICATE_SIZE);
    AddCrl(TEST_REVOCATION_ROOT_CRL, TEST_REVOCATION_ROOT_CRL_SIZE);
    AddCrlFromPem(TEST_REVOCATION_INTERMEDIATE_PEM_CRL, TEST_REVOCATION_INTERMEDIATE_PEM_CRL_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_CertificateRevoked, VANILLAPDF_RV_FALSE);
}

TEST_F(RevocationTest, Revoked_PemBundle_Revoked) {
    // One PEM file with the CRL of the root first, then the CRL of the intermediate
    Sign(TEST_REVOCATION_REVOKED_CERTIFICATE, TEST_REVOCATION_REVOKED_CERTIFICATE_SIZE);
    AddCrlFromPem(TEST_REVOCATION_BUNDLE_PEM_CRL, TEST_REVOCATION_BUNDLE_PEM_CRL_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_CertificateRevoked, VANILLAPDF_RV_FALSE);
}

TEST_F(RevocationTest, Good_PemBundle_Valid) {
    Sign(TEST_REVOCATION_GOOD_CERTIFICATE, TEST_REVOCATION_GOOD_CERTIFICATE_SIZE);
    AddCrlFromPem(TEST_REVOCATION_BUNDLE_PEM_CRL, TEST_REVOCATION_BUNDLE_PEM_CRL_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_Valid, VANILLAPDF_RV_TRUE);
}

TEST_F(RevocationTest, Good_NoCrls_RevocationUnknown) {
    Sign(TEST_REVOCATION_GOOD_CERTIFICATE, TEST_REVOCATION_GOOD_CERTIFICATE_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_RevocationUnknown, VANILLAPDF_RV_FALSE);
}

TEST_F(RevocationTest, Good_RootCrlMissing_RevocationUnknown) {
    // Every certificate of the chain is checked, so the intermediate
    // needs the CRL of the root as well
    Sign(TEST_REVOCATION_GOOD_CERTIFICATE, TEST_REVOCATION_GOOD_CERTIFICATE_SIZE);
    AddCrl(TEST_REVOCATION_INTERMEDIATE_CRL, TEST_REVOCATION_INTERMEDIATE_CRL_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_RevocationUnknown, VANILLAPDF_RV_FALSE);
}

TEST_F(RevocationTest, Good_ExpiredCrl_RevocationUnknown) {
    Sign(TEST_REVOCATION_GOOD_CERTIFICATE, TEST_REVOCATION_GOOD_CERTIFICATE_SIZE);
    AddCrl(TEST_REVOCATION_ROOT_CRL, TEST_REVOCATION_ROOT_CRL_SIZE);
    AddCrl(TEST_REVOCATION_EXPIRED_CRL, TEST_REVOCATION_EXPIRED_CRL_SIZE);
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_RevocationUnknown, VANILLAPDF_RV_FALSE);
}

TEST_F(RevocationTest, Revoked_SkipCertificateValidation_Valid) {
    // Without chain validation there is no revocation check either
    Sign(TEST_REVOCATION_REVOKED_CERTIFICATE, TEST_REVOCATION_REVOKED_CERTIFICATE_SIZE);
    AddAllCrls();
    Verify(VANILLAPDF_RV_TRUE, SignatureStatus_Valid, VANILLAPDF_RV_FALSE, VANILLAPDF_RV_TRUE);
}

// Real Certificate Tests

TEST(TrustedCertificateStore, AddCertificateFromPEM_Master) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;
    HandleGuard<BufferHandle, Buffer_Release> pem_buffer;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(store.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(MASTER_CERTIFICATE_PEM),
                                     MASTER_CERTIFICATE_PEM_SIZE, pem_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pem_buffer.get(), nullptr);

    // Add the master certificate in PEM format
    EXPECT_EQ(TrustedCertificateStore_AddCertificateFromPEM(store, pem_buffer),
              VANILLAPDF_ERROR_SUCCESS);
}

TEST(TrustedCertificateStore, LoadSystemDefaults) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> store;

    ASSERT_EQ(TrustedCertificateStore_Create(store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(store.get(), nullptr);

    // Load system default certificates
    EXPECT_EQ(TrustedCertificateStore_LoadSystemDefaults(store),
              VANILLAPDF_ERROR_SUCCESS);
}

// Complete Signature Creation and Verification Test
TEST(SignatureVerifier, CreateAndVerifySignature) {
    // Test message to sign
    const char* test_message = "Hello, World!";
    const size_t test_message_len = strlen(test_message);

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Step 1: Create PKCS12 key from test certificate
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_buffer.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_key.get(), nullptr);

    // Step 2: Convert PKCS12Key to SigningKey
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key.get(), nullptr);

    // Step 3: Create signature using SignInitialize/Update/Final
    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(test_message),
                                     test_message_len, message_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(message_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer),
              VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignCleanup(signing_key),
              VANILLAPDF_ERROR_SUCCESS);

    // Step 4: Create trust store (initially empty)
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(trust_store.get(), nullptr);

    // Step 5: First verification pass to extract signer certificate
    ASSERT_EQ(SignatureVerifier_Verify(
        message_buffer,
        signature_buffer,
        trust_store,
        nullptr,  // Use default settings
        verify_result.out()
    ), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    // Step 6: Extract signer certificate and add to trust store
    HandleGuard<BufferHandle, Buffer_Release> signer_cert;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCertificate(verify_result, signer_cert.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signer_cert.get(), nullptr);

    ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, signer_cert),
              VANILLAPDF_ERROR_SUCCESS);

    // Release first verification result
    verify_result = HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release>();

    // Step 7: Verify again with signer certificate now in trust store
    ASSERT_EQ(SignatureVerifier_Verify(
        message_buffer,
        signature_buffer,
        trust_store,
        nullptr,  // Use default settings
        verify_result.out()
    ), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    // Step 8: Check verification results
    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_signature_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
              VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_doc_intact = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsDocumentIntact(verify_result, &is_doc_intact),
              VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_cert_trusted = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsCertificateTrusted(verify_result, &is_cert_trusted),
              VANILLAPDF_ERROR_SUCCESS);

    // Get and validate signer common name
    HandleGuard<BufferHandle, Buffer_Release> common_name_buffer;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCommonName(verify_result, common_name_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(common_name_buffer.get(), nullptr);

    // Common name should be "Unit test signer" from SIGNING_CERTIFICATE
    ExpectBufferContent(common_name_buffer, "Unit test signer");

    // Validate certificate chain
    size_type chain_count = 0;
    ASSERT_EQ(SignatureVerificationResult_GetCertificateChainCount(verify_result, &chain_count),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_GT(chain_count, 0);  // Should have at least the signer certificate

    // Verify we can get certificates from the chain
    if (chain_count > 0) {
        HandleGuard<BufferHandle, Buffer_Release> chain_cert;
        ASSERT_EQ(SignatureVerificationResult_GetCertificateChainAt(verify_result, 0, chain_cert.out()),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(chain_cert.get(), nullptr);
    }

    // The chain count is outside of the chain
    HandleGuard<BufferHandle, Buffer_Release> beyond_cert;
    EXPECT_EQ(SignatureVerificationResult_GetCertificateChainAt(verify_result, chain_count, beyond_cert.out()),
              VANILLAPDF_ERROR_OUT_OF_RANGE);

    // Validate signature and document integrity
    // Note: We manually add the signer certificate to the trust store for testing
    EXPECT_EQ(status, SignatureStatus_Valid);
    EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);
    EXPECT_EQ(is_doc_intact, VANILLAPDF_RV_TRUE);
    EXPECT_EQ(is_cert_trusted, VANILLAPDF_RV_TRUE);
}

// The CMS still names its signer when the signed data changed, so the result
// reports the signer certificate, its common name and the chain
TEST(SignatureVerifier, ChangedDataStillReportsSigner) {
    const std::string signed_message = "Hello, World!";
    const std::string changed_message = "Hello, World?";

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> signed_buffer;
    HandleGuard<BufferHandle, Buffer_Release> changed_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(signed_message.data(), signed_message.size(), signed_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(changed_message.data(), changed_message.size(), changed_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignUpdate(signing_key, signed_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerifier_Verify(changed_buffer, signature_buffer, trust_store, nullptr, verify_result.out()),
              VANILLAPDF_ERROR_SUCCESS);

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(status, SignatureStatus_Invalid);

    boolean_type is_doc_intact = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationResult_IsDocumentIntact(verify_result, &is_doc_intact), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_doc_intact, VANILLAPDF_RV_FALSE);

    HandleGuard<BufferHandle, Buffer_Release> signer_certificate;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCertificate(verify_result, signer_certificate.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signer_certificate.get(), nullptr);

    HandleGuard<BufferHandle, Buffer_Release> common_name;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCommonName(verify_result, common_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferContent(common_name, "Unit test signer");

    size_type chain_count = 0;
    ASSERT_EQ(SignatureVerificationResult_GetCertificateChainCount(verify_result, &chain_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_GT(chain_count, 0);
}

// A common name stored as a BMPString (two bytes per character) is reported
// as UTF-8 text, not as its raw bytes. The name of Test_BMPString.pfx holds
// characters beyond Latin-1, so OpenSSL wrote it as a BMPString, see
// scripts/generate_bmpstring_certificate.py
TEST(SignatureVerifier, BMPStringCommonNameIsReportedAsUtf8) {
    const std::string message = "Hello, World!";

    // "Test_BMPString Žluťoučký kůň" in UTF-8, escaped so the source
    // encoding does not matter
    const char* expected_common_name =
        "Test_BMPString "
        "\xC5\xBD" "lu" "\xC5\xA5" "ou" "\xC4\x8D" "k" "\xC3\xBD" " "
        "k" "\xC5\xAF" "\xC5\x88";

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(TEST_BMPSTRING_CERTIFICATE),
                                     TEST_BMPSTRING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, "test", pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(message.data(), message.size(), message_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store, nullptr, verify_result.out()),
              VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> common_name;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCommonName(verify_result, common_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferContent(common_name, expected_common_name);
}

// Only a mismatch of the signed bytes is Invalid. A value that is no CMS
// proves nothing about the signed bytes and is reported separately.
TEST(SignatureVerifier, MalformedValueAndChangedDataAreReportedSeparately) {
    const std::string signed_message = "Hello, World!";
    const std::string changed_message = "Hello, World?";

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> signed_buffer;
    HandleGuard<BufferHandle, Buffer_Release> changed_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<BufferHandle, Buffer_Release> malformed_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(signed_message.data(), signed_message.size(), signed_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(changed_message.data(), changed_message.size(), changed_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignUpdate(signing_key, signed_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);

    // 16 zero bytes are no CMS
    const std::string zero_bytes(16, '\0');
    ASSERT_EQ(Buffer_CreateFromData(zero_bytes.data(), zero_bytes.size(), malformed_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> malformed_result;
    ASSERT_EQ(SignatureVerifier_Verify(signed_buffer, malformed_buffer, trust_store, nullptr, malformed_result.out()), VANILLAPDF_ERROR_SUCCESS);

    SignatureVerificationStatusType malformed_status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(malformed_result, &malformed_status), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(malformed_status, SignatureStatus_MalformedSignature);

    boolean_type malformed_intact = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationResult_IsDocumentIntact(malformed_result, &malformed_intact), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(malformed_intact, VANILLAPDF_RV_FALSE);

    // The valid signature over other bytes
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> changed_result;
    ASSERT_EQ(SignatureVerifier_Verify(changed_buffer, signature_buffer, trust_store, nullptr, changed_result.out()), VANILLAPDF_ERROR_SUCCESS);

    SignatureVerificationStatusType changed_status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(changed_result, &changed_status), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(changed_status, SignatureStatus_Invalid);

    boolean_type changed_signature_valid = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(changed_result, &changed_signature_valid), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(changed_signature_valid, VANILLAPDF_RV_FALSE);
}

// Verifies the raw signature of a message with an empty trust store
static void VerifyMessage(const std::string& message, const unsigned char* signature, size_t signature_size, SignatureVerificationStatusType* status, boolean_type* is_document_intact) {
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    ASSERT_EQ(Buffer_CreateFromData(message.data(), message.size(), message_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(signature), signature_size, signature_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store, nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, status), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureVerificationResult_IsDocumentIntact(verify_result, is_document_intact), VANILLAPDF_ERROR_SUCCESS);
}

// Without the signer certificate there is no key to check the signature with,
// which proves nothing about the signed bytes
TEST(SignatureVerifier, SignatureWithoutSignerCertificateIsMissingCertificate) {
    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    boolean_type is_document_intact = VANILLAPDF_RV_TRUE;
    ASSERT_NO_FATAL_FAILURE(VerifyMessage("Hello, World!", SIGNED_DATA_WITHOUT_CERTIFICATES_DER, SIGNED_DATA_WITHOUT_CERTIFICATES_DER_SIZE, &status, &is_document_intact));
    EXPECT_EQ(status, SignatureStatus_MissingCertificate);
    EXPECT_EQ(is_document_intact, VANILLAPDF_RV_FALSE);
}

// A ContentInfo of the type Data carries no signature
TEST(SignatureVerifier, CmsThatIsNoSignedDataIsMalformed) {
    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    boolean_type is_document_intact = VANILLAPDF_RV_TRUE;
    ASSERT_NO_FATAL_FAILURE(VerifyMessage("Hello, World!", DATA_CONTENT_INFO_DER, DATA_CONTENT_INFO_DER_SIZE, &status, &is_document_intact));
    EXPECT_EQ(status, SignatureStatus_MalformedSignature);
}

// A SignedData without a SignerInfo carries no signature value to check
TEST(SignatureVerifier, SignedDataWithoutSignerIsMalformed) {
    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    boolean_type is_document_intact = VANILLAPDF_RV_TRUE;
    ASSERT_NO_FATAL_FAILURE(VerifyMessage("Hello, World!", SIGNED_DATA_WITHOUT_SIGNERS_DER, SIGNED_DATA_WITHOUT_SIGNERS_DER_SIZE, &status, &is_document_intact));
    EXPECT_EQ(status, SignatureStatus_MalformedSignature);
}

// A PDF signature signs the document bytes detached. A CMS that carries its
// content, such as adbe.pkcs7.sha1 or a document timestamp, is not checked.
TEST(SignatureVerifier, SignatureWithEncapsulatedContentIsUnsupported) {
    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    boolean_type is_document_intact = VANILLAPDF_RV_TRUE;
    ASSERT_NO_FATAL_FAILURE(VerifyMessage("Hello, World!", SIGNED_DATA_ENCAPSULATED_DER, SIGNED_DATA_ENCAPSULATED_DER_SIZE, &status, &is_document_intact));
    EXPECT_EQ(status, SignatureStatus_UnsupportedSignatureFormat);
    EXPECT_EQ(is_document_intact, VANILLAPDF_RV_FALSE);
}

// DigitalSignatureExtensions Tests

TEST(DigitalSignatureExtensions, Verify_NullChecks) {
    DigitalSignatureHandle* signature = nullptr;
    DocumentHandle* document = nullptr;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    SignatureVerificationResultHandle* result = nullptr;

    // Create minimal objects for null checks
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);

    // Null signature check
    EXPECT_EQ(DigitalSignatureExtensions_Verify(nullptr, document, trust_store,
              nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null document check
    EXPECT_EQ(DigitalSignatureExtensions_Verify(signature, nullptr, trust_store,
              nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null trust store check
    EXPECT_EQ(DigitalSignatureExtensions_Verify(signature, document, nullptr,
              nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // Null result check
    EXPECT_EQ(DigitalSignatureExtensions_Verify(signature, document, trust_store,
              nullptr, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(DigitalSignatureExtensions, SignAndVerifyDocument) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<DateHandle, Date_Release> signing_time;
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> signature_settings;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<InteractiveFormHandle, InteractiveForm_Release> acro_form;
    HandleGuard<FieldHandle, Field_Release> field;
    HandleGuard<SignatureFieldHandle, SignatureField_Release> sig_field;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Step 1: Create a simple PDF document in memory
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(source_stream.get(), nullptr);

    ASSERT_EQ(File_CreateStream(source_stream, "memory_source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(source_file.get(), nullptr);

    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(source_document.get(), nullptr);

    // Step 2: Set up signing key from test certificate
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_buffer.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pkcs12_key.get(), nullptr);

    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key.get(), nullptr);

    ASSERT_EQ(Date_CreateCurrent(signing_time.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_time.get(), nullptr);

    // Step 3: Create signature settings
    ASSERT_EQ(DocumentSignatureSettings_Create(signature_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_settings.get(), nullptr);

    ASSERT_EQ(DocumentSignatureSettings_SetSigningKey(signature_settings, signing_key),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetDigest(signature_settings, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningTime(signature_settings, signing_time),
              VANILLAPDF_ERROR_SUCCESS);

    // Step 4: Create separate memory stream for signed PDF (avoiding GitHub issue #156)
    ASSERT_EQ(InputOutputStream_CreateFromMemory(signed_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signed_stream.get(), nullptr);

    ASSERT_EQ(File_CreateStream(signed_stream, "memory_signed.pdf", signed_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signed_file.get(), nullptr);

    // Step 5: Sign the document from source to signed stream
    ASSERT_EQ(Document_Sign(source_document, signed_file, signature_settings),
              VANILLAPDF_ERROR_SUCCESS);

    // Release source resources (no longer needed)
    source_document = HandleGuard<DocumentHandle, Document_Release>();
    source_file = HandleGuard<FileHandle, File_Release>();
    signed_file = HandleGuard<FileHandle, File_Release>();

    // Step 6: Open the signed document from memory
    ASSERT_EQ(File_OpenStream(signed_stream, "memory_signed.pdf", signed_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signed_file.get(), nullptr);

    ASSERT_EQ(Document_OpenFile(signed_file, signed_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signed_document.get(), nullptr);

    // Step 7: Get the signature field from the signed document
    ASSERT_EQ(Document_GetCatalog(signed_document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(catalog.get(), nullptr);

    ASSERT_EQ(Catalog_GetAcroForm(catalog, acro_form.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(acro_form.get(), nullptr);

    HandleGuard<FieldTreeHandle, FieldTree_Release> field_tree;
    ASSERT_EQ(InteractiveForm_GetFieldTree(acro_form, field_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type field_count = 0;
    ASSERT_EQ(FieldTree_GetFieldCount(field_tree, &field_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_GT(field_count, 0);

    ASSERT_EQ(FieldTree_GetField(field_tree, 0, field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field.get(), nullptr);

    ASSERT_EQ(SignatureField_FromField(field, sig_field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(sig_field.get(), nullptr);

    ASSERT_EQ(SignatureField_GetValue(sig_field, digital_signature.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(digital_signature.get(), nullptr);

    // Step 8: Verify signature (first pass to extract certificate)
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(trust_store.get(), nullptr);

    ASSERT_EQ(DigitalSignatureExtensions_Verify(digital_signature, signed_document, trust_store,
              nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    // Extract signer certificate and add to trust store
    {
        HandleGuard<BufferHandle, Buffer_Release> signer_cert;
        ASSERT_EQ(SignatureVerificationResult_GetSignerCertificate(verify_result, signer_cert.out()),
                  VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(signer_cert.get(), nullptr);

        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, signer_cert),
                  VANILLAPDF_ERROR_SUCCESS);
    }

    verify_result = HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release>();

    // Step 9: Verify signature again with certificate in trust store
    ASSERT_EQ(DigitalSignatureExtensions_Verify(digital_signature, signed_document, trust_store,
              nullptr, verify_result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(verify_result.get(), nullptr);

    // Step 10: Validate the verification result
    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_signature_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
              VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_doc_intact = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsDocumentIntact(verify_result, &is_doc_intact),
              VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_cert_trusted = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsCertificateTrusted(verify_result, &is_cert_trusted),
              VANILLAPDF_ERROR_SUCCESS);

    // Get and validate signer common name
    HandleGuard<BufferHandle, Buffer_Release> common_name_buffer;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCommonName(verify_result, common_name_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(common_name_buffer.get(), nullptr);

    ExpectBufferContent(common_name_buffer, "Unit test signer");

    // Validate results
    EXPECT_EQ(status, SignatureStatus_Valid);
    EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE);
    EXPECT_EQ(is_doc_intact, VANILLAPDF_RV_TRUE);
    EXPECT_EQ(is_cert_trusted, VANILLAPDF_RV_TRUE);
}

// Parameterized test for different certificate/key types (DSA, EC, ED25519, RSA)
class CertificateTypeTest : public ::testing::TestWithParam<CertificateTestInfo> {
};

TEST_P(CertificateTypeTest, SignAndVerify_Integration) {
    const CertificateTestInfo& cert_info = GetParam();

    const char* test_message = "Test message for key type verification";
    const size_t test_message_len = strlen(test_message);

    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<BufferHandle, Buffer_Release> message_buffer;
    HandleGuard<BufferHandle, Buffer_Release> signature_buffer;
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> verify_result;

    // Step 1: Create signing key from test certificate
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(cert_info.data),
                                     cert_info.size, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS) << "Failed to create buffer for " << cert_info.name;
    ASSERT_NE(pkcs12_buffer.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, cert_info.password, pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS) << "Failed to create PKCS12 key for " << cert_info.name;
    ASSERT_NE(pkcs12_key.get(), nullptr);

    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS) << "Failed to convert to SigningKey for " << cert_info.name;
    ASSERT_NE(signing_key.get(), nullptr);

    // Step 2: Create signature with the digest of the test case
    // (SHA-512 for Ed25519 per RFC 8419, SHA-2 or SHA-3 for RSA/DSA/EC)
    ASSERT_EQ(SigningKey_SignInitialize(signing_key, cert_info.digest),
              VANILLAPDF_ERROR_SUCCESS) << "Failed to initialize signing for " << cert_info.name;

    ASSERT_EQ(Buffer_CreateFromData(test_message, test_message_len, message_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(message_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignUpdate(signing_key, message_buffer),
              VANILLAPDF_ERROR_SUCCESS) << "Failed to update signature for " << cert_info.name;

    ASSERT_EQ(SigningKey_SignFinal(signing_key, signature_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS) << "Failed to finalize signature for " << cert_info.name;
    ASSERT_NE(signature_buffer.get(), nullptr);

    ASSERT_EQ(SigningKey_SignCleanup(signing_key), VANILLAPDF_ERROR_SUCCESS);

    // Step 3: Create trust store and add the signer certificate
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(trust_store.get(), nullptr);

    {
        HandleGuard<BufferHandle, Buffer_Release> cert_buffer;
        ASSERT_EQ(PKCS12Key_GetCertificate(pkcs12_key, cert_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(cert_buffer.get(), nullptr);

        ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, cert_buffer),
                  VANILLAPDF_ERROR_SUCCESS);
    }

    // Step 4: Create settings with SkipCertificateValidation (test certs are self-signed)
    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    ASSERT_EQ(SignatureVerificationSettings_SetSkipCertificateValidation(settings, VANILLAPDF_RV_TRUE),
              VANILLAPDF_ERROR_SUCCESS);

    // Step 5: Verify signature
    ASSERT_EQ(SignatureVerifier_Verify(message_buffer, signature_buffer, trust_store,
              settings, verify_result.out()), VANILLAPDF_ERROR_SUCCESS)
        << "Failed to verify signature for " << cert_info.name;
    ASSERT_NE(verify_result.get(), nullptr);

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(verify_result, &status),
              VANILLAPDF_ERROR_SUCCESS);

    // Signature must be valid
    EXPECT_EQ(status, SignatureStatus_Valid) << "Signature verification failed for " << cert_info.name;

    boolean_type is_signature_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(SignatureVerificationResult_IsSignatureValid(verify_result, &is_signature_valid),
              VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_signature_valid, VANILLAPDF_RV_TRUE) << "Signature not valid for " << cert_info.name;

    // Step 6: Verify signer common name
    HandleGuard<BufferHandle, Buffer_Release> common_name_buffer;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCommonName(verify_result, common_name_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(common_name_buffer.get(), nullptr);

    SCOPED_TRACE(cert_info.name);
    ExpectBufferContent(common_name_buffer, cert_info.expected_cn);
}

// Instantiate the parameterized test with different certificate types
INSTANTIATE_TEST_SUITE_P(
    CertificateTypes,
    CertificateTypeTest,
    ::testing::ValuesIn(TEST_CERTIFICATES),
    [](const ::testing::TestParamInfo<CertificateTestInfo>& info) {
        return std::string(info.param.name);
    }
);

#if VANILLAPDF_FEATURE_ENCRYPTION

// Ed448 signing is rejected on every OpenSSL version until #320, so the
// result does not depend on the OpenSSL the library is built with.
TEST(SigningKey, Ed448SignNotSupported) {
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(TEST_ED448_CERTIFICATE),
                                     TEST_ED448_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, "test", pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_NOT_SUPPORTED);
}

#endif /* VANILLAPDF_FEATURE_ENCRYPTION */

#if VANILLAPDF_FEATURE_ENCRYPTION && OPENSSL_VERSION_NUMBER >= 0x30200000L

// RFC 8419 requires SHA-512 for Ed25519; a different digest is rejected, not replaced
TEST(SigningKey, Ed25519RejectsOtherDigest) {
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(TEST_ED25519_CERTIFICATE),
                                     TEST_ED25519_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, "test", pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_PARAMETER_VALUE);
}

#endif

#if VANILLAPDF_FEATURE_ENCRYPTION && OPENSSL_VERSION_NUMBER < 0x30200000L

// EdDSA CMS signing needs OpenSSL >= 3.2; older versions report it as not supported
TEST(SigningKey, Ed25519SignNotSupportedBeforeOpenSSL32) {
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(TEST_ED25519_CERTIFICATE),
                                     TEST_ED25519_CERTIFICATE_SIZE, pkcs12_buffer.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, "test", pkcs12_key.out()),
              VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()),
              VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(SigningKey_SignInitialize(signing_key, MessageDigestAlgorithmType_SHA256),
              VANILLAPDF_ERROR_NOT_SUPPORTED);
}

#endif

// SignatureVerificationSettings ToUnknown/FromUnknown Tests

TEST(SignatureVerificationSettings, ToUnknown_FromUnknown) {
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    HandleGuard<IUnknownHandle, IUnknown_Release> unknown;
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings_back;

    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings.get(), nullptr);

    ASSERT_EQ(SignatureVerificationSettings_ToUnknown(settings, unknown.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown.get(), nullptr);

    ASSERT_EQ(SignatureVerificationSettings_FromUnknown(unknown, settings_back.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(settings_back.get(), nullptr);

    EXPECT_EQ(settings.get(), settings_back.get());
}

TEST(SignatureVerificationSettings, ToUnknown_NullChecks) {
    HandleGuard<SignatureVerificationSettingsHandle, SignatureVerificationSettings_Release> settings;
    IUnknownHandle* unknown = nullptr;

    ASSERT_EQ(SignatureVerificationSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(SignatureVerificationSettings_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(SignatureVerificationSettings_ToUnknown(settings, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(SignatureVerificationSettings, FromUnknown_NullChecks) {
    SignatureVerificationSettingsHandle* settings = nullptr;

    EXPECT_EQ(SignatureVerificationSettings_FromUnknown(nullptr, &settings), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// Field and DigitalSignature ToUnknown/FromUnknown Tests
// Uses a signed document to obtain real Field and DigitalSignature handles

TEST(FieldAndDigitalSignature, ToUnknown_FromUnknown) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<DateHandle, Date_Release> signing_time;
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> signature_settings;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<InteractiveFormHandle, InteractiveForm_Release> acro_form;
    HandleGuard<FieldHandle, Field_Release> field;
    HandleGuard<SignatureFieldHandle, SignatureField_Release> sig_field;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> digital_signature;

    // Create and sign a document to get Field and DigitalSignature handles
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "memory_source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
                                     SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_CreateCurrent(signing_time.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DocumentSignatureSettings_Create(signature_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningKey(signature_settings, signing_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetDigest(signature_settings, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningTime(signature_settings, signing_time), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InputOutputStream_CreateFromMemory(signed_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(signed_stream, "memory_signed.pdf", signed_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Sign(source_document, signed_file, signature_settings), VANILLAPDF_ERROR_SUCCESS);

    source_document = HandleGuard<DocumentHandle, Document_Release>();
    source_file = HandleGuard<FileHandle, File_Release>();
    signed_file = HandleGuard<FileHandle, File_Release>();

    ASSERT_EQ(File_OpenStream(signed_stream, "memory_signed.pdf", signed_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(signed_file, signed_document.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_GetCatalog(signed_document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetAcroForm(catalog, acro_form.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FieldTreeHandle, FieldTree_Release> reloaded_field_tree;
    ASSERT_EQ(InteractiveForm_GetFieldTree(acro_form, reloaded_field_tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FieldTree_GetField(reloaded_field_tree, 0, field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field.get(), nullptr);

    ASSERT_EQ(SignatureField_FromField(field, sig_field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureField_GetValue(sig_field, digital_signature.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(digital_signature.get(), nullptr);

    // Test Field_ToUnknown / Field_FromUnknown
    {
        HandleGuard<IUnknownHandle, IUnknown_Release> unknown;
        HandleGuard<FieldHandle, Field_Release> field_back;

        ASSERT_EQ(Field_ToUnknown(field, unknown.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(unknown.get(), nullptr);

        ASSERT_EQ(Field_FromUnknown(unknown, field_back.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(field_back.get(), nullptr);

        EXPECT_EQ(field.get(), field_back.get());
    }

    // Test DigitalSignature_ToUnknown / DigitalSignature_FromUnknown
    {
        HandleGuard<IUnknownHandle, IUnknown_Release> unknown;
        HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> sig_back;

        ASSERT_EQ(DigitalSignature_ToUnknown(digital_signature, unknown.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(unknown.get(), nullptr);

        ASSERT_EQ(DigitalSignature_FromUnknown(unknown, sig_back.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(sig_back.get(), nullptr);

        EXPECT_EQ(digital_signature.get(), sig_back.get());
    }
}

} // namespace signature_verification
