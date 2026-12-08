#include "precompiled.h"

#include "testing/fault_injection.h"

// TESTING ONLY, compiled only in builds with VANILLAPDF_ENABLE_FAULT_INJECTION
#if !defined(VANILLAPDF_HAVE_FAULT_INJECTION)
    #error "fault_injection.cpp requires a build with VANILLAPDF_ENABLE_FAULT_INJECTION"
#endif /* VANILLAPDF_HAVE_FAULT_INJECTION */

#include <array>
#include <atomic>
#include <chrono>
#include <new>
#include <thread>

namespace vanillapdf {

namespace {

// A probability is compared against the upper 32 bits of a random number,
// so 1.0 is 2^32 and does not fit into 32 bits
const double PROBABILITY_SCALE = 4294967296.0;

// splitmix64, the sequence advances by the golden ratio
const uint64_t RANDOM_INCREMENT = 0x9E3779B97F4A7C15ULL;
const uint64_t RANDOM_MULTIPLIER_FIRST = 0xBF58476D1CE4E5B9ULL;
const uint64_t RANDOM_MULTIPLIER_SECOND = 0x94D049BB133111EBULL;

class FaultPointState {
public:
    std::atomic<uint64_t> hit_count = 0;
    std::atomic<uint64_t> failure_count = 0;

    // The hit to fail, 0 when disarmed
    std::atomic<uint64_t> fail_hit = 0;

    // Probabilities scaled by PROBABILITY_SCALE, 0 when disarmed
    std::atomic<uint64_t> fail_threshold = 0;
    std::atomic<uint64_t> delay_threshold = 0;
    std::atomic<uint32_t> delay_microseconds = 0;

    void Reset() noexcept {
        hit_count = 0;
        failure_count = 0;
        fail_hit = 0;
        fail_threshold = 0;
        delay_threshold = 0;
        delay_microseconds = 0;
    }
};

const size_t POINT_COUNT = static_cast<size_t>(FaultPoint::Count);

std::array<FaultPointState, POINT_COUNT> s_points;
std::atomic<uint64_t> s_random_state = 0;

FaultPointState& GetState(FaultPoint point) {
    auto index = static_cast<size_t>(point);
    if (point == FaultPoint::Undefined || index >= POINT_COUNT) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Unknown fault point: {}", index);
    }

    return s_points[index];
}

const char* GetPointName(FaultPoint point) noexcept {
    switch (point) {
        case FaultPoint::Allocation:
            return "Allocation";
        case FaultPoint::StreamRead:
            return "StreamRead";
        case FaultPoint::StreamWrite:
            return "StreamWrite";
        case FaultPoint::StreamSeek:
            return "StreamSeek";
        default:
            return "Undefined";
    }
}

// The upper 32 bits of the next number of the shared sequence. Each hit takes
// the next number, so a single threaded run is reproducible from the seed
uint64_t NextRandom() noexcept {
    uint64_t value = s_random_state.fetch_add(RANDOM_INCREMENT) + RANDOM_INCREMENT;
    value = (value ^ (value >> 30)) * RANDOM_MULTIPLIER_FIRST;
    value = (value ^ (value >> 27)) * RANDOM_MULTIPLIER_SECOND;
    value = value ^ (value >> 31);
    return value >> 32;
}

uint64_t ConvertProbability(double probability) {
    if (!(probability >= 0.0 && probability <= 1.0)) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Fault probability is outside of <0, 1>: {}", probability);
    }

    return static_cast<uint64_t>(probability * PROBABILITY_SCALE);
}

[[noreturn]] void ThrowFault(FaultPoint point, uint64_t hit) {
    auto point_name = GetPointName(point);

    if (point == FaultPoint::Allocation) {
        spdlog::warn("Injected fault at {} hit {}", point_name, hit);
        throw std::bad_alloc();
    }

    LOG_ERROR_AND_THROW(IOErrorException, "Injected fault at {} hit {}", point_name, hit);
}

} // namespace

void FaultInjection::Hit(FaultPoint point) {
    auto& state = GetState(point);
    auto hit = ++state.hit_count;

    auto fail_hit = state.fail_hit.load();
    auto fail_threshold = state.fail_threshold.load();
    auto delay_threshold = state.delay_threshold.load();

    bool fail = (fail_hit != 0 && hit == fail_hit);
    if (!fail && fail_threshold != 0) {
        fail = (NextRandom() < fail_threshold);
    }

    if (fail) {
        state.failure_count += 1;
        ThrowFault(point, hit);
    }

    if (delay_threshold != 0 && NextRandom() < delay_threshold) {
        auto delay_microseconds = state.delay_microseconds.load();
        std::this_thread::sleep_for(std::chrono::microseconds(delay_microseconds));
    }
}

void FaultInjection::SetFailHit(FaultPoint point, uint64_t hit) {
    auto& state = GetState(point);
    state.hit_count = 0;
    state.fail_hit = hit;
}

void FaultInjection::SetProbabilities(FaultPoint point, double fail_probability, double delay_probability, uint32_t delay_microseconds) {
    auto& state = GetState(point);
    auto fail_threshold = ConvertProbability(fail_probability);
    auto delay_threshold = ConvertProbability(delay_probability);

    state.fail_threshold = fail_threshold;
    state.delay_threshold = delay_threshold;
    state.delay_microseconds = delay_microseconds;
}

void FaultInjection::SetSeed(uint64_t seed) noexcept {
    s_random_state = seed;
}

uint64_t FaultInjection::GetHitCount(FaultPoint point) {
    auto& state = GetState(point);
    return state.hit_count.load();
}

uint64_t FaultInjection::GetFailureCount(FaultPoint point) {
    auto& state = GetState(point);
    return state.failure_count.load();
}

void FaultInjection::Reset(void) noexcept {
    for (auto& state : s_points) {
        state.Reset();
    }

    s_random_state = 0;
}

} // vanillapdf
