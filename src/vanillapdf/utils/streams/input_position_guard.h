#ifndef _INPUT_POSITION_GUARD_H
#define _INPUT_POSITION_GUARD_H

#include "utils/streams/input_stream_interface.h"

namespace vanillapdf {

// Remembers the position of an input stream, and moves the stream back to it.
//
// Some functions read data at a different position, and must leave the stream
// at its original position, because they can run inside another parse operation
// on the same thread. The outer parser continues from the restored position.
//
// The restore is a seek, and a seek can fail:
//   Success path -> the caller calls Restore(), and a failed seek throws to the caller
//   Error path   -> the destructor restores the position, and a failed seek is only logged,
//                   so that the original exception continues and the process does not terminate
//
// Declare the guard after the guard that releases the input stream lock.
// The position is then restored first, and the lock is released also when the restore fails.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/723
class InputPositionGuard {
public:
    explicit InputPositionGuard(IInputStreamPtr input);

    InputPositionGuard(const InputPositionGuard& other) = delete;
    InputPositionGuard& operator=(const InputPositionGuard& other) = delete;

    // Moves the stream back to the remembered position. Throws when the seek fails.
    void Restore();

    // Moves the stream back to the remembered position, unless Restore() was already called.
    // A failed seek is logged and not thrown.
    ~InputPositionGuard();

private:
    IInputStreamPtr m_input;
    types::stream_size m_position = 0;
    bool m_restored = false;
};

} // vanillapdf

#endif /* _INPUT_POSITION_GUARD_H */
