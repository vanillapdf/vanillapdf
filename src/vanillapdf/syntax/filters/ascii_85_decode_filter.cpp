#include "precompiled.h"
#include "ascii_85_decode_filter.h"
#include "syntax/exceptions/syntax_exceptions.h"
#include "utils/character.h"
#include "utils/math_utils.h"

namespace vanillapdf {
namespace syntax {

// Big endian value of the group, a final partial group is padded with zero bytes
static uint32_t ReadGroupValue(std::string_view group) {
    uint32_t value = 0;
    for (std::string_view::size_type i = 0; i < 4; ++i) {
        value <<= 8;

        if (i < group.size()) {
            auto byte_converted = static_cast<unsigned char>(group[i]);
            value |= byte_converted;
        }
    }

    return value;
}

// Value of a group of five base 85 digits starting with the most significant one
static uint32_t ReadDigitsValue(std::string_view digits) {
    uint64_t value = 0;
    for (std::string_view::size_type i = 0; i < digits.size(); ++i) {
        value = value * 85 + (digits[i] - '!');
    }

    // Five digits can express values up to 85^5 - 1, which does not fit into four bytes
    if (value > std::numeric_limits<uint32_t>::max()) {
        LOG_ERROR_AND_THROW(ParseException, "ASCII85 group value {} exceeds four bytes", value);
    }

    return static_cast<uint32_t>(value);
}

// Writes the most significant bytes of the value in big endian order
static void WriteGroupBytes(uint32_t value, Buffer::size_type byte_count, BufferPtr result) {
    for (Buffer::size_type i = 0; i < byte_count; ++i) {
        auto shift = 24 - (i * 8);
        auto byte_value = static_cast<unsigned char>((value >> shift) & 0xFF);
        result->push_back(static_cast<char>(byte_value));
    }
}

BufferPtr ASCII85DecodeFilter::Encode(IInputStreamPtr src, types::stream_size length, DictionaryObjectPtr parameters /* = DictionaryObjectPtr() */, AttributeListPtr /* = AttributeListPtr() */) const {
    auto data = src->Read(length);

    auto data_size = ValueConvertUtils::SafeConvert<types::stream_size>(data->size());
    if (data_size != length) {
        LOG_ERROR_AND_THROW(ParseException, "Unexpected end of file inside stream: read {} of {} bytes", data_size, length);
    }

    // Every group of four bytes becomes at most five characters,
    // followed by the two character end of data marker
    auto data_size_rounded = SafeAddition<Buffer::size_type>(data->size(), 3);
    auto group_count = data_size_rounded / 4;
    auto encoded_size = SafeMultiply<Buffer::size_type, Buffer::size_type>(group_count, 5);
    auto encoded_size_total = SafeAddition<Buffer::size_type>(encoded_size, 2);

    BufferPtr result;
    result->reserve(encoded_size_total);

    auto data_view = data->ToStringView();
    for (Buffer::size_type offset = 0; offset < data->size(); offset += 4) {
        auto group = data_view.substr(offset, 4);
        auto value = ReadGroupValue(group);

        // A complete group of four zero bytes is abbreviated to a single 'z'
        if (value == 0 && group.size() == 4) {
            result->push_back('z');
            continue;
        }

        // Base 85 digits starting with the most significant one
        char digits[5] = { 0 };
        for (int i = 4; i >= 0; --i) {
            digits[i] = static_cast<char>((value % 85) + '!');
            value /= 85;
        }

        // A final partial group of n bytes is written as its first n + 1 digits
        for (Buffer::size_type i = 0; i <= group.size(); ++i) {
            result->push_back(digits[i]);
        }
    }

    result->push_back('~');
    result->push_back('>');
    return result;
}

BufferPtr ASCII85DecodeFilter::Decode(IInputStreamPtr src, types::stream_size length, DictionaryObjectPtr parameters /* = DictionaryObjectPtr() */, AttributeListPtr /* = AttributeListPtr() */) const {
    BufferPtr result;

    Buffer::size_type digit_count = 0;
    char digits[5] = { 0 };

    // Iterate over all elements
    for (decltype(length) i = 0; i < length; ++i) {
        auto meta = src->Get();

        if (meta == std::char_traits<char>::eof()) {
            LOG_ERROR_AND_THROW(ParseException, "Unexpected end of file inside stream");
        }

        auto ch = ValueConvertUtils::SafeConvert<unsigned char>(meta);

        // End of sequence
        if (ch == '~' && src->Peek() == '>') {
            break;
        }

        // Silently ignore white space
        if (IsWhiteSpace(ch)) {
            continue;
        }

        // Special case 'z' char is 4 zero bytes
        if (ch == 'z' && digit_count == 0) {
            result->push_back(0);
            result->push_back(0);
            result->push_back(0);
            result->push_back(0);
            continue;
        }

        // Character outside of base 85 range
        if (ch < '!' || ch > 'u') {
            LOG_ERROR_AND_THROW(ParseException, "Illegal character in ascii 85 filter: {}", ch);
        }

        digits[digit_count] = static_cast<char>(ch);
        digit_count += 1;

        // Group complete
        if (digit_count == 5) {
            std::string_view digits_view(digits, 5);
            auto value = ReadDigitsValue(digits_view);
            WriteGroupBytes(value, 4, result);
            digit_count = 0;
        }
    }

    // A single digit cannot carry even one byte
    if (digit_count == 1) {
        LOG_ERROR_AND_THROW(ParseException, "A final partial group contains only one character");
    }

    // A final partial group of n digits is padded with 'u' and decodes to n - 1 bytes
    if (digit_count > 1) {
        for (auto i = digit_count; i < 5; ++i) {
            digits[i] = 'u';
        }

        std::string_view digits_view(digits, 5);
        auto value = ReadDigitsValue(digits_view);
        WriteGroupBytes(value, digit_count - 1, result);
    }

    return result;
}

BufferPtr ASCII85DecodeFilter::Encode(BufferPtr src, DictionaryObjectPtr parameters, AttributeListPtr object_attributes /* = AttributeListPtr() */) const {
    auto stream = src->ToInputStream();
    return Encode(stream, src->size(), parameters, object_attributes);
}

BufferPtr ASCII85DecodeFilter::Decode(BufferPtr src, DictionaryObjectPtr parameters, AttributeListPtr object_attributes /* = AttributeListPtr() */) const {
    auto stream = src->ToInputStream();
    return Decode(stream, src->size(), parameters, object_attributes);
}

} // syntax
} // vanillapdf
