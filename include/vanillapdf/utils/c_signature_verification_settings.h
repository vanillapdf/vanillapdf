#ifndef _C_SIGNATURE_VERIFICATION_SETTINGS_H
#define _C_SIGNATURE_VERIFICATION_SETTINGS_H

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_handles.h"
#include "vanillapdf/c_values.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \file c_signature_verification_settings.h
    * \brief This file contains APIs for configuring signature verification behavior
    */

    /**
    * \class SignatureVerificationSettingsHandle
    * \extends IUnknownHandle
    * \ingroup group_utils
    * \brief Configuration settings for signature verification
    */

    /**
    * \memberof SignatureVerificationSettingsHandle
    * @{
    */

    /**
    * \brief Create new signature verification settings with default values
    * \param result Output handle to created settings
    * \return Error code
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_Create(
        SignatureVerificationSettingsHandle** result
    );

    /**
    * \brief Get certificate revocation checking flag
    * \param handle The settings handle
    * \param result Output flag value
    * \return Error code
    * \see \ref SignatureVerificationSettings_SetCheckRevocationFlag
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_GetCheckRevocationFlag(
        SignatureVerificationSettingsHandle* handle,
        boolean_type* result
    );

    /**
    * \brief Set certificate revocation checking flag
    *
    * By default (false), revocation is not checked.
    *
    * When set to true, every certificate of the chain is checked against a CRL
    * of its issuer (OpenSSL `X509_V_FLAG_CRL_CHECK` and `X509_V_FLAG_CRL_CHECK_ALL`).
    * The CRLs come from the trust store only:
    *
    * - \ref TrustedCertificateStore_AddCrlFromPEM and \ref TrustedCertificateStore_AddCrlFromDER
    * - the `<hash>.r<N>` files of a \ref TrustedCertificateStore_LoadFromDirectory directory
    *
    * The library does not download CRLs, does not read the revocation data
    * that a document embeds, and does not use OCSP.
    *
    * The result of the check:
    *
    * - A revoked certificate gives \ref SignatureStatus_CertificateRevoked.
    * - A certificate without a usable CRL of its issuer gives
    *   \ref SignatureStatus_RevocationUnknown: the CRL is missing, expired or
    *   not yet valid, or its signature does not verify.
    *
    * The CRLs are checked at the validation time. With
    * \ref SignatureVerificationSettings_SetCheckSigningTimeFlag that is the
    * signing time, so a CRL issued after the signature was made is not yet
    * valid and gives \ref SignatureStatus_RevocationUnknown.
    *
    * With \ref SignatureVerificationSettings_SetAllowPartialChainFlag, the
    * certificates of the trust store are not checked: the check stops at the
    * trusted certificate that ends the chain, as in RFC 5280. Its CRL is issued
    * by a root that does not have to be in the store. When the signing
    * certificate itself is in the store, it ends the chain, so no certificate
    * is checked and the result can be \ref SignatureStatus_Valid.
    *
    * The flag has no effect with \ref SignatureVerificationSettings_SetSkipCertificateValidation.
    *
    * \param handle The settings handle
    * \param value Flag value to set
    * \return Error code
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_SetCheckRevocationFlag(
        SignatureVerificationSettingsHandle* handle,
        boolean_type value
    );

    /**
    * \brief Get skip certificate validation flag
    * \param handle The settings handle
    * \param result Output flag value
    * \return Error code
    *
    * When enabled, signature verification will skip X509 certificate chain
    * validation. The cryptographic signature is still verified, but the
    * certificate chain is not validated against the trust store.
    *
    * \note Effect on verification result when enabled:
    * - SignatureVerificationResult_GetStatus() returns SignatureStatus_Valid
    *   (assuming the cryptographic signature is correct)
    * - SignatureVerificationResult_IsSignatureValid() returns VANILLAPDF_RV_TRUE
    * - SignatureVerificationResult_IsCertificateTrusted() returns VANILLAPDF_RV_FALSE
    *
    * The IsCertificateTrusted flag remains false because the certificate chain
    * was not actually verified - we cannot claim trust for something we did not check.
    * This provides transparency: a Valid status with IsCertificateTrusted=false
    * indicates that validation was bypassed rather than successfully completed.
    *
    * \warning This is a security bypass intended for testing/debugging only.
    * In production, certificates should be properly added to the trust store.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_GetSkipCertificateValidation(
        SignatureVerificationSettingsHandle* handle,
        boolean_type* result
    );

    /**
    * \brief Set skip certificate validation flag
    * \param handle The settings handle
    * \param value Flag value to set (true to skip validation, false for full validation)
    * \return Error code
    *
    * When set to true, certificate chain validation is bypassed entirely.
    * The cryptographic signature is still verified, but no X509 chain validation
    * is performed. This allows signatures with expired, self-signed, or untrusted
    * certificates to pass verification.
    *
    * \note When validation is skipped, SignatureVerificationResult_IsCertificateTrusted()
    * will return VANILLAPDF_RV_FALSE, even though the overall status may be Valid.
    * This accurately reflects that trust was not established through verification.
    *
    * \warning Setting this to true bypasses important security checks including:
    * certificate expiration, trust chain validation, and root CA verification.
    * Only use for testing or when you explicitly trust the signer through
    * out-of-band means.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_SetSkipCertificateValidation(
        SignatureVerificationSettingsHandle* handle,
        boolean_type value
    );

    /**
    * \brief Get check signing time flag
    * \param handle The settings handle
    * \param result Output flag value
    * \return Error code
    *
    * \see \ref SignatureVerificationSettings_SetCheckSigningTimeFlag
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_GetCheckSigningTimeFlag(
        SignatureVerificationSettingsHandle* handle,
        boolean_type* result
    );

    /**
    * \brief Set check signing time flag
    * \param handle The settings handle
    * \param value Flag value to set
    * \return Error code
    *
    * Selects the time at which the certificate chain is validated, which
    * decides \ref SignatureStatus_CertificateExpired and
    * \ref SignatureStatus_CertificateNotYetValid:
    *
    * - **Off (default).** The current time of the computer.
    * - **On.** The `signingTime` signed attribute of the first signer in the
    *   CMS signature (PKCS #9). A signature without this attribute is
    *   reported as \ref SignatureStatus_Invalid.
    *
    * The signer chooses the `signingTime` value, and nothing else confirms it.
    * It is not the /M entry of the signature dictionary, and it is not the
    * time of a signature timestamp token or a document timestamp: those are
    * not read. A signer with an expired certificate can therefore put a time
    * in its validity period into the signature.
    *
    * The time is used only for the certificate validity periods. It does not
    * change how the signature value is checked.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_SetCheckSigningTimeFlag(
        SignatureVerificationSettingsHandle* handle,
        boolean_type value
    );

    /**
    * \brief Get allow weak algorithms flag
    * \param handle The settings handle
    * \param result Output flag value
    * \return Error code
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_GetAllowWeakAlgorithmsFlag(
        SignatureVerificationSettingsHandle* handle,
        boolean_type* result
    );

    /**
    * \brief Set allow weak algorithms flag (MD5, SHA-1, RSA < 2048 bits)
    * \param handle The settings handle
    * \param value Flag value to set
    * \return Error code
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_SetAllowWeakAlgorithmsFlag(
        SignatureVerificationSettingsHandle* handle,
        boolean_type value
    );

    /**
    * \brief Get allow partial chain flag
    * \param handle The settings handle
    * \param result Output flag value
    * \return Error code
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_GetAllowPartialChainFlag(
        SignatureVerificationSettingsHandle* handle,
        boolean_type* result
    );

    /**
    * \brief Set allow partial chain flag
    *
    * By default (false), the certificate chain must end at a self-signed root
    * in the trust store. A trusted intermediate certificate alone is not enough.
    * This is also the OpenSSL default.
    *
    * When set to true, the chain is complete as soon as it reaches any certificate
    * in the trust store (OpenSSL `X509_V_FLAG_PARTIAL_CHAIN`). Use it for trust
    * anchors that are issuing CAs, such as the qualified CAs of the EU trusted lists.
    *
    * \warning With this flag, every certificate in the trust store is a trust anchor.
    * Add only certificates that you trust as issuers.
    *
    * \param handle The settings handle
    * \param value Flag value to set
    * \return Error code
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_SetAllowPartialChainFlag(
        SignatureVerificationSettingsHandle* handle,
        boolean_type value
    );

    /**
    * \brief Reinterpret current object as \ref IUnknownHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_ToUnknown(
        SignatureVerificationSettingsHandle* handle,
        IUnknownHandle** result
    );

    /**
    * \brief Convert \ref IUnknownHandle to \ref SignatureVerificationSettingsHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_FromUnknown(
        IUnknownHandle* handle,
        SignatureVerificationSettingsHandle** result
    );

    /**
    * \copydoc IUnknown_Release
    * \see \ref IUnknown_Release
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationSettings_Release(
        SignatureVerificationSettingsHandle* handle
    );

    /** @} */

#ifdef __cplusplus
};
#endif

#endif /* _C_SIGNATURE_VERIFICATION_SETTINGS_H */
