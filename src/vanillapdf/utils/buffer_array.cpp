#include "precompiled.h"

#include "utils/buffer_array.h"

namespace vanillapdf {

void BufferArray::Append(BufferPtr value) {
    m_data.push_back(value);
}

void BufferArray::Insert(BufferPtr value, size_type at) {

    // Inserting at the size appends the value
    if (m_data.size() < at) {
        LOG_ERROR_AND_THROW(OutOfRangeException, "Index {} is outside of the buffer array of size {}", at, m_data.size());
    }

    m_data.insert(m_data.begin() + at, value);
}

const BufferPtr& BufferArray::At(size_type at) const {
    if (m_data.size() <= at) {
        LOG_ERROR_AND_THROW(OutOfRangeException, "Index {} is outside of the buffer array of size {}", at, m_data.size());
    }

    return m_data[at];
}

BufferPtr& BufferArray::At(size_type at) {
    if (m_data.size() <= at) {
        LOG_ERROR_AND_THROW(OutOfRangeException, "Index {} is outside of the buffer array of size {}", at, m_data.size());
    }

    return m_data[at];
}

bool BufferArray::Remove(size_type at) {

    // An iterator past the end must not be created, so the index is checked first
    if (m_data.size() <= at) {
        return false;
    }

    m_data.erase(m_data.begin() + at);
    return true;
}

} // vanillapdf
