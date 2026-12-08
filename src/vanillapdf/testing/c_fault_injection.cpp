#include "precompiled.h"

// TESTING ONLY, compiled only in builds with VANILLAPDF_ENABLE_FAULT_INJECTION.
// The C interface of the fault injection, see
// testing/include/vanillapdf/testing/c_fault_injection.h

#include "testing/fault_injection.h"

#include "vanillapdf/testing/c_fault_injection.h"
#include "implementation/c_helper.h"

using namespace vanillapdf;

static FaultPoint ConvertFaultInjectionPoint(FaultInjectionPointType point) {
    switch (point) {
        case FaultInjectionPoint_Allocation:
            return FaultPoint::Allocation;
        case FaultInjectionPoint_StreamRead:
            return FaultPoint::StreamRead;
        case FaultInjectionPoint_StreamWrite:
            return FaultPoint::StreamWrite;
        case FaultInjectionPoint_StreamSeek:
            return FaultPoint::StreamSeek;
        default:
            LOG_ERROR_AND_THROW(InvalidParameterException, "Unknown fault injection point: {}", static_cast<int>(point));
    }
}

VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_Reset(void) {
    try {
        FaultInjection::Reset();
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_SetFailHit(FaultInjectionPointType point, bigint_type hit) {
    if (hit < 0) {
        return Errors::SetLastError(VANILLAPDF_ERROR_PARAMETER_VALUE, "Fault hit cannot be negative");
    }

    try {
        auto point_converted = ConvertFaultInjectionPoint(point);
        auto hit_converted = ValueConvertUtils::SafeConvert<uint64_t>(hit);
        FaultInjection::SetFailHit(point_converted, hit_converted);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_SetProbabilities(
    FaultInjectionPointType point,
    real_type fail_probability,
    real_type delay_probability,
    integer_type delay_microseconds) {

    if (delay_microseconds < 0) {
        return Errors::SetLastError(VANILLAPDF_ERROR_PARAMETER_VALUE, "Fault delay cannot be negative");
    }

    try {
        auto point_converted = ConvertFaultInjectionPoint(point);
        auto delay_microseconds_converted = ValueConvertUtils::SafeConvert<uint32_t>(delay_microseconds);
        FaultInjection::SetProbabilities(point_converted, fail_probability, delay_probability, delay_microseconds_converted);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_SetSeed(biguint_type seed) {
    try {
        FaultInjection::SetSeed(seed);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_GetHitCount(FaultInjectionPointType point, bigint_type* result) {
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        auto point_converted = ConvertFaultInjectionPoint(point);
        auto hit_count = FaultInjection::GetHitCount(point_converted);
        *result = ValueConvertUtils::SafeConvert<bigint_type>(hit_count);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}

VANILLAPDF_API error_type CALLING_CONVENTION FaultInjection_GetFailureCount(FaultInjectionPointType point, bigint_type* result) {
    RETURN_ERROR_PARAM_VALUE_IF_NULL(result);

    try {
        auto point_converted = ConvertFaultInjectionPoint(point);
        auto failure_count = FaultInjection::GetFailureCount(point_converted);
        *result = ValueConvertUtils::SafeConvert<bigint_type>(failure_count);
        return VANILLAPDF_ERROR_SUCCESS;
    } CATCH_VANILLAPDF_EXCEPTIONS
}
