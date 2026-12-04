#include "precompiled.h"

#include "utils/character.h"

#include "syntax/filters/ascii_hex_decode_filter.h"
#include "syntax/exceptions/syntax_exceptions.h"

#include "utils/math_utils.h"
#include "utils/misc_utils.h"

#include <fmt/ranges.h>

namespace vanillapdf {
namespace syntax {

// The decoder accepts only hexadecimal digits into the pair, so the conversion cannot fail
static char HexPairToByte(std::string_view hex_pair) {
    assert(hex_pair.size() == 2);
    auto value = MiscUtils::FromChars<unsigned char>(hex_pair, 16);
    return static_cast<char>(value);
}

BufferPtr ASCIIHexDecodeFilter::Encode(IInputStreamPtr src, types::stream_size length, DictionaryObjectPtr parameters/* = DictionaryObjectPtr() */, AttributeListPtr object_attributes /* = AttributeListPtr() */) const {
    auto data = src->Read(length);

    auto data_size = ValueConvertUtils::SafeConvert<types::stream_size>(data->size());
    if (data_size != length) {
        LOG_ERROR_AND_THROW(ParseException, "Unexpected end of file inside stream: read {} of {} bytes", data_size, length);
    }

    // Two hexadecimal digits for every byte and the end of data marker
    auto encoded_size = SafeMultiply<Buffer::size_type, Buffer::size_type>(data->size(), 2);
    auto encoded_size_total = SafeAddition<Buffer::size_type>(encoded_size, 1);

    BufferPtr result;
    result->reserve(encoded_size_total);

    fmt::format_to(std::back_inserter(*result), "{:02X}>", fmt::join(*data, ""));
    return result;
}

BufferPtr ASCIIHexDecodeFilter::Decode(IInputStreamPtr src, types::stream_size length, DictionaryObjectPtr parameters/* = DictionaryObjectPtr() */, AttributeListPtr object_attributes /* = AttributeListPtr() */) const {
    BufferPtr result;

    std::string hex_pair;
    for (decltype(length) i = 0; i < length; ++i) {
        auto meta = src->Get();
        if (meta == std::char_traits<char>::eof()) {
            LOG_ERROR_AND_THROW(ParseException, "Unexpected end of file inside stream");
        }

        auto ch = ValueConvertUtils::SafeConvert<unsigned char>(meta);

        // End of data marker
        if (ch == '>') {
            break;
        }

        // skip whitespaces without any errors
        if (IsWhiteSpace(ch)) {
            continue;
        }

        // Character outside of the hexadecimal digits
        if (!IsHexadecimalDigit(ch)) {
            LOG_ERROR_AND_THROW(ParseException, "Illegal character in ASCIIHex filter: {}", ch);
        }

        hex_pair.push_back(ch);
        if (hex_pair.size() == 2) {
            // Compute value
            auto converted = HexPairToByte(hex_pair);

            // insert into result
            result->push_back(converted);

            // clear
            hex_pair.clear();
        }
    }

    if (!hex_pair.empty()) {
        // An odd final digit shall be treated
        // as if it is followed by the digit zero
        hex_pair.push_back('0');

        // Compute value
        auto converted = HexPairToByte(hex_pair);

        // insert into result
        result->push_back(converted);
    }

    return result;
}

BufferPtr ASCIIHexDecodeFilter::Encode(BufferPtr src, DictionaryObjectPtr parameters, AttributeListPtr object_attributes /* = AttributeListPtr() */) const {
    auto stream = src->ToInputStream();
    return Encode(stream, src->size(), parameters, object_attributes);
}

BufferPtr ASCIIHexDecodeFilter::Decode(BufferPtr src, DictionaryObjectPtr parameters, AttributeListPtr object_attributes /* = AttributeListPtr() */) const {
    auto stream = src->ToInputStream();
    return Decode(stream, src->size(), parameters, object_attributes);
}

} // syntax
} // vanillapdf
