#include "precompiled.h"

#include "utils/streams/stream_utils.h"
#include "utils/streams/input_stream.h"
#include "testing/fault_injection.h"

#include "utils/constants.h"

#include <istream>

namespace vanillapdf {

InputStream::InputStream(std::shared_ptr<std::istream> stream) : m_stream(stream) {
    if (m_stream == nullptr) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not create input stream");
    }

    m_input_lock = std::shared_ptr<std::recursive_mutex>(pdf_new std::recursive_mutex());
}

BufferPtr InputStream::Read(types::stream_size len) {
    VANILLAPDF_FAULT_POINT(StreamRead);

    BufferPtr result = make_deferred_container<Buffer>(len);
    m_stream->read(result->data(), len);

    // Check the read data size
    types::stream_size bytes_read = m_stream->gcount();
    assert(bytes_read <= len);

    // Trim the buffer in case there is not enough data
    if (bytes_read < len) {
        auto bytes_read_converted = ValueConvertUtils::SafeConvert<types::size_type>(bytes_read);
        result->resize(bytes_read_converted);
    }

    return result;
}

types::stream_size InputStream::Read(char* result, types::stream_size len) {
    VANILLAPDF_FAULT_POINT(StreamRead);

    m_stream->read(result, len);
    return m_stream->gcount();
}

types::stream_size InputStream::Read(Buffer& result, types::stream_size len) {
    auto length_converted = ValueConvertUtils::SafeConvert<types::size_type>(len);

    assert(result.size() >= length_converted);
    if (result.size() < length_converted) {
        result.resize(length_converted);
    }

    return Read(result.data(), length_converted);
}

types::stream_size InputStream::GetInputPosition() {
    // fail() can be set alongside eof() after get() returns EOF
    assert(!m_stream->fail() || m_stream->eof());

    if (m_stream->eof()) {
        return constant::BAD_OFFSET;
    }

    return m_stream->tellg();
}

void InputStream::SetInputPosition(types::stream_size pos, SeekDirection way) {
    VANILLAPDF_FAULT_POINT(StreamSeek);

    auto initial_offset = GetInputPosition();

    // if badoff is specified, set eof flag
    if (pos == constant::BAD_OFFSET) {
        m_stream->setstate(m_stream->eofbit);
        return;
    }

    // clear eof
    if (m_stream->eof() || m_stream->fail()) {
        m_stream->clear();
    }

    // seek to the actual position
    m_stream->seekg(pos, StreamUtils::ConvertFromSeekDirection(way));

    // clear fail flags in case we accessed EOF
    if (m_stream->fail()) {
        m_stream->clear(m_stream->rdstate() & m_stream->failbit);
    } else {
        auto verify_offset = GetInputPosition();
        if (way == SeekDirection::Beginning) {
            // verify if the position is correct
            assert(pos == verify_offset);
        }

        if (way == SeekDirection::Current) {
            // verify if the position is correct
            assert(initial_offset + pos == verify_offset);
        }

        UNUSED(verify_offset);
        UNUSED(initial_offset);
    }
}

void InputStream::SetInputPosition(types::stream_size pos) {
    SetInputPosition(pos, SeekDirection::Beginning);
}

BufferPtr InputStream::Readline(void) {
    VANILLAPDF_FAULT_POINT(StreamRead);

    BufferPtr result;

    bool stream_failed = m_stream->fail();
    if (stream_failed) {
        LOG_ERROR_AND_THROW(IOErrorException, "Stream is in failed state");
    }

    bool stream_eof = m_stream->eof();
    if (stream_eof) {
        LOG_ERROR_AND_THROW(IOErrorException, "Stream reached eof");
    }

    for (;;) {
        auto new_line = m_stream->get();
        if (new_line == std::char_traits<char>::eof()) {
            break;
        }

        if (new_line == '\r') {
            if (m_stream->peek() == '\n') {
                m_stream->ignore();
            }

            break;
        }

        if (new_line == '\n') {
            break;
        }

        auto converted = ValueConvertUtils::SafeConvert<unsigned char>(new_line);
        result->push_back(converted);
    }

    return result;
}

void InputStream::ExclusiveInputLock() {
    m_input_lock->lock();
}

void InputStream::ExclusiveInputUnlock() {
    m_input_lock->unlock();
}

bool InputStream::Eof(void) const {
    // fail() can be set alongside eof() after get() returns EOF
    assert(!m_stream->fail() || m_stream->eof());
    return m_stream->eof();
}

bool InputStream::Ignore(void) {
    VANILLAPDF_FAULT_POINT(StreamRead);

    assert(!m_stream->eof());
    m_stream->ignore();
    assert(!m_stream->fail());
    return m_stream->operator bool();
}

int InputStream::Get(void) {
    VANILLAPDF_FAULT_POINT(StreamRead);

    int result = m_stream->get();
    assert(result != std::char_traits<char>::eof() || m_stream->eof());
    return result;
}

int InputStream::Peek(void) {
    VANILLAPDF_FAULT_POINT(StreamRead);

    int result = m_stream->peek();
    assert(result != std::char_traits<char>::eof() || m_stream->eof());
    return result;
}

bool InputStream::IsFail(void) const {
    return m_stream->fail();
}

InputStream::operator bool(void) const {
    // fail() can be set alongside eof() after get() returns EOF
    assert(!m_stream->fail() || m_stream->eof());
    return m_stream->operator bool();
}

} // vanillapdf
