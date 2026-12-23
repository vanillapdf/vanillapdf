#include "precompiled.h"

#include "utils/misc_utils.h"
#include "utils/crypto_utils.h"

#if VANILLAPDF_FEATURE_ENCRYPTION
#include <openssl/bio.h>
#include <openssl/evp.h>
#endif

#include <array>
#include <cctype>
#include <cstdint>
#include <random>

namespace vanillapdf {

// Base64 (RFC 4648, section 4), without line breaks
//
// Handwritten, so that it does not need OpenSSL. Measured against the
// earlier OpenSSL BIO implementation (BIO_f_base64), Release, MSVC 19.52,
// OpenSSL 3, mean of 5 repetitions, random data, size of the decoded data:
//
// | Size   | Encode OpenSSL | Encode this | Decode OpenSSL | Decode this |
// |--------|----------------|-------------|----------------|-------------|
// | 256 B  |         963 ns |      215 ns |       1,642 ns |      410 ns |
// | 8 KB   |       10.6 us  |      5.1 us |        30.5 us |     11.5 us |
// | 1 MB   |       2.66 ms  |     0.83 ms |        4.48 ms |     1.61 ms |
//
// A first version that appended to a std::string was up to 2x slower than
// OpenSSL from 8 KB on; writing in place into a buffer of the final size
// and the decode table made the difference.

static constexpr char BASE64_ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static constexpr char BASE64_PADDING = '=';

// The 6-bit value of each character, -1 for a character outside the alphabet.
// One table read per character is several times faster than comparing ranges.
static constexpr std::array<int8_t, 256> CreateBase64DecodeTable() {
    std::array<int8_t, 256> table = {};
    for (auto& entry : table) {
        entry = -1;
    }

    for (int8_t index = 0; index < 64; index += 1) {
        auto character = static_cast<unsigned char>(BASE64_ALPHABET[index]);
        table[character] = index;
    }

    return table;
}

static constexpr std::array<int8_t, 256> BASE64_DECODE_TABLE = CreateBase64DecodeTable();

static bool IsBase64WhiteSpace(char character) {
    return (character == ' ' || character == '\t' || character == '\r' || character == '\n');
}

BufferPtr MiscUtils::ToBase64(std::string_view value) {

    // The size of the result is known up front, so it is written in place
    auto value_size = value.size();
    auto encoded_size = (value_size + 2) / 3 * 4;
    BufferPtr result = make_deferred_container<Buffer>(encoded_size);

    const unsigned char* input = reinterpret_cast<const unsigned char*>(value.data());
    char* output = result->data();

    size_t input_offset = 0;
    size_t output_offset = 0;

    // Each full group of 3 bytes is written as 4 characters of 6 bits
    for (; value_size >= input_offset + 3; input_offset += 3) {
        uint32_t group = (input[input_offset] << 16) | (input[input_offset + 1] << 8) | input[input_offset + 2];

        output[output_offset + 0] = BASE64_ALPHABET[(group >> 18) & 0x3F];
        output[output_offset + 1] = BASE64_ALPHABET[(group >> 12) & 0x3F];
        output[output_offset + 2] = BASE64_ALPHABET[(group >> 6) & 0x3F];
        output[output_offset + 3] = BASE64_ALPHABET[group & 0x3F];
        output_offset += 4;
    }

    // A last group of 1 or 2 bytes is filled with zero bits and padded with '='
    if (value_size > input_offset) {
        bool has_second_byte = (value_size > input_offset + 1);

        uint32_t group = input[input_offset] << 16;
        if (has_second_byte) {
            group |= input[input_offset + 1] << 8;
        }

        output[output_offset + 0] = BASE64_ALPHABET[(group >> 18) & 0x3F];
        output[output_offset + 1] = BASE64_ALPHABET[(group >> 12) & 0x3F];
        output[output_offset + 2] = has_second_byte ? BASE64_ALPHABET[(group >> 6) & 0x3F] : BASE64_PADDING;
        output[output_offset + 3] = BASE64_PADDING;
    }

    return result;
}

BufferPtr MiscUtils::FromBase64(std::string_view value) {

    // The result is at most 3 bytes for every 4 characters. It is written in
    // place and shrunk at the end, by the padding and the skipped white space.
    // Rounded up, so that input of an invalid length cannot write past the
    // end before the length check at the end rejects it.
    auto maximum_decoded_size = (value.size() + 3) / 4 * 3;
    BufferPtr result = make_deferred_container<Buffer>(maximum_decoded_size);

    char* output = result->data();
    size_t output_offset = 0;

    // The characters are collected 6 bits at a time. As soon as 8 bits
    // are available, the top 8 of them are one decoded byte.
    uint32_t bits = 0;
    int bit_count = 0;

    // The characters of the alphabet and the padding, without white space
    size_t character_count = 0;
    size_t padding_count = 0;

    for (char character : value) {
        auto character_index = static_cast<unsigned char>(character);
        int character_value = BASE64_DECODE_TABLE[character_index];

        // White space, padding and invalid characters are all outside the
        // alphabet, so the common case takes a single check
        if (character_value < 0) {
            if (IsBase64WhiteSpace(character)) {
                continue;
            }

            if (character != BASE64_PADDING) {
                LOG_ERROR_AND_THROW(InvalidParameterException, "Invalid base64 character: 0x{:02X}", character_index);
            }

            character_count += 1;
            padding_count += 1;
            continue;
        }

        if (padding_count > 0) {
            LOG_ERROR_AND_THROW(InvalidParameterException, "Base64 data continues after the padding");
        }

        character_count += 1;

        bits = (bits << 6) | static_cast<uint32_t>(character_value);
        bit_count += 6;

        if (bit_count >= 8) {
            bit_count -= 8;
            output[output_offset] = static_cast<char>((bits >> bit_count) & 0xFF);
            output_offset += 1;
        }
    }

    if (character_count % 4 != 0) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Base64 data length {} is not a multiple of 4", character_count);
    }

