#include "fuzzer.h"
#include "handle_guard.h"
#include "encryption_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

// Tries the input as the password of one document per revision of the standard security handler.
// This is the path of a user who types a password to open a document.
//
// File_SetEncryptionPassword takes a C string, so the password ends at the first null byte of the input.

using FileGuard = HandleGuard<FileHandle, File_Release>;

static std::vector<FileGuard> CreateEncryptedFiles() {
    std::vector<FileGuard> result;

    for (size_t i = 0; i < ENCRYPTION_CONFIGURATION_COUNT; ++i) {
        HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
        FileGuard file;

        // The documents are created once, from fixed passwords. A failure here is a setup error, not a finding.
        if (!CreateEncryptedDocument(ENCRYPTION_CONFIGURATIONS[i], "owner", "user", stream)) {
            std::abort();
        }

        if (File_OpenStream(stream, "fuzz_password_open.pdf", file.out()) != VANILLAPDF_ERROR_SUCCESS) {
            std::abort();
        }

        if (File_Initialize(file) != VANILLAPDF_ERROR_SUCCESS) {
            std::abort();
        }

        result.push_back(std::move(file));
    }

    return result;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static bool initialized = (fuzzer_init(), true);
    (void)initialized;

    static std::vector<FileGuard> encrypted_files = CreateEncryptedFiles();

    std::string password(reinterpret_cast<const char*>(data), size);

    // A wrong password does not change the state of the file, so the files are reused for every input
    for (auto& encrypted_file : encrypted_files) {
        File_SetEncryptionPassword(encrypted_file, password.c_str());
    }

    return 0;
}
