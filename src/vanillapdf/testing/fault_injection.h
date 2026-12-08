#ifndef _FAULT_INJECTION_H
#define _FAULT_INJECTION_H

// TESTING ONLY. The fault points are compiled into the library only in builds
// configured with VANILLAPDF_ENABLE_FAULT_INJECTION, which define
// VANILLAPDF_HAVE_FAULT_INJECTION. In every other build VANILLAPDF_FAULT_POINT
// expands to nothing and FaultInjection does not exist.

#if defined(VANILLAPDF_HAVE_FAULT_INJECTION)

#include <cstdint>

namespace vanillapdf {

/**
 * @brief The places in the library where a fault can be injected.
 */
enum class FaultPoint {
    Undefined = 0,

    // IUnknown::operator new, every reference counted object
    Allocation,

    // InputStream and MemoryBufferInputStream: Read, Readline, Get, Peek, Ignore
    StreamRead,

    // OutputStream and MemoryBufferOutputStream: Write, Flush
    StreamWrite,

    // SetInputPosition and SetOutputPosition of the same streams
    StreamSeek,

    Count
};

/**
 * @brief TESTING ONLY: injects failures and delays into the library.
 *
 * Every point counts its hits. A hit can then:
 *   - fail at exactly the n-th hit (SetFailHit), which is deterministic and
 *     lets a test fail every hit of an operation in turn
 *   - fail or be delayed with a given probability (SetProbabilities), drawn from
 *     a seeded generator, so that a failure can be reproduced from the seed
 *
 * A failure throws the exception that the real fault would: std::bad_alloc
 * for an allocation, IOErrorException for a stream operation.
 *
 * The configuration is global for the process. Configure the points before
 * the operation under test starts, not while other threads hit them: each
 * setter updates the state of a point in several steps, which a concurrent
 * hit can observe half done.
 */
class FaultInjection {
public:

    /**
     * @brief Count a hit of the point, and fail or delay it as configured.
     */
    static void Hit(FaultPoint point);

    /**
     * @brief Fail the hit-th hit of the point from now on.
     *
     * Restarts the hit counter of the point. Value 0 turns off only this
     * exact hit failure, the probabilities of SetProbabilities stay active.
     * Reset disarms the point completely.
     */
    static void SetFailHit(FaultPoint point, uint64_t hit);

    /**
     * @brief Fail or delay each hit of the point with the given probabilities.
     */
    static void SetProbabilities(FaultPoint point, double fail_probability, double delay_probability, uint32_t delay_microseconds);

    /**
     * @brief Restart the generator of SetProbabilities from the seed.
     */
    static void SetSeed(uint64_t seed) noexcept;

    static uint64_t GetHitCount(FaultPoint point);
    static uint64_t GetFailureCount(FaultPoint point);

    /**
     * @brief Disarm every point and clear its counters.
     */
    static void Reset(void) noexcept;
};

} // vanillapdf

#define VANILLAPDF_FAULT_POINT(point) ::vanillapdf::FaultInjection::Hit(::vanillapdf::FaultPoint::point)

#else

#define VANILLAPDF_FAULT_POINT(point) ((void) 0)

#endif /* VANILLAPDF_HAVE_FAULT_INJECTION */

#endif /* _FAULT_INJECTION_H */
