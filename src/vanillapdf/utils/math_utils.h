#ifndef _MATH_UTILS_H
#define _MATH_UTILS_H

#include "utils/conversion_utils.h"

#include <limits>
#include <stdexcept>
#include <type_traits>

#include <fmt/core.h>

namespace vanillapdf {

template <typename Result, typename ValueFirst, typename ValueSecond = ValueFirst>
Result SafeAddition(ValueFirst number, ValueSecond addend) {

    // Both operands have to be representable in the result type,
    // a value that does not fit throws ConversionException
    auto number_converted = ValueConvertUtils::SafeConvert<Result>(number);
    auto addend_converted = ValueConvertUtils::SafeConvert<Result>(addend);

    // The limits are checked before the addition,
    // because a signed overflow is undefined behaviour
    bool is_overflow = (addend_converted > 0) && (number_converted > std::numeric_limits<Result>::max() - addend_converted);

    bool is_underflow = false;
    if constexpr (std::is_signed_v<Result>) {
        is_underflow = (addend_converted < 0) && (number_converted < std::numeric_limits<Result>::lowest() - addend_converted);
    }

    if (is_overflow || is_underflow) {
        throw std::out_of_range(
            fmt::format("Could not compute sum of {} and {}", number, addend));
    }

    return number_converted + addend_converted;
}

// Absolute value in the unsigned type of the same width,
// which can hold the absolute value of the lowest signed value as well
template <typename T>
std::make_unsigned_t<T> AbsoluteValue(T value) {
    using UnsignedType = std::make_unsigned_t<T>;

    if constexpr (std::is_unsigned_v<T>) {
        return value;
    } else {

        // Unsigned negation is well defined, unlike negating the lowest signed value
        auto value_unsigned = static_cast<UnsignedType>(value);
        auto value_negated = static_cast<UnsignedType>(0 - value_unsigned);
        return (value < 0) ? value_negated : value_unsigned;
    }
}

template <typename Result, typename ValueFirst, typename ValueSecond = ValueFirst>
Result SafeMultiply(ValueFirst number, ValueSecond multiplier) {

    // Both operands have to be representable in the result type,
    // a value that does not fit throws ConversionException
    auto number_converted = ValueConvertUtils::SafeConvert<Result>(number);
    auto multiplier_converted = ValueConvertUtils::SafeConvert<Result>(multiplier);

    if (number_converted == 0 || multiplier_converted == 0) {
        return 0;
    }

    // The limits are checked before the multiplication,
    // because a signed overflow is undefined behaviour.
    // The absolute values are compared in the unsigned type of the same width.
    auto number_absolute = AbsoluteValue(number_converted);
    auto multiplier_absolute = AbsoluteValue(multiplier_converted);

    // A negative product can reach one further than a positive one,
    // the absolute value of the lowest signed value is the maximum plus one.
    // Both operands are non-zero here, so not positive means negative.
    using UnsignedType = std::make_unsigned_t<Result>;
    auto limit = static_cast<UnsignedType>(std::numeric_limits<Result>::max());

    bool is_negative_product = (number_converted > 0) != (multiplier_converted > 0);
    if (is_negative_product) {
        limit += 1;
    }

    if (number_absolute > limit / multiplier_absolute) {
        throw std::out_of_range(
            fmt::format("Could not multiply {} by {}. The operation would overflow", number, multiplier));
    }

    return number_converted * multiplier_converted;
}

template <
    typename T,
    typename = typename std::enable_if<std::is_integral<T>::value>::type
>
inline auto MostSignificantBit(T value) -> decltype(sizeof(T)) {

    decltype(MostSignificantBit(value)) result = 0;
    while (value > 0) {
        value = (value >> 1);
        result++;
    }

    return result;
}

} // vanillapdf

#endif /* _MATH_UTILS_H */
