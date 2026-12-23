#ifndef _STREAM_UTILS_H
#define _STREAM_UTILS_H

#include "utils/streams/seek_direction.h"
#include "utils/streams/input_stream_interface.h"
#include "utils/streams/output_stream_interface.h"
#include "utils/streams/input_output_stream_interface.h"
#include "utils/streams/memory_buffer_input_output_stream.h"

#include <filesystem>
#include <ios>

namespace vanillapdf {

class StreamUtils {
public:
    static IOutputStreamPtr OutputStreamFromFile(const std::string& filename);
    static IInputStreamPtr InputStreamFromFile(const std::string& filename);

    static IInputOutputStreamPtr InputOutputStreamFromFile(const std::string& filename);
    static MemoryBufferInputOutputStreamPtr InputOutputStreamFromMemory();

    static IInputStreamPtr InputStreamFromBuffer(BufferPtr data);
    static BufferPtr InputStreamToBuffer(IInputStreamPtr source);

    static SeekDirection ConvertToSeekDirection(std::ios_base::seekdir value);
    static std::ios_base::seekdir ConvertFromSeekDirection(SeekDirection value);

    static IInputOutputStreamPtr CreateFileStream(const std::string& path, std::ios_base::openmode mode);
    static IInputOutputStreamPtr CreateMemoryBufferStream(const std::string& path, std::ios_base::openmode mode);

    // Converts a UTF-8 path to the path for the file functions of the system.
    // On Windows, the path is converted to UTF-16, and a long path gets the
    // extended-length prefix \\?\.
    //
    // See also: https://github.com/vanillapdf/vanillapdf/issues/798
    static std::filesystem::path GetFileSystemPath(const std::string& path);

private:
    static std::shared_ptr<std::fstream> OpenFileStream(const std::string& path, std::ios_base::openmode mode);
};

} // vanillapdf

#endif /* _STREAM_UTILS_H*/
