#include "fuzzer.h"
#include "handle_guard.h"
#include "encryption_fuzzer.h"

#include <fuzzer/FuzzedDataProvider.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

// Encrypts a document with passwords from the input, saves it, opens the saved document
// and checks that both passwords open it. This is the path of a user who protects a document.
//
// FuzzedDataProvider takes the revision of the standard security handler from the end of the input.
// The owner password and then the user password come from the front.

static bool ContainsNullByte(const std::string& value) {
    return (value.find('\0') != std::string::npos);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static bool initialized = (fuzzer_init(), true);
    (void)initialized;

    FuzzedDataProvider provider(data, size);

    auto configuration = provider.PickValueInArray(ENCRYPTION_CONFIGURATIONS);
    auto owner_password = provider.ConsumeRandomLengthString();
    auto user_password = provider.ConsumeRemainingBytesAsString();

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
    if (!CreateEncryptedDocument(configuration, owner_password, user_password, stream)) {
        return 0;
    }

    HandleGuard<FileHandle, File_Release> file;
    if (File_OpenStream(stream, "fuzz_password_roundtrip.pdf", file.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    if (File_Initialize(file) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    error_type owner_result = File_SetEncryptionPassword(file, owner_password.c_str());
    error_type user_result = File_SetEncryptionPassword(file, user_password.c_str());

    // File_SetEncryptionPassword takes a C string, so it cannot pass a password with a null byte.
    // Only a password without a null byte is required to open the document again.
    if (!ContainsNullByte(owner_password) && owner_result != VANILLAPDF_ERROR_SUCCESS) {
        std::abort();
    }

    if (!ContainsNullByte(user_password) && user_result != VANILLAPDF_ERROR_SUCCESS) {
        std::abort();
    }

    return 0;
}
