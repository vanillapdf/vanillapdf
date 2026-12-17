#include "tools.h"

// Signs a document with a custom signing key. The library builds the signature objects,
// computes the byte ranges and writes /Contents; the key only signs the data.
//
// A custom key is the route for a key the library cannot load itself: a hardware token,
// an HSM or a signing service. Here the callbacks forward to a PKCS#12 key, so that the
// signature is real and can be checked with other validators.

namespace {

struct SignCustomOptions {
    std::string source_file;
    std::string destination_file;
    std::string key_file;
    std::string key_password;
    std::string license_file;
};

// The key of the application. The buffer returned from token_final belongs to the
// application until the library calls token_cleanup.
struct TokenData {
    SigningKeyHandle* token_key = nullptr;
    BufferHandle* signature = nullptr;
};

error_type CALLING_CONVENTION token_initialize(void* user_data, MessageDigestAlgorithmType algorithm) {
    TokenData* token_data = static_cast<TokenData*>(user_data);
    return SigningKey_SignInitialize(token_data->token_key, algorithm);
}

error_type CALLING_CONVENTION token_update(void* user_data, const BufferHandle* data) {
    TokenData* token_data = static_cast<TokenData*>(user_data);
    return SigningKey_SignUpdate(token_data->token_key, data);
}

error_type CALLING_CONVENTION token_final(void* user_data, BufferHandle** result) {
    TokenData* token_data = static_cast<TokenData*>(user_data);

    error_type final_result = SigningKey_SignFinal(token_data->token_key, &token_data->signature);
    if (final_result != VANILLAPDF_ERROR_SUCCESS) {
        return final_result;
    }

    *result = token_data->signature;
    return VANILLAPDF_ERROR_SUCCESS;
}

error_type CALLING_CONVENTION token_cleanup(void* user_data) {
    TokenData* token_data = static_cast<TokenData*>(user_data);

    if (token_data->signature != nullptr) {
        Buffer_Release(token_data->signature);
        token_data->signature = nullptr;
    }

    return SigningKey_SignCleanup(token_data->token_key);
}

int process_sign_custom(const SignCustomOptions& options) {
    if (!options.license_file.empty()) {
        RETURN_ERROR_IF_NOT_SUCCESS(LicenseInfo_SetLicenseFile(options.license_file.c_str()));
    }

    // The PKCS#12 key stands in for the key of the application
    PKCS12KeyGuard pkcs12_key;
    SigningKeyGuard token_key;
    string_type key_password = options.key_password.empty() ? nullptr : options.key_password.c_str();
    RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_CreateFromFile(options.key_file.c_str(), key_password, pkcs12_key.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(PKCS12Key_ToSigningKey(pkcs12_key, token_key.out()));

    TokenData token_data;
    token_data.token_key = token_key;

    SigningKeyGuard signing_key;
    RETURN_ERROR_IF_NOT_SUCCESS(SigningKey_CreateCustom(&token_initialize, &token_update, &token_final, &token_cleanup, &token_data, signing_key.out()));

    DocumentSignatureSettingsGuard signature_settings;
    RETURN_ERROR_IF_NOT_SUCCESS(DocumentSignatureSettings_Create(signature_settings.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(DocumentSignatureSettings_SetSigningKey(signature_settings, signing_key));
    RETURN_ERROR_IF_NOT_SUCCESS(DocumentSignatureSettings_SetDigest(signature_settings, MessageDigestAlgorithmType_SHA256));

    DocumentGuard source_document;
    FileGuard destination_file;
    RETURN_ERROR_IF_NOT_SUCCESS(File_Create(options.destination_file.c_str(), destination_file.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(Document_Open(options.source_file.c_str(), source_document.out()));
    RETURN_ERROR_IF_NOT_SUCCESS(Document_Sign(source_document, destination_file, signature_settings));

    return VANILLAPDF_TOOLS_ERROR_SUCCESS;
}

} // namespace

void register_sign_custom(CLI::App& app, int& exit_code) {
    auto options = std::make_shared<SignCustomOptions>();
    auto* command = app.add_subcommand("sign_custom", "Sign a PDF document with a custom signing key");

    command->add_option("-s,--source", options->source_file, "Source file")->required();
    command->add_option("-d,--destination", options->destination_file, "Destination (signed) file")->required();
    command->add_option("-k,--key", options->key_file, "PKCS#12 key file, standing in for the key of the application")->required();
    command->add_option("-p,--password", options->key_password, "Password for the key file");
    command->add_option("-l,--license", options->license_file, "License file");

    command->callback([options, &exit_code]() {
        exit_code = process_sign_custom(*options);
    });
}
