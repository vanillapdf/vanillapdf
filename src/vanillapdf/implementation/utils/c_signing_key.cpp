#include "precompiled.h"

#include "utils/license_info.h"
#include "utils/signing_key_interface.h"

#include "vanillapdf/utils/c_signing_key.h"
#include "implementation/c_helper.h"

#include <fmt/core.h>

using namespace vanillapdf;
using namespace vanillapdf::syntax;

class CustomSigningKey : public ISigningKey {
public:
    CustomSigningKey(
        SigningKey_Initialize_Function sign_init,
        SigningKey_Update_Function sign_update,
        SigningKey_Final_Function sign_final,
        SigningKey_Cleanup_Function sign_cleanup,
        void* user_data
    ) : m_init(sign_init),
        m_update(sign_update),
        m_final(sign_final),
        m_cleanup(sign_cleanup),
        m_user_data(user_data) {

        // These are only assertions, because those parameters shall be handled
        // at the function call level.
        // RETURN_ERROR_PARAM_VALUE_IF_NULL(initialize);
        // If any of the parameters is nullptr, the function will crash
        // on its invocation.

        assert(m_init != nullptr && "Invalid initialization pointer");
        assert(m_update != nullptr && "Invalid update pointer");
        assert(m_final != nullptr && "Invalid final pointer");
        assert(m_cleanup != nullptr && "Invalid cleanup pointer");

        // Document signature is a licensed feature
        if (!LicenseInfo::IsValid()) {
            LOG_ERROR_AND_THROW(LicenseRequiredException, "Custom signing key is a licensed feature");
        }
    }

    void SignInitialize(MessageDigestAlgorithm algorithm) override {

        MessageDigestAlgorithmType algorithm_type;
        switch (algorithm) {
            case MessageDigestAlgorithm::Undefined:
                algorithm_type = MessageDigestAlgorithmType_Undefined; break;
            case MessageDigestAlgorithm::MDNULL:
                algorithm_type = MessageDigestAlgorithmType_MDNULL; break;
            case MessageDigestAlgorithm::MD2:
                algorithm_type = MessageDigestAlgorithmType_MD2; break;
            case MessageDigestAlgorithm::MD4:
                algorithm_type = MessageDigestAlgorithmType_MD4; break;
            case MessageDigestAlgorithm::MD5:
                algorithm_type = MessageDigestAlgorithmType_MD5; break;
            case MessageDigestAlgorithm::SHA1:
                algorithm_type = MessageDigestAlgorithmType_SHA1; break;
            case MessageDigestAlgorithm::SHA224:
                algorithm_type = MessageDigestAlgorithmType_SHA224; break;
            case MessageDigestAlgorithm::SHA256:
                algorithm_type = MessageDigestAlgorithmType_SHA256; break;
            case MessageDigestAlgorithm::SHA384:
                algorithm_type = MessageDigestAlgorithmType_SHA384; break;
            case MessageDigestAlgorithm::SHA512:
                algorithm_type = MessageDigestAlgorithmType_SHA512; break;
            case MessageDigestAlgorithm::MDC2:
                algorithm_type = MessageDigestAlgorithmType_MDC2; break;
            case MessageDigestAlgorithm::RIPEMD160:
                algorithm_type = MessageDigestAlgorithmType_RIPEMD160; break;
            case MessageDigestAlgorithm::WHIRLPOOL:
                algorithm_type = MessageDigestAlgorithmType_WHIRLPOOL; break;
            case MessageDigestAlgorithm::SHA3_256:
                algorithm_type = MessageDigestAlgorithmType_SHA3_256; break;
            case MessageDigestAlgorithm::SHA3_384:
                algorithm_type = MessageDigestAlgorithmType_SHA3_384; break;
            case MessageDigestAlgorithm::SHA3_512:
                algorithm_type = MessageDigestAlgorithmType_SHA3_512; break;
            default:
                LOG_ERROR_AND_THROW(CryptoErrorException,"Unknown digest algorithm: {:d}", static_cast<int32_t>(algorithm));
        }

        error_type rv = m_init(m_user_data, algorithm_type);
        if (VANILLAPDF_ERROR_SUCCESS != rv) {
            LOG_ERROR_AND_THROW(UserCancelledException, "Custom key sign init operation returned: {}", rv);
        }
    }

    void SignUpdate(const Buffer& data) override {
        auto input_handle = reinterpret_cast<const BufferHandle*>(&data);
        error_type rv = m_update(m_user_data, input_handle);
        if (VANILLAPDF_ERROR_SUCCESS != rv) {
            LOG_ERROR_AND_THROW(UserCancelledException, "Custom key sign update operation returned: {}", rv);
        }
    }

    void SignUpdate(IInputStreamPtr data, types::stream_size length) override {
        // TODO support input stream on interface
        auto buffer = data->Read(length);
        SignUpdate(buffer);
    }

    BufferPtr SignFinal() override {
        BufferHandle* output_ptr = nullptr;

        error_type rv = m_final(m_user_data, &output_ptr);
        if (VANILLAPDF_ERROR_SUCCESS != rv) {
            LOG_ERROR_AND_THROW(UserCancelledException, "Custom key sign final operation returned: {}", rv);
        }

        if (output_ptr == nullptr) {
            LOG_ERROR_AND_THROW(UserCancelledException, "Custom key sign final operation succeeded, but did not fill the signed data pointer");
        }

        auto result = reinterpret_cast<Buffer*>(output_ptr);
        return BufferPtr(result);
    }

