#include "precompiled.h"

#include "utils/streams/stream_utils.h"
#include "utils/streams/output_stream.h"
#include "testing/fault_injection.h"

#include "utils/constants.h"

#include <ostream>

namespace vanillapdf {

OutputStream::OutputStream(std::shared_ptr<std::ostream> stream) : m_stream(stream) {
    if (m_stream == nullptr) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not create output stream");
    }

    m_output_lock = std::shared_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());
}

void OutputStream::Write(const Buffer& data) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    m_stream->write(data.data(), data.size());
}

void OutputStream::Write(const Buffer& data, types::stream_size size) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    m_stream->write(data.data(), size);
}

void OutputStream::Write(std::string_view data) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << data;
}

void OutputStream::Write(char value) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << value;
}

void OutputStream::Write(unsigned char value) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << value;
}

void OutputStream::Write(WhiteSpace value) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << static_cast<char>(value);
}

void OutputStream::Write(Delimiter value) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << static_cast<char>(value);
}

void OutputStream::Write(int32_t value) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << value;
}

void OutputStream::Write(uint32_t value) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << value;
}

void OutputStream::Write(int64_t value) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << value;
}

void OutputStream::Write(uint64_t value) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    *m_stream << value;
}

void OutputStream::Flush(void) {
    VANILLAPDF_FAULT_POINT(StreamWrite);

    m_stream->flush();
}

types::stream_size OutputStream::GetOutputPosition(void) {
    return m_stream->tellp();
}

void OutputStream::SetOutputPosition(types::stream_size pos) {
    VANILLAPDF_FAULT_POINT(StreamSeek);

    m_stream->seekp(pos);
}

void OutputStream::SetOutputPosition(types::stream_size pos, SeekDirection way) {
    VANILLAPDF_FAULT_POINT(StreamSeek);

    m_stream->seekp(pos, StreamUtils::ConvertFromSeekDirection(way));
}

void OutputStream::ExclusiveOutputLock() {
    m_output_lock->lock();
}

void OutputStream::ExclusiveOutputUnlock() {
    m_output_lock->unlock();
}

} // vanillapdf
