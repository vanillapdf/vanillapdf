#ifndef _CONVERSION_UTILS_H
#define _CONVERSION_UTILS_H

#include "utils/exceptions.h"

#include <cmath>
#include <limits>
#include <type_traits>

namespace vanillapdf {

class ValueConvertUtils {
public:
    template <typename RangeType, typename ValueType>
    static bool IsInRange(ValueType value) {
        return Specializator<RangeType, ValueType>::IsInRange(value);
    }

    template <typename RangeType, typename SourceType>
    static RangeType SafeConvert(SourceType value) {
        if (!IsInRange<RangeType, SourceType>(value)) {
            throw ConversionExceptionFactory<RangeType>::Construct(value);
        }

        auto converted_value = static_cast<RangeType>(value);

        // Floating point to integer conversion has to be exact:
        // a fractional part is lost in the conversion and the value does not survive the round trip
        if constexpr (std::is_floating_point<SourceType>::value && std::is_integral<RangeType>::value) {
            if (static_cast<SourceType>(converted_value) != value) {
                throw ConversionExceptionFactory<RangeType>::Construct(value);
            }
        }

        return converted_value;
    }

private:
    template <
        typename RangeType,
        typename ValueType,

        // This is to enable specialization for the same singedness
        bool = (std::is_signed<ValueType>::value ^ std::is_signed<RangeType>::value),

        // I had to divide logic for different singedness furthermore, because
        // while the compiler sees a body where I do compare signed and unsigned
        // even when the logic does not allow control flow to execute the comparison,
        // the compiler warning was issued
        bool = (std::is_signed<ValueType>::value),

        // Floating point to integer has its own range check
        bool = (std::is_floating_point<ValueType>::value && std::is_integral<RangeType>::value)
    >
        class Specializator {
        public:
            static bool IsInRange(ValueType value) {

                // TODO I believe this code should be optimized away
                // in cases when it is evaluated to false at compile time.
                // Not quite sure how to verify this hypothesis.
                // It could be otherwise rewritten as another ugly template parameter.
                if (std::is_same<RangeType, ValueType>::value) {
                    return true;
                }

                return (value >= std::numeric_limits<RangeType>::lowest()) &&
                    (value <= std::numeric_limits<RangeType>::max());
            }
    };

    template <
        typename RangeType,
        typename ValueType
    >
        class Specializator<RangeType, ValueType, true, true, false> {
        public:
            static_assert(std::is_signed<ValueType>::value, "Value type shall be signed");

        public:
            static bool IsInRange(ValueType value) {
                if (value < 0) {
                    return false;
                }

                using unsigned_value_type = typename std::make_unsigned<ValueType>::type;
                unsigned_value_type unsigned_value = static_cast<unsigned_value_type>(value);
                return Specializator<RangeType, unsigned_value_type>::IsInRange(unsigned_value);
            }
    };

    template <
        typename RangeType,
        typename ValueType
    >
        class Specializator<RangeType, ValueType, true, false, false> {
        public:
            static_assert(std::is_signed<RangeType>::value, "Range type shall be signed");

        public:
            static bool IsInRange(ValueType value) {
                using unsigned_range_type = typename std::make_unsigned<RangeType>::type;
                RangeType range_max = std::numeric_limits<RangeType>::max();

                // This operation shall be safe
                // Converting maximum signed value shall be in range of unsigned type of the same size
                unsigned_range_type unsigned_range_max = static_cast<unsigned_range_type>(range_max);
                return unsigned_range_max > value;
            }
    };

    template <
        typename RangeType,
        typename ValueType,
        bool SignednessDiffers,
        bool IsSigned
    >
        class Specializator<RangeType, ValueType, SignednessDiffers, IsSigned, true> {
        public:
            static bool IsInRange(ValueType value) {

                // Integer range is [-2^digits, 2^digits - 1] for signed and [0, 2^digits - 1] for unsigned types.
                // Powers of two are exact in a floating point type, so the lowest value converts exactly.
                RangeType range_lowest = std::numeric_limits<RangeType>::lowest();
                ValueType lower_bound = static_cast<ValueType>(range_lowest);

                // The maximum 2^digits - 1 is not exact, for 64-bit types it rounds up to 2^digits.
                // Use 2^digits as an exclusive upper bound instead, ldexp(1, n) computes 2^n.
                int range_digits = std::numeric_limits<RangeType>::digits;
                ValueType upper_bound_exclusive = std::ldexp(ValueType(1), range_digits);

                // NaN fails both comparisons
                return (value >= lower_bound) && (value < upper_bound_exclusive);
            }
    };
};

template <typename BaseT>
class ConvertUtils {
public:
    template <typename T>
    static T ConvertTo(BaseT obj) {
        return Specializator<T>::ConvertTo(obj);
    }

    template <typename T>
    static bool IsType(BaseT obj) {
        return Specializator<T>::IsType(obj);
    }

private:
    template <typename T>
    class Specializator {
    public:
        static T ConvertTo(BaseT obj) {
            auto ptr = obj.get();
            auto converted = dynamic_cast<typename T::deferred_ptr_type *>(ptr);
            if (nullptr == converted) {
                throw ConversionExceptionFactory<T>::Construct(obj);
            }

            return T(converted);
        }

        static bool IsType(BaseT obj) {
            auto ptr = obj.get();
            auto converted = dynamic_cast<typename T::deferred_ptr_type *>(ptr);
            return (nullptr != converted);
        }
    };
};

} // vanillapdf

#endif /* _CONVERSION_UTILS_H */
