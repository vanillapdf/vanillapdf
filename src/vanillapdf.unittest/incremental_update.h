#ifndef _VANILLAPDF_UNITTEST_INCREMENTAL_UPDATE_H
#define _VANILLAPDF_UNITTEST_INCREMENTAL_UPDATE_H

#include "unittest.h"
#include "handle_guard.h"

#include "vanillapdf/c_vanillapdf_api.h"

#include <string>

// Helpers for the tests that compare an incremental update with the bytes it extends
namespace incremental_update {

// The whole stream. The signer moves the output position back to write the
// signature, so the output position is not the size of the stream.
inline std::string ReadWholeStream(InputOutputStreamHandle* stream) {
    EXPECT_EQ(InputOutputStream_SetInputPosition(stream, 0), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputStreamHandle, InputStream_Release> input_stream;
    HandleGuard<BufferHandle, Buffer_Release> stream_buffer;
    EXPECT_EQ(InputOutputStream_ToInputStream(stream, input_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(InputStream_ToBuffer(input_stream, stream_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    size_type size = 0;
    EXPECT_EQ(Buffer_GetData(stream_buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    std::string result(data, size);

    EXPECT_EQ(InputOutputStream_SetInputPosition(stream, 0), VANILLAPDF_ERROR_SUCCESS);
    return result;
}

// The number of indirect objects in the bytes. It counts the keyword "obj"
// after a space, so the bytes must not hold the text in a string or a stream,
// and the objects must not be inside an object stream.
inline size_t CountObjects(const std::string& bytes) {
    size_t object_count = 0;
    for (auto position = bytes.find(" obj"); std::string::npos != position; position = bytes.find(" obj", position + 1)) {
        object_count += 1;
    }

    return object_count;
}

} // namespace incremental_update

#endif /* _VANILLAPDF_UNITTEST_INCREMENTAL_UPDATE_H */
