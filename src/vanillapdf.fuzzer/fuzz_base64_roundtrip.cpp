#include "fuzzer.h"
#include "handle_guard.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

// Encodes arbitrary data as base64 and decodes it again. Unlike the
// base64_decode target, which only looks for crashes on malformed input,
// this one aborts whenever the round trip fails or does not reproduce the
// original data, so it also finds encoder and decoder logic errors.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static bool initialized = (fuzzer_init(), true);
    (void)initialized;

    HandleGuard<BufferHandle, Buffer_Release> input;
    if (Buffer_CreateFromData(reinterpret_cast<const char*>(data),
                              static_cast<size_type>(size),
                              input.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    // Any data can be encoded, so a failure here is a bug
    HandleGuard<BufferHandle, Buffer_Release> encoded;
    if (Buffer_ToBase64(input, encoded.out()) != VANILLAPDF_ERROR_SUCCESS) {
        abort();
    }

    // The output is 4 characters for every started group of 3 bytes
    string_type encoded_data = nullptr;
    size_type encoded_size = 0;
    if (Buffer_GetData(encoded, &encoded_data, &encoded_size) != VANILLAPDF_ERROR_SUCCESS) {
        abort();
    }

    if (encoded_size != (size + 2) / 3 * 4) {
        abort();
    }

    // The encoder output is always valid, so a failure here is a bug
    HandleGuard<BufferHandle, Buffer_Release> decoded;
    if (Buffer_FromBase64(encoded, decoded.out()) != VANILLAPDF_ERROR_SUCCESS) {
        abort();
    }

    string_type decoded_data = nullptr;
    size_type decoded_size = 0;
    if (Buffer_GetData(decoded, &decoded_data, &decoded_size) != VANILLAPDF_ERROR_SUCCESS) {
        abort();
    }

    if (decoded_size != size) {
        abort();
    }

    if (size > 0 && std::memcmp(decoded_data, data, size) != 0) {
        abort();
    }

    return 0;
}
