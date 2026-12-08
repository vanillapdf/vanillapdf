#include "precompiled.h"

#include "utils/streams/input_position_guard.h"

namespace vanillapdf {

InputPositionGuard::InputPositionGuard(IInputStreamPtr input) : m_input(input) {
    m_position = m_input->GetInputPosition();
}

void InputPositionGuard::Restore() {

    // When the seek throws, the position stays not restored,
    // and the destructor tries the seek once more while the exception unwinds.
    m_input->SetInputPosition(m_position);
    m_restored = true;
}

InputPositionGuard::~InputPositionGuard() {
    if (m_restored) {
        return;
    }

    // A destructor cannot throw. The function already leaves with another error,
    // which is more important than the failed restore.
    try {
        m_input->SetInputPosition(m_position);
    }
    catch (std::exception& ex) {
        spdlog::error("Could not restore the input stream position {}: {}", m_position, ex.what());
    }
    catch (...) {
        spdlog::error("Could not restore the input stream position {}", m_position);
    }
}

} // vanillapdf
