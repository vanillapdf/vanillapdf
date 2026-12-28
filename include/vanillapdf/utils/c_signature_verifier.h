#ifndef _C_SIGNATURE_VERIFIER_H
#define _C_SIGNATURE_VERIFIER_H

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_handles.h"
#include "vanillapdf/c_values.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \file c_signature_verifier.h
    * \brief This file contains APIs for PDF signature verification
    */

    /**
    * \class TrustedCertificateStoreHandle
    * \extends IUnknownHandle
    * \ingroup group_utils
    * \brief Collection of trusted certificates for signature verification
    */

    /**
    * \class SignatureVerificationResultHandle
    * \extends IUnknownHandle
    * \ingroup group_utils
    * \brief Result of signature verification operation
    */


    /**
    * \brief Overall status of signature verification
    * \ingroup group_utils
    */
    typedef enum {
        SignatureStatus_Undefined = 0,          /**< Status not set (uninitialized) */
        SignatureStatus_Valid,                  /**< Signature is cryptographically valid */
        SignatureStatus_Invalid,                /**< The signature value does not match the signed bytes: the document was changed after signing, or the signature was not made with the signer key */
        SignatureStatus_CertificateExpired,     /**< Certificate has expired */
        SignatureStatus_CertificateNotYetValid, /**< Certificate not yet valid */
        SignatureStatus_CertificateRevoked,     /**< Certificate has been revoked. Returned only with \ref SignatureVerificationSettings_SetCheckRevocationFlag */
        SignatureStatus_CertificateUntrusted,   /**< Certificate chain not trusted */
        SignatureStatus_DocumentModified,       /**< Document modified after signing */
        SignatureStatus_WeakAlgorithm,          /**< Weak digest algorithm (MD5, SHA1) */
        SignatureStatus_MissingCertificate,     /**< The CMS does not carry the signer certificate, so the signature cannot be checked */
        SignatureStatus_Unknown,                /**< Unable to determine status */

        /**
        * Revocation checking is on (\ref SignatureVerificationSettings_SetCheckRevocationFlag),
        * but the revocation status of a certificate in the chain is not known:
        * no CRL of its issuer was found, or the CRL could not be used
        * (expired, not yet valid, or with a signature that does not verify).
        * The message of the result names the reason.
        */
        SignatureStatus_RevocationUnknown,

        SignatureStatus_MalformedSignature,     /**< Signature value or byte range cannot be read, so tampering is neither proven nor excluded */
        SignatureStatus_UnsupportedSignatureFormat /**< Signature encoding (/SubFilter) is not supported */
    } SignatureVerificationStatusType;

    /**
    * \memberof TrustedCertificateStoreHandle
    * @{
    */

    /**
    * \brief Create an empty trusted certificate store
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_Create(
        TrustedCertificateStoreHandle** result
    );

    /**
    * \brief Add a certificate from PEM format
    * \param handle The certificate store
    * \param pem_data PEM-encoded certificate data (null-terminated UTF-8 string)
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_AddCertificateFromPEM(
        TrustedCertificateStoreHandle* handle,
        const BufferHandle* pem_data
    );

    /**
    * \brief Add a certificate from DER format
    * \param handle The certificate store
    * \param der_data DER-encoded certificate data
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_AddCertificateFromDER(
        TrustedCertificateStoreHandle* handle,
        const BufferHandle* der_data
    );

    /**
    * \brief Add a certificate revocation list (CRL) from PEM format
    * \param handle The certificate store
    * \param pem_data PEM-encoded CRL data (`-----BEGIN X509 CRL-----`). It can
    * hold several CRLs, all of them are added. A damaged CRL fails the call,
    * and no CRL is added. Other PEM blocks, such as certificates, are ignored.
    *
    * The CRL is used only when revocation checking is on, see
    * \ref SignatureVerificationSettings_SetCheckRevocationFlag. Its signature
    * and validity period are checked during verification, not when it is added.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_AddCrlFromPEM(
        TrustedCertificateStoreHandle* handle,
        const BufferHandle* pem_data
    );

    /**
    * \brief Add a certificate revocation list (CRL) from DER format
    * \param handle The certificate store
    * \param der_data DER-encoded CRL data
    *
    * The CRL is used only when revocation checking is on, see
    * \ref SignatureVerificationSettings_SetCheckRevocationFlag. Its signature
    * and validity period are checked during verification, not when it is added.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_AddCrlFromDER(
        TrustedCertificateStoreHandle* handle,
        const BufferHandle* der_data
    );

    /**
    * \brief Load certificates from an OpenSSL hashed certificate directory (e.g., /etc/ssl/certs)
    * \param handle The certificate store
    * \param directory_path Path to the directory (UTF-8 encoded)
    *
    * The path is given to OpenSSL as a hashed certificate directory. A plain
    * directory of certificate files does not work, and this function does not
    * report an error for it. OpenSSL applies these rules:
    *
    * - **File names.** A certificate is found only by its file name,
    *   `<hash>.<N>`. `<hash>` is the subject name hash
    *   (`openssl x509 -subject_hash -noout -in ca.pem`), and `<N>` counts up
    *   from 0. CRLs use `<hash>.r<N>`, where `<hash>` is the hash of the
    *   issuer name of the CRL (`openssl crl -hash -noout -in crl.pem`). The
    *   search stops at the first missing number. Other files in the directory
    *   are ignored.
    * - **Format.** Each file holds one certificate or CRL, in PEM format.
    *   DER files are ignored without an error, and most CAs publish their CRLs
    *   in DER: convert them with `openssl crl -inform DER -outform PEM`. The
    *   CRLs are used only when revocation checking is on
    *   (\ref SignatureVerificationSettings_SetCheckRevocationFlag).
    * - **Errors.** A directory that does not exist, or that is empty, is not
    *   an error. The files are read only when a verification looks for an issuer.
    * - **On demand.** Certificates are read during verification and then
    *   cached. A certificate added to the directory later is also found.
    *   A CRL file is read once: a CRL file that is replaced later is not read
    *   again, and the store keeps the old CRL. A new CRL file with the next
    *   number (`<hash>.r1` after `<hash>.r0`) is read at the next verification,
    *   or create a new store.
    * - **Several directories.** The path is a list: `;` separates directories
    *   on Windows, `:` on other platforms. A directory name that contains the
    *   separator is split.
    *
    * `openssl rehash <directory>` or the `c_rehash` script creates the hash
    * names. Some Windows builds of OpenSSL do not have `openssl rehash`, and
    * `c_rehash` needs Perl. The names can also be made by hand with
    * `openssl x509 -subject_hash`.
    *
    * To load individual certificate files, use
    * \ref TrustedCertificateStore_AddCertificateFromPEM or
    * \ref TrustedCertificateStore_AddCertificateFromDER.
    * For the system store, use \ref TrustedCertificateStore_LoadSystemDefaults.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_LoadFromDirectory(
        TrustedCertificateStoreHandle* handle,
        string_type directory_path
    );

    /**
    * \brief Load system default trusted certificates
    * \param handle The certificate store
    *
    * On Windows: Uses Windows Certificate Store
    * On Linux/macOS: Uses OpenSSL default paths
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_LoadSystemDefaults(
        TrustedCertificateStoreHandle* handle
    );

    /**
    * \brief Reinterpret current object as \ref IUnknownHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_ToUnknown(
        TrustedCertificateStoreHandle* handle,
        IUnknownHandle** result
    );

    /**
    * \brief Convert \ref IUnknownHandle to \ref TrustedCertificateStoreHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_FromUnknown(
        IUnknownHandle* handle,
        TrustedCertificateStoreHandle** result
    );

    /**
    * \copydoc IUnknown_Release
    * \see \ref IUnknown_Release
    */
    VANILLAPDF_API error_type CALLING_CONVENTION TrustedCertificateStore_Release(
        TrustedCertificateStoreHandle* handle
    );

    /** @} */

    /**
    * \class SignatureVerifier
    * \ingroup group_utils
    * \brief Static utility class for PKCS#7 signature verification
    */

    /**
    * \memberof SignatureVerifier
    * @{
    */

    /**
    * \brief Verify digital signature (low-level API)
    * \param signed_data The raw bytes that were signed
    * \param signature_contents The PKCS#7 signature blob
    * \param trusted_store Trusted certificate store (required)
    * \param settings Verification settings (optional, can be NULL for defaults)
    * \param result Output verification result
    *
    * This is a low-level API that operates on raw bytes extracted from PDF.
    * If settings is NULL, default settings are used (all flags disabled).
    *
    * The time at which the certificates are validated is set by
    * \ref SignatureVerificationSettings_SetCheckSigningTimeFlag.
    *
    * \note Revocation is checked only with
    * \ref SignatureVerificationSettings_SetCheckRevocationFlag, and only against
    * the CRLs of the trust store. The verification makes no OCSP request and does
    * not read the revocation data that the document embeds (/DSS). It does no
    * network I/O.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerifier_Verify(
        const BufferHandle* signed_data,
        const BufferHandle* signature_contents,
        TrustedCertificateStoreHandle* trusted_store,
        SignatureVerificationSettingsHandle* settings,
        SignatureVerificationResultHandle** result
    );

    /** @} */

    /**
    * \memberof SignatureVerificationResultHandle
    * @{
    */

    /**
    * \brief Get overall verification status
    *
    * Only \ref SignatureStatus_Invalid proves that the signed bytes do not
    * match the signature. The verification reports these cases separately:
    * - \ref SignatureStatus_MalformedSignature: the /Contents is not a CMS
    *   SignedData with at least one signer, a signature dictionary has no
    *   /ByteRange or /Contents, the /ByteRange is not an even number of
    *   integers, lies outside of the file, or has ranges that overlap or do
    *   not ascend, the /Contents is not a hexadecimal string, or the signature
    *   cannot be checked: an algorithm that is not available, for example MD2
    *   or MD4 without the OpenSSL legacy provider, or a missing signed attribute.
    * - \ref SignatureStatus_MissingCertificate: the CMS does not carry the
    *   certificate of the signer, so there is no key to check the signature with.
    * - \ref SignatureStatus_Unknown: the signed data is larger than 2 GB, which
    *   the verification cannot read in one piece.
    * - \ref SignatureStatus_UnsupportedSignatureFormat: the /SubFilter is not
    *   `adbe.pkcs7.detached` or `ETSI.CAdES.detached`, or the CMS
    *   encapsulates its content instead of signing the document bytes detached.
    *   Examples are `adbe.pkcs7.sha1`, `adbe.x509.rsa_sha1` and the
    *   `ETSI.RFC3161` document timestamps.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_GetStatus(
        SignatureVerificationResultHandle* handle,
        SignatureVerificationStatusType* result
    );

    /**
    * \brief Get human-readable message describing verification result
    *
    * The buffer contains the text of the message without a null terminator.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_GetMessage(
        SignatureVerificationResultHandle* handle,
        BufferHandle** result
    );

    /**
    * \brief Check if signature is cryptographically valid
    *
    * False also when the signature could not be checked. Use
    * \ref SignatureVerificationResult_GetStatus to tell the cases apart.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_IsSignatureValid(
        SignatureVerificationResultHandle* handle,
        boolean_type* result
    );

    /**
    * \brief Check if document bytes are intact (ByteRange matches)
    *
    * True only when the signed bytes were checked and match the signature.
    * False does not mean that the document changed: only with
    * \ref SignatureStatus_Invalid it does. With
    * \ref SignatureStatus_MalformedSignature, \ref SignatureStatus_MissingCertificate,
    * \ref SignatureStatus_Unknown or \ref SignatureStatus_UnsupportedSignatureFormat
    * the bytes could not be checked, and
    * whether they changed is not known.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_IsDocumentIntact(
        SignatureVerificationResultHandle* handle,
        boolean_type* result
    );

    /**
    * \brief Check if certificate chain is trusted
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_IsCertificateTrusted(
        SignatureVerificationResultHandle* handle,
        boolean_type* result
    );

    /**
    * \brief Get signer's certificate (DER-encoded)
    *
    * Available whenever the CMS carries the signer certificate, also when the
    * signature does not match the signed bytes (\ref SignatureStatus_Invalid).
    * The same holds for the certificate chain and the signer common name.
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_GetSignerCertificate(
        SignatureVerificationResultHandle* handle,
        BufferHandle** result
    );

    /**
    * \brief Get number of certificates in the chain
    * \param handle The verification result
    * \param result Output certificate count (0 = signer, 1+ = intermediate/root)
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_GetCertificateChainCount(
        SignatureVerificationResultHandle* handle,
        size_type* result
    );

    /**
    * \brief Get certificate from chain at index
    * \param handle The verification result
    * \param index Certificate index (0 = signer, 1+ = intermediate/root)
    * \param result Output DER-encoded certificate
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_GetCertificateChainAt(
        SignatureVerificationResultHandle* handle,
        size_type index,
        BufferHandle** result
    );

    /**
    * \brief Get signer's common name from certificate
    *
    * The buffer contains the common name as UTF-8 text, without a null terminator.
    * The library converts the name from the string type the certificate stores it in
    * (UTF8String, PrintableString, T61String, BMPString or UniversalString).
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_GetSignerCommonName(
        SignatureVerificationResultHandle* handle,
        BufferHandle** result
    );

    /**
    * \brief Reinterpret current object as \ref IUnknownHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_ToUnknown(
        SignatureVerificationResultHandle* handle,
        IUnknownHandle** result
    );

    /**
    * \brief Convert \ref IUnknownHandle to \ref SignatureVerificationResultHandle
    * \trivial
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_FromUnknown(
        IUnknownHandle* handle,
        SignatureVerificationResultHandle** result
    );

    /**
    * \copydoc IUnknown_Release
    * \see \ref IUnknown_Release
    */
    VANILLAPDF_API error_type CALLING_CONVENTION SignatureVerificationResult_Release(
        SignatureVerificationResultHandle* handle
    );

    /** @} */

#ifdef __cplusplus
};
#endif

#endif /* _C_SIGNATURE_VERIFIER_H */
