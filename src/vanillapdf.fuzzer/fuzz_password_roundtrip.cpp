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

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static bool initialized = (fuzzer_init(), true);
    (void)initialized;

    FuzzedDataProvider provider(data, size);

    auto configuration = provider.PickValueInArray(ENCRYPTION_CONFIGURATIONS);
    std::string owner_password_data = provider.ConsumeRandomLengthString();
    std::string user_password_data = provider.ConsumeRemainingBytesAsString();

    // File_SetEncryptionPassword takes a C string, which ends at the first null byte.
    // Cut both passwords there, so that the document is encrypted with the same bytes that open it.
    std::string owner_password = owner_password_data.c_str();
    std::string user_password = user_password_data.c_str();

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

    // Each password has to open the document again
    if (File_SetEncryptionPassword(file, owner_password.c_str()) != VANILLAPDF_ERROR_SUCCESS) {
        std::abort();
    }

    if (File_SetEncryptionPassword(file, user_password.c_str()) != VANILLAPDF_ERROR_SUCCESS) {
        std::abort();
    }

    return 0;
}
