#include "fuzzer.h"
#include "handle_guard.h"

#include <cstddef>
#include <cstdint>

// Decodes arbitrary text as base64. Looks for crashes and out of bounds
// writes on malformed input; rejecting the input is the expected result.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static bool initialized = (fuzzer_init(), true);
    (void)initialized;

    HandleGuard<BufferHandle, Buffer_Release> input;
    if (Buffer_CreateFromData(reinterpret_cast<const char*>(data),
                              static_cast<size_type>(size),
                              input.out()) != VANILLAPDF_ERROR_SUCCESS) {
        return 0;
    }

    HandleGuard<BufferHandle, Buffer_Release> output;
    Buffer_FromBase64(input, output.out());

    return 0;
}
