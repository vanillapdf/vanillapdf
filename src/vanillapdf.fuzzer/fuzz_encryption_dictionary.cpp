#include "fuzzer.h"
#include "handle_guard.h"

#include <fuzzer/FuzzedDataProvider.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

// Opens encrypted documents whose encryption dictionary holds values from the input, and tries a password
// from the input. The target looks for memory errors in the password validation, when the validation data
// in the encryption dictionary is garbage.
//
// The templates in the templates folder are documents that Vanilla.PDF encrypted with the owner password
// "owner" and the user password "user", one per revision of the standard security handler.
// Their encryption dictionary is written in the trailer, and each of its values is a placeholder
// "{original value}". Nothing after the trailer is addressed by an offset, so a value of any length
// keeps the file structure valid. See templates/README.md.
//
// FuzzedDataProvider takes the template and, for each placeholder, whether to replace it, from the end
// of the input. A placeholder that is not replaced gets its original value. A replacement comes
// from the front of the input, and the rest of the input is the password.

#ifndef VANILLAPDF_FUZZER_TEMPLATE_DIRECTORY
#error "VANILLAPDF_FUZZER_TEMPLATE_DIRECTORY has to point to the folder with the templates"
#endif

static const char* const TEMPLATE_NAMES[] = {
    "rc4_40.pdf",
    "rc4_128.pdf",
    "aes_128.pdf",
    "aes_256.pdf",
};

// Placeholders are only in the trailer: the body before it contains encrypted binary data
static const char TRAILER_KEYWORD[] = "\ntrailer";

static const char PLACEHOLDER_START = '{';
static const char PLACEHOLDER_END = '}';

static std::string ReadTemplate(const std::string& name) {
    std::string path = std::string(VANILLAPDF_FUZZER_TEMPLATE_DIRECTORY) + "/" + name;

    // The templates are part of the source tree. A missing or unreadable one is a setup error, not a finding.
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        std::abort();
    }

    std::streamsize size = input.tellg();
    input.seekg(0);

    std::string result(static_cast<size_t>(size), '\0');
    if (!input.read(&result[0], size)) {
        std::abort();
    }

    if (result.rfind(TRAILER_KEYWORD) == std::string::npos) {
        std::abort();
    }

    return result;
}

static std::map<std::string, std::string> ReadTemplates() {
    std::map<std::string, std::string> result;

    for (auto template_name : TEMPLATE_NAMES) {
        result[template_name] = ReadTemplate(template_name);
    }

    return result;
}

// Replaces each placeholder in the trailer with its original value or with a value from the input.
// The search continues after the inserted value, so a value from the input that contains
// the placeholder characters is never taken for a placeholder.
static std::string FillPlaceholders(const std::string& document_template, FuzzedDataProvider& provider) {
    std::string result = document_template;
    size_t position = result.rfind(TRAILER_KEYWORD);

    for (;;) {
        size_t placeholder_start = result.find(PLACEHOLDER_START, position);
        if (placeholder_start == std::string::npos) {
            break;
        }

        size_t placeholder_end = result.find(PLACEHOLDER_END, placeholder_start);
        if (placeholder_end == std::string::npos) {
            std::abort();
        }

        size_t placeholder_length = placeholder_end - placeholder_start + 1;

        // An exhausted input keeps the original values
        std::string value;
        if (provider.ConsumeBool()) {
            value = provider.ConsumeRandomLengthString();
        } else {
            value = result.substr(placeholder_start + 1, placeholder_length - 2);
        }

        result.replace(placeholder_start, placeholder_length, value);
        position = placeholder_start + value.size();
    }

    return result;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static bool initialized = (fuzzer_init(), true);
    (void)initialized;

    static const std::map<std::string, std::string> templates = ReadTemplates();

    FuzzedDataProvider provider(data, size);

    const char* template_name = provider.PickValueInArray(TEMPLATE_NAMES);
    const std::string& document_template = templates.at(template_name);

    std::string document = FillPlaceholders(document_template, provider);
    std::string password = provider.ConsumeRemainingBytesAsString();

    auto document_size = static_cast<size_type>(document.size());

    HandleGuard<BufferHandle, Buffer_Release> buffer;
    if (Buffer_CreateFromData(document.data(), document_size, buffer.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
    if (InputOutputStream_CreateFromMemory(stream.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    if (InputOutputStream_WriteBuffer(stream, buffer) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    if (InputOutputStream_SetInputPosition(stream, 0) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    HandleGuard<FileHandle, File_Release> file;
    if (File_OpenStream(stream, "fuzz_encryption_dictionary.pdf", file.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    if (File_Initialize(file) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    // File_SetEncryptionPassword takes a C string, so the password ends at its first null byte
    File_SetEncryptionPassword(file, password.c_str());

    return 0;
}
