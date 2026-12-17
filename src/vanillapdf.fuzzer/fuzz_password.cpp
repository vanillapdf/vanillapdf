#include "fuzzer.h"
#include "handle_guard.h"
#include "encryption_fuzzer.h"

#include <fuzzer/FuzzedDataProvider.h>

#include <cstddef>
#include <cstdint>
#include <string>

// Encrypts a document with two passwords from the input, saves it and opens the saved document
// with a third password from the input. The target looks for memory errors only:
// it does not check whether the password opens the document.
//
// FuzzedDataProvider takes the revision of the standard security handler from the end of the input.
// The passwords come from the front, in this order: the owner and the user password that encrypt
// the document, then the password that opens it.

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static bool initialized = (fuzzer_init(), true);
    (void)initialized;

    FuzzedDataProvider provider(data, size);

    auto configuration = provider.PickValueInArray(ENCRYPTION_CONFIGURATIONS);
    std::string owner_password = provider.ConsumeRandomLengthString();
    std::string user_password = provider.ConsumeRandomLengthString();
    std::string open_password = provider.ConsumeRemainingBytesAsString();

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
    if (!CreateEncryptedDocument(configuration, owner_password, user_password, stream)) {
        return 0;
    }

    HandleGuard<FileHandle, File_Release> file;
    if (File_OpenStream(stream, "fuzz_password.pdf", file.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    if (File_Initialize(file) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    // File_SetEncryptionPassword takes a C string, so the password ends at its first null byte
    File_SetEncryptionPassword(file, open_password.c_str());

    return 0;
}
