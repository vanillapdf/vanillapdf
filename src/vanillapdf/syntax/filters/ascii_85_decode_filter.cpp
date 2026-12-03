#include "precompiled.h"
#include "ascii_85_decode_filter.h"
#include "syntax/exceptions/syntax_exceptions.h"
#include "utils/character.h"
#include "utils/math_utils.h"

namespace vanillapdf {
namespace syntax {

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

    for (Buffer::size_type offset = 0; offset < data->size(); offset += 4) {
        auto remaining_length = data->size() - offset;
        auto group_length = std::min<Buffer::size_type>(remaining_length, 4);

        // Big endian value of the group, a final partial group is padded with zero bytes
        uint32_t value = 0;
        for (Buffer::size_type i = 0; i < 4; ++i) {
            value <<= 8;

            if (i < group_length) {
                auto byte_converted = static_cast<unsigned char>((*data)[offset + i]);
                value |= byte_converted;
            }
        }

        // A complete group of four zero bytes is abbreviated to a single 'z'
        if (value == 0 && group_length == 4) {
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
        for (Buffer::size_type i = 0; i <= group_length; ++i) {
            result->push_back(digits[i]);
        }
    }

    result->push_back('~');
    result->push_back('>');
    return result;
}

BufferPtr ASCII85DecodeFilter::Decode(IInputStreamPtr src, types::stream_size length, DictionaryObjectPtr parameters /* = DictionaryObjectPtr() */, AttributeListPtr /* = AttributeListPtr() */) const {
    BufferPtr result;

    int current = 0;
    char sequence[5] = { 0 };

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
        if (ch == 'z' && current == 0) {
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

        // Insert to our sequence
        sequence[current] = ch - '!';

        // Sequence complete
        if (current == 4) {
            int value = 0;
            for (int j = 0; j < 5; ++j)
                value = value * 85 + sequence[j];

            // Insert to result buffer
            result->push_back(value >> 24 & 0xFF);
            result->push_back(value >> 16 & 0xFF);
            result->push_back(value >> 8 & 0xFF);
            result->push_back(value & 0xFF);
        }

        // Increment internal counter
        current = (current + 1) % 5;
    }

    assert(current > 1 && "A final partial group contains only one character");
    if (current == 1) {
        spdlog::error("A final partial group contains only one character");
    } else if (current == 2) {
        int value = sequence[0] * 85 * 85 * 85 * 85 + sequence[1] * 85 * 85 * 85 + 85 * 85 * 85 + 85 * 85 + 85;
        result->push_back(value >> 24 & 0xFF);
    } else if (current == 3) {
        int value = sequence[0] * 85 * 85 * 85 * 85 + sequence[1] * 85 * 85 * 85 + sequence[2] * 85 * 85 + 85 * 85 + 85;
        result->push_back(value >> 24 & 0xFF);
        result->push_back(value >> 16 & 0xFF);
    } else if (current == 4) {
        int value = sequence[0] * 85 * 85 * 85 * 85 + sequence[1] * 85 * 85 * 85 + sequence[2] * 85 * 85 + sequence[3] * 85 + 85;
        result->push_back(value >> 24 & 0xFF);
        result->push_back(value >> 16 & 0xFF);
        result->push_back(value >> 8 & 0xFF);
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
