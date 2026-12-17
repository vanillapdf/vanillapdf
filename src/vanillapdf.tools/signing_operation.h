#ifndef _VANILLAPDF_TOOLS_SIGNING_OPERATION_H
#define _VANILLAPDF_TOOLS_SIGNING_OPERATION_H

#include "tools_utils.h"

// A signing operation of a signing key. The constructor initializes it, and the destructor
// cleans it up unless Final already did, so every path out of the scope cleans it up.
//
// Usage:
//   SigningOperation signing_operation(signing_key, MessageDigestAlgorithmType_SHA256);
//   signing_operation.Update(data);
//   BufferGuard signature_value = signing_operation.Final();
//
// The methods throw ToolsException when the signing key fails.
class SigningOperation {
public:
    SigningOperation(SigningKeyHandle* signing_key, MessageDigestAlgorithmType algorithm);
    ~SigningOperation();

    SigningOperation(const SigningOperation&) = delete;
    SigningOperation& operator=(const SigningOperation&) = delete;

    void Update(BufferHandle* data);

    // Returns the signature value and cleans up the operation, reporting a failed cleanup
    BufferGuard Final();

private:
    SigningKeyHandle* m_signing_key = nullptr;
    bool m_cleaned_up = false;
};

#endif /* _VANILLAPDF_TOOLS_SIGNING_OPERATION_H */
