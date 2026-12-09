#ifndef _VANILLAPDF_FUZZER_ENCRYPTION_H
#define _VANILLAPDF_FUZZER_ENCRYPTION_H

#include "vanillapdf/c_vanillapdf_api.h"
#include "handle_guard.h"

#include <cstddef>
#include <string>

/**
 * Encryption algorithm and key length of one revision of the standard security handler.
 */
struct EncryptionConfiguration {
    EncryptionConfiguration(EncryptionAlgorithmType algorithm, integer_type key_length)
        : algorithm(algorithm), key_length(key_length) {
    }

    EncryptionAlgorithmType algorithm;
    integer_type key_length;
};

/**
 * Every revision of the standard security handler that the library writes:
 * revision 2 (RC4 40-bit), revision 3 (RC4 128-bit), revision 4 (AES 128-bit) and revision 6 (AES 256-bit).
 */
static const EncryptionConfiguration ENCRYPTION_CONFIGURATIONS[] = {
    EncryptionConfiguration(EncryptionAlgorithmType_RC4, 40),
    EncryptionConfiguration(EncryptionAlgorithmType_RC4, 128),
    EncryptionConfiguration(EncryptionAlgorithmType_AES, 128),
    EncryptionConfiguration(EncryptionAlgorithmType_AES, 256),
};

static const size_t ENCRYPTION_CONFIGURATION_COUNT = sizeof(ENCRYPTION_CONFIGURATIONS) / sizeof(ENCRYPTION_CONFIGURATIONS[0]);

/**
 * Creates an empty document, encrypts it with the passwords and saves it into a new memory stream.
 * The passwords are byte strings and can contain null bytes.
 * Returns false when any step fails.
 */
inline bool CreateEncryptedDocument(
    const EncryptionConfiguration& configuration,
    const std::string& owner_password,
    const std::string& user_password,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& result) {

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
    HandleGuard<BufferHandle, Buffer_Release> owner_password_buffer;
    HandleGuard<BufferHandle, Buffer_Release> user_password_buffer;
    HandleGuard<FileHandle, File_Release> destination_file;

    if (InputOutputStream_CreateFromMemory(source_stream.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (File_CreateStream(source_stream, "fuzz_source.pdf", source_file.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (Document_CreateFile(source_file, source_document.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (DocumentEncryptionSettings_Create(encryption_settings.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (DocumentEncryptionSettings_SetAlgorithm(encryption_settings, configuration.algorithm) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (DocumentEncryptionSettings_SetKeyLength(encryption_settings, configuration.key_length) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    auto owner_password_length = static_cast<size_type>(owner_password.size());
    if (Buffer_CreateFromData(owner_password.data(), owner_password_length, owner_password_buffer.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    auto user_password_length = static_cast<size_type>(user_password.size());
    if (Buffer_CreateFromData(user_password.data(), user_password_length, user_password_buffer.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, owner_password_buffer) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (DocumentEncryptionSettings_SetUserPassword(encryption_settings, user_password_buffer) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (Document_AddEncryption(source_document, encryption_settings) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (InputOutputStream_CreateFromMemory(result.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    if (File_CreateStream(result, "fuzz_encrypted.pdf", destination_file.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return false;
    }

    return (Document_SaveFile(source_document, destination_file) == VANILLAPDF_ERROR_SUCCESS);
}

#endif /* _VANILLAPDF_FUZZER_ENCRYPTION_H */