    void SignCleanup() override {
        error_type rv = m_cleanup(m_user_data);
        if (VANILLAPDF_ERROR_SUCCESS != rv) {
            LOG_ERROR_AND_THROW(UserCancelledException, "Custom key sign cleanup operation returned: {}", rv);
        }
    }

private:
    SigningKey_Initialize_Function m_init;
    SigningKey_Update_Function m_update;
    SigningKey_Final_Function m_final;
    SigningKey_Cleanup_Function m_cleanup;

    void* m_user_data;
};

VANILLAPDF_API error_type CALLING_CONVENTION SigningKey_CreateCustom(
    SigningKey_Initialize_Function sign_init,
    SigningKey_Update_Function sign_update,
    SigningKey_Final_Function sign_final,
    SigningKey_Cleanup_Function sign_cleanup,
    void* user_data,
    SigningKeyHandle** result
) {
    RETURN_ERROR_PARAM_VALUE_IF_NULL(sign_init);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(sign_update);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(sign_final);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(sign_cleanup);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        Deferred<CustomSigningKey> key = make_deferred<CustomSigningKey>(sign_init, sign_update, sign_final, sign_cleanup, user_data);
        auto ptr = static_cast<ISigningKey*>(key.AddRefGet());
        *result = reinterpret_cast<SigningKeyHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION SigningKey_ToUnknown(SigningKeyHandle* handle, IUnknownHandle** result) {
    return SafeObjectConvert<ISigningKey, IUnknown, SigningKeyHandle, IUnknownHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION SigningKey_FromUnknown(IUnknownHandle* handle, SigningKeyHandle** result) {
    return SafeObjectConvert<IUnknown, ISigningKey, IUnknownHandle, SigningKeyHandle>(handle, result);
}

VANILLAPDF_API error_type CALLING_CONVENTION SigningKey_SignInitialize(
    SigningKeyHandle* handle,
    MessageDigestAlgorithmType algorithm) {

    ISigningKey* key = reinterpret_cast<ISigningKey*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(key);

    try {
        MessageDigestAlgorithm cpp_algorithm;
        switch (algorithm) {
            case MessageDigestAlgorithmType_Undefined:
                cpp_algorithm = MessageDigestAlgorithm::Undefined; break;
            case MessageDigestAlgorithmType_MDNULL:
                cpp_algorithm = MessageDigestAlgorithm::MDNULL; break;
            case MessageDigestAlgorithmType_MD2:
                cpp_algorithm = MessageDigestAlgorithm::MD2; break;
            case MessageDigestAlgorithmType_MD4:
                cpp_algorithm = MessageDigestAlgorithm::MD4; break;
            case MessageDigestAlgorithmType_MD5:
                cpp_algorithm = MessageDigestAlgorithm::MD5; break;
            case MessageDigestAlgorithmType_SHA1:
                cpp_algorithm = MessageDigestAlgorithm::SHA1; break;
            case MessageDigestAlgorithmType_SHA224:
                cpp_algorithm = MessageDigestAlgorithm::SHA224; break;
            case MessageDigestAlgorithmType_SHA256:
                cpp_algorithm = MessageDigestAlgorithm::SHA256; break;
            case MessageDigestAlgorithmType_SHA384:
                cpp_algorithm = MessageDigestAlgorithm::SHA384; break;
            case MessageDigestAlgorithmType_SHA512:
                cpp_algorithm = MessageDigestAlgorithm::SHA512; break;
            case MessageDigestAlgorithmType_MDC2:
                cpp_algorithm = MessageDigestAlgorithm::MDC2; break;
            case MessageDigestAlgorithmType_RIPEMD160:
                cpp_algorithm = MessageDigestAlgorithm::RIPEMD160; break;
            case MessageDigestAlgorithmType_WHIRLPOOL:
                cpp_algorithm = MessageDigestAlgorithm::WHIRLPOOL; break;
            case MessageDigestAlgorithmType_SHA3_256:
                cpp_algorithm = MessageDigestAlgorithm::SHA3_256; break;
            case MessageDigestAlgorithmType_SHA3_384:
                cpp_algorithm = MessageDigestAlgorithm::SHA3_384; break;
            case MessageDigestAlgorithmType_SHA3_512:
                cpp_algorithm = MessageDigestAlgorithm::SHA3_512; break;
            default:
                return Errors::SetLastError(VANILLAPDF_ERROR_PARAMETER_VALUE, "Unknown message digest algorithm");
        }

        key->SignInitialize(cpp_algorithm);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION SigningKey_SignUpdate(
    SigningKeyHandle* handle,
    const BufferHandle* data) {

    ISigningKey* key = reinterpret_cast<ISigningKey*>(handle);
    const Buffer* buffer = reinterpret_cast<const Buffer*>(data);

    RETURN_ERROR_PARAM_VALUE_IF_NULL(key);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(buffer);

    try {
        key->SignUpdate(*buffer);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION SigningKey_SignFinal(
    SigningKeyHandle* handle,
    BufferHandle** result) {

    ISigningKey* key = reinterpret_cast<ISigningKey*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(key);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        auto signature = key->SignFinal();
        auto ptr = signature.AddRefGet();
        *result = reinterpret_cast<BufferHandle*>(ptr);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION SigningKey_SignCleanup(
    SigningKeyHandle* handle) {

    ISigningKey* key = reinterpret_cast<ISigningKey*>(handle);
    RETURN_ERROR_PARAM_VALUE_IF_NULL(key);

    try {
        key->SignCleanup();
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION SigningKey_Release(SigningKeyHandle* handle) {
    return ObjectRelease<ISigningKey, SigningKeyHandle>(handle);
}