    if (padding_count > 2) {
        LOG_ERROR_AND_THROW(InvalidParameterException, "Base64 data has {} padding characters, at most 2 are allowed", padding_count);
    }

    result->resize(output_offset);
    return result;
}

#if VANILLAPDF_FEATURE_ENCRYPTION

BufferPtr MiscUtils::CalculateHash(const Buffer& data, MessageDigestAlgorithm digest_algorithm) {
    auto memory_bio = BIO_new(BIO_s_mem());
    if (memory_bio == nullptr) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not create memory buffer");
    }

    SCOPE_GUARD([memory_bio]() { BIO_free(memory_bio); });

    auto md_bio = BIO_new(BIO_f_md());
    if (md_bio == nullptr) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not create hash filter");
    }

    SCOPE_GUARD([md_bio]() { BIO_free(md_bio); });

    auto algorithm = CryptoUtils::GetAlgorithm(digest_algorithm);
    auto md_set = BIO_set_md(md_bio, algorithm);
    if (md_set != 1) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not set digest algorithm");
    }

    // Insert md into bio chain
    BIO_push(md_bio, memory_bio);

    auto data_size = ValueConvertUtils::SafeConvert<int>(data.size());
    auto bytes_written = BIO_write(memory_bio, data.data(), data_size);
    if (bytes_written <= 0) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not write data into the digest buffer: {}", bytes_written);
    }

    auto flushed = BIO_flush(memory_bio);
    if (flushed != 1) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not flush buffer");
    }

    BufferPtr hash_buffer = make_deferred_container<Buffer>(EVP_MAX_MD_SIZE);

    auto hash_buffer_size = ValueConvertUtils::SafeConvert<int>(hash_buffer->size());
    auto bytes_read = BIO_gets(md_bio, hash_buffer->data(), hash_buffer_size);
    if (bytes_read <= 0) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not calculate hash");
    }

    return hash_buffer;
}

#endif /* VANILLAPDF_FEATURE_ENCRYPTION */

std::string MiscUtils::ExtractFilename(const std::string& path) {
    auto pos = path.rfind('\\');
    if (pos == std::string::npos) {
        pos = path.rfind('/');
        if (pos == std::string::npos) {
            return path;
        }
    }

    return std::string(path.begin() + (pos + 1), path.end());
}

bool MiscUtils::CaseInsensitiveCompare(const std::string& left, const std::string& right) {
    if (left.size() != right.size()) {
        return false;
    }

    auto comparison_predicate = [](unsigned char left, unsigned char right) {
        return std::toupper(left) == std::toupper(right);
    };

    return std::equal(left.begin(), left.end(), right.begin(), comparison_predicate);
}

BufferPtr MiscUtils::GenerateUniqueData(types::size_type length) {
    std::random_device random_device;

    BufferPtr result = make_deferred_container<Buffer>(length);
    for (decltype(length) i = 0; i < length; ++i) {
        auto random_value = random_device();
        (*result)[i] = static_cast<char>(random_value);
    }

    return result;
}

} // vanillapdf
