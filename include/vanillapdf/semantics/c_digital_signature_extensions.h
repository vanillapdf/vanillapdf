#ifndef _C_DIGITAL_SIGNATURE_EXTENSIONS_H
#define _C_DIGITAL_SIGNATURE_EXTENSIONS_H

#include "vanillapdf/c_export.h"
#include "vanillapdf/c_handles.h"
#include "vanillapdf/c_values.h"
#include "vanillapdf/utils/c_signature_verifier.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /**
    * \file c_digital_signature_extensions.h
    * \brief Extension methods for DigitalSignature objects
    */

    /**
    * \ingroup group_documents
    * \brief Verify the digital signature in a PDF document
    * \param signature The digital signature object to verify
    * \param document The PDF document containing the signature
    * \param trusted_store Certificate store for chain validation (required)
    * \param settings Verification settings (optional, can be NULL for defaults)
    * \param result Output verification result
    *
    * This extension method:
    * 1. Checks the /SubFilter: only `adbe.pkcs7.detached` and `ETSI.CAdES.detached`
    *    are verified, any other value returns \ref SignatureStatus_UnsupportedSignatureFormat.
    *    A signature without /SubFilter is verified as a detached CMS.
    * 2. Extracts the ByteRange from the signature
    * 3. Reads the signed bytes from the document file using ByteRange
    * 4. Extracts the signature Contents (PKCS#7 blob)
    * 5. Calls SignatureVerifier_Verify with the extracted data
    * 6. Returns comprehensive verification result
    *
    * A signature without /ByteRange or /Contents, with a /ByteRange that is not
    * an even number of integers, that lies outside of the file or whose ranges
    * overlap or do not ascend, or with a
    * /Contents that is not a hexadecimal string, returns
    * \ref SignatureStatus_MalformedSignature with \ref VANILLAPDF_ERROR_SUCCESS,
    * so the caller can tell it from tampering.
    *
    * \note The document must be the same document from which the signature was obtained.
    *       If settings is NULL, default settings are used (all flags disabled).
    *       The validation time and the revocation check are as in
    *       \ref SignatureVerifier_Verify.
    *
    * \see SignatureVerifier_Verify for low-level signature verification
    */
    VANILLAPDF_API error_type CALLING_CONVENTION DigitalSignatureExtensions_Verify(
        DigitalSignatureHandle* signature,
        DocumentHandle* document,
        TrustedCertificateStoreHandle* trusted_store,
        SignatureVerificationSettingsHandle* settings,
        SignatureVerificationResultHandle** result
    );

#ifdef __cplusplus
};
#endif

#endif /* _C_DIGITAL_SIGNATURE_EXTENSIONS_H */
