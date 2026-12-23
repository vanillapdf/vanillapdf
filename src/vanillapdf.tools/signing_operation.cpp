#include "signing_operation.h"

SigningOperation::SigningOperation(SigningKeyHandle* signing_key, MessageDigestAlgorithmType algorithm) : m_signing_key(signing_key) {
    THROW_IF_NOT_SUCCESS(SigningKey_SignInitialize(m_signing_key, algorithm));
}

SigningOperation::~SigningOperation() {

    // The cleanup runs exactly once, here, on every path out of the scope, the same
    // as in the DocumentSigner of the library. Its result is ignored: a destructor
    // must not throw, and the signature value is complete by then.
    SigningKey_SignCleanup(m_signing_key);
}

void SigningOperation::Update(BufferHandle* data) {
    THROW_IF_NOT_SUCCESS(SigningKey_SignUpdate(m_signing_key, data));
}

BufferGuard SigningOperation::Final() {

    // SigningKey_SignFinal gives the caller its own reference, so the value stays valid after the cleanup
    BufferGuard result;
    THROW_IF_NOT_SUCCESS(SigningKey_SignFinal(m_signing_key, result.out()));
    return result;
}
