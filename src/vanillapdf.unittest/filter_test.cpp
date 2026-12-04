#include "unittest.h"
#include "handle_guard.h"

#include <cstring>

namespace filters {

TEST(FlateDecodeFilter, EncodeDecodeCheck) {

    const unsigned char INPUT_DATA[] = {
        0xA8, 0x85, 0x80, 0xBD, 0xCC, 0x45, 0x90, 0xC8, 0x64, 0x22,
        0xA1, 0x5D, 0xCF, 0x66, 0xFD, 0x7B, 0xBE, 0x45, 0xAA, 0x95,
        0x29, 0xCA, 0xF7, 0x8D, 0xC3, 0x3A, 0xC1, 0xC7, 0x84, 0x3A,
        0x87, 0xD9, 0x24, 0xB2, 0xD1, 0x23, 0x85, 0xC3, 0x35, 0x83,
        0xEE, 0xD9, 0xDA, 0xED, 0x34, 0x62, 0xE1, 0x80, 0x3E, 0x38,
        0x52, 0xAE, 0x6F, 0xBC, 0xD3, 0xF5, 0x76, 0x92, 0x13, 0xA1,
        0x77, 0xD8, 0x82, 0x4B, 0xCB, 0x5A, 0x70, 0xD7, 0x41, 0xB7,
        0x56, 0x14, 0xEB, 0x0D, 0x78, 0x72, 0x01, 0x8F, 0x97, 0x77,
        0xDA, 0x17, 0x99, 0x9C, 0xB5, 0x28, 0x25, 0x6E, 0x14, 0xC4,
        0x99, 0xD5, 0xE8, 0x11, 0x5C, 0x1D, 0x22, 0x63, 0x66, 0x65
    };

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> encoded_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<FlateDecodeFilterHandle, FlateDecodeFilter_Release> filter_handle;

    string_type decoded_data = nullptr;
    size_type decoded_data_len = 0;

    ASSERT_EQ(FlateDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter_handle.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(input_data_buffer.get(), nullptr);

    ASSERT_EQ(FlateDecodeFilter_Encode(filter_handle, input_data_buffer, encoded_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(encoded_data_buffer.get(), nullptr);

    ASSERT_EQ(FlateDecodeFilter_Decode(filter_handle, encoded_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_data_buffer.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(decoded_data_buffer, &decoded_data, &decoded_data_len), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_data, nullptr);

    ASSERT_EQ(decoded_data_len, sizeof(INPUT_DATA));
    ASSERT_EQ(std::memcmp(decoded_data, INPUT_DATA, decoded_data_len), 0);
}

TEST(FlateDecodeFilter, InvalidDataDecodeError) {

    const unsigned char INPUT_DATA[] = {
        0xDE, 0xAD, 0xC0, 0xDE
    };

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<FlateDecodeFilterHandle, FlateDecodeFilter_Release> filter_handle;

    ASSERT_EQ(FlateDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter_handle.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(input_data_buffer.get(), nullptr);

    EXPECT_NE(FlateDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded_data_buffer.get(), nullptr);
}

// --- PNG predictor reconstruction regression -----------------------------
//
// Regenerate with scripts/regenerate_filter_test_vectors.py, which pins the
// parameters and prints both array sets below. The underlying tool
// (scripts/png_predictor_vectors.py) certifies every vector against MuPDF
// (PyMuPDF), an independent PDF engine, before emitting it. Each INPUT_* array
// is a zlib-compressed, PNG-filtered image; decoding it with the matching
// DecodeParms must yield the corresponding EXPECTED_RAW.
//
// INPUT_*         : RGB image (Colors=3, BitsPerComponent=8, Columns=4, 3 rows).
//                   Average and Paeth carry the historical reconstruction bug
//                   (byte written to current[i] instead of
//                   current[bytes_per_pixel + i]); None/Sub/Up guard the rest.
// SUBBYTE_INPUT_* : sub-byte pixel depth (Colors=3, BitsPerComponent=4,
//                   Columns=4, 3 rows) where bytes_per_pixel is ceil(12/8)=2 but
//                   the old floor gave 1, silently corrupting the output.
//                   https://github.com/vanillapdf/vanillapdf/issues/443

static const unsigned char INPUT_NONE[] = {
    0x78, 0xDA, 0x01, 0x27, 0x00, 0xD8, 0xFF, 0x00, 0xC5, 0xD7, 0x14, 0x84,
    0xF8, 0xCF, 0x9B, 0xF4, 0xB7, 0x6F, 0x47, 0x90, 0x00, 0x47, 0x30, 0x80,
    0x4B, 0x9E, 0x32, 0x25, 0xA9, 0xF1, 0x33, 0xB5, 0xDE, 0x00, 0xA1, 0x68,
    0xF4, 0xE2, 0x85, 0x1F, 0x07, 0x2F, 0xCC, 0x00, 0xFC, 0xAA, 0x87, 0x1D,
    0x13, 0x4A,
};

static const unsigned char INPUT_SUB[] = {
    0x78, 0xDA, 0x01, 0x27, 0x00, 0xD8, 0xFF, 0x01, 0xC5, 0xD7, 0x14, 0xBF,
    0x21, 0xBB, 0x17, 0xFC, 0xE8, 0xD4, 0x53, 0xD9, 0x01, 0x47, 0x30, 0x80,
    0x04, 0x6E, 0xB2, 0xDA, 0x0B, 0xBF, 0x0E, 0x0C, 0xED, 0x01, 0xA1, 0x68,
    0xF4, 0x41, 0x1D, 0x2B, 0x25, 0xAA, 0xAD, 0xF9, 0xCD, 0xDE, 0x6B, 0x61,
    0x12, 0xB6,
};

static const unsigned char INPUT_UP[] = {
    0x78, 0xDA, 0x01, 0x27, 0x00, 0xD8, 0xFF, 0x02, 0xC5, 0xD7, 0x14, 0x84,
    0xF8, 0xCF, 0x9B, 0xF4, 0xB7, 0x6F, 0x47, 0x90, 0x02, 0x82, 0x59, 0x6C,
    0xC7, 0xA6, 0x63, 0x8A, 0xB5, 0x3A, 0xC4, 0x6E, 0x4E, 0x02, 0x5A, 0x38,
    0x74, 0x97, 0xE7, 0xED, 0xE2, 0x86, 0xDB, 0xCD, 0x47, 0xCC, 0x9B, 0xBE,
    0x15, 0x32,
};

static const unsigned char INPUT_AVERAGE[] = {
    0x78, 0xDA, 0x63, 0x3E, 0x7A, 0x5D, 0x44, 0xA9, 0xF7, 0x68, 0x64, 0x45,
    0x80, 0xD2, 0x59, 0x53, 0xE6, 0xA7, 0x47, 0xCB, 0x9E, 0x71, 0x75, 0x6F,
    0x7A, 0x50, 0xFB, 0xD2, 0x56, 0x8E, 0xB9, 0x2E, 0x60, 0x4B, 0x0E, 0x53,
    0x4F, 0xCB, 0x0C, 0x97, 0xC7, 0x5D, 0x57, 0x01, 0x63, 0x98, 0x12, 0x7F,
};

static const unsigned char INPUT_PAETH[] = {
    0x78, 0xDA, 0x01, 0x27, 0x00, 0xD8, 0xFF, 0x04, 0xC5, 0xD7, 0x14, 0xBF,
    0x21, 0xBB, 0x17, 0xFC, 0xE8, 0xD4, 0x53, 0xD9, 0x04, 0x82, 0x59, 0x6C,
    0x04, 0x6E, 0x63, 0xDA, 0x0B, 0xBF, 0x0E, 0x6E, 0x27, 0x04, 0x5A, 0x38,
    0x74, 0x41, 0xE7, 0x9F, 0x25, 0xAA, 0xDB, 0xF9, 0xCD, 0xDE, 0x68, 0xA8,
    0x12, 0xD1,
};

static const unsigned char EXPECTED_RAW[] = {
    0xC5, 0xD7, 0x14, 0x84, 0xF8, 0xCF, 0x9B, 0xF4, 0xB7, 0x6F, 0x47, 0x90,
    0x47, 0x30, 0x80, 0x4B, 0x9E, 0x32, 0x25, 0xA9, 0xF1, 0x33, 0xB5, 0xDE,
    0xA1, 0x68, 0xF4, 0xE2, 0x85, 0x1F, 0x07, 0x2F, 0xCC, 0x00, 0xFC, 0xAA,
};

static const unsigned char SUBBYTE_INPUT_NONE[] = {
    0x78, 0xDA, 0x63, 0x38, 0x7A, 0x5D, 0xA4, 0xE5, 0xC7, 0x79, 0x86, 0xD9,
    0x5F, 0xB6, 0xE7, 0xBB, 0x4F, 0x60, 0x70, 0x37, 0x68, 0xF0, 0x9E, 0x67,
    0x04, 0x00, 0x72, 0xA5, 0x09, 0x9A,
};

static const unsigned char SUBBYTE_INPUT_SUB[] = {
    0x78, 0xDA, 0x63, 0x3C, 0x7A, 0xDD, 0x7F, 0xED, 0x13, 0x6F, 0xC6, 0xD9,
    0x5F, 0x64, 0xAA, 0x27, 0x28, 0x32, 0xBA, 0x1B, 0x58, 0x4A, 0xCB, 0x3D,
    0x07, 0x00, 0x67, 0xA3, 0x08, 0x72,
};

static const unsigned char SUBBYTE_INPUT_UP[] = {
    0x78, 0xDA, 0x63, 0x3A, 0x7A, 0x5D, 0xA4, 0xE5, 0xC7, 0x79, 0xA6, 0x6B,
    0xB2, 0x8B, 0x5F, 0xFB, 0x1F, 0x64, 0x5A, 0x63, 0x73, 0xF2, 0x4E, 0xF8,
    0x22, 0x00, 0x77, 0x03, 0x0B, 0x19,
};

static const unsigned char SUBBYTE_INPUT_AVERAGE[] = {
    0x78, 0xDA, 0x63, 0x3E, 0x7A, 0x7D, 0x93, 0xE4, 0xBB, 0x5E, 0x66, 0xCB,
    0xCE, 0x84, 0xCD, 0x05, 0x1F, 0x99, 0x7F, 0x6D, 0x63, 0xFC, 0x63, 0x7D,
    0x14, 0x00, 0x72, 0xC0, 0x0A, 0xCF,
};

static const unsigned char SUBBYTE_INPUT_PAETH[] = {
    0x78, 0xDA, 0x63, 0x39, 0x7A, 0xDD, 0x7F, 0xED, 0x13, 0x6F, 0x96, 0x6B,
    0xB2, 0x8B, 0x5F, 0xFB, 0x1F, 0x64, 0x59, 0x63, 0x63, 0x29, 0x1D, 0x7E,
    0x18, 0x00, 0x70, 0xD8, 0x09, 0xBB,
};

static const unsigned char SUBBYTE_EXPECTED_RAW[] = {
    0xC5, 0xD7, 0x14, 0x84, 0xF8, 0xCF, 0x9B, 0xF4, 0xB7, 0x6F, 0x47, 0x90,
    0x47, 0x30, 0x80, 0x4B, 0x9E, 0x32,
};

// --- PNG predictor malformed / edge input (#442) -------------------------
//
// Hand-crafted, NOT from the vector generator (which only emits valid data).
// All three decode with Colors=1, BitsPerComponent=8, Columns=3 (bytes_per_row
// = 3). Reproduce with (zlib is stdlib, no MuPDF needed):
//   zlib.compress(bytes([0x07, 0x10, 0x20, 0x30]), 9)              # unknown filter (0x07 > 4)
//   zlib.compress(b"", 9)                                          # empty predicted stream
//   zlib.compress(bytes([0x00,0x10,0x20,0x30, 0x00,0x40,0x50]), 9) # truncated final scanline
// https://github.com/vanillapdf/vanillapdf/issues/442

static const unsigned char INPUT_UNKNOWN_FILTER[] = {
    0x78, 0xDA, 0x63, 0x17, 0x50, 0x30, 0x00, 0x00, 0x00, 0xC0, 0x00, 0x68,
};

static const unsigned char INPUT_EMPTY_PREDICTED[] = {
    0x78, 0xDA, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01,
};

static const unsigned char INPUT_TRUNCATED_SCANLINE[] = {
    0x78, 0xDA, 0x63, 0x10, 0x50, 0x30, 0x60, 0x70, 0x08, 0x00, 0x00, 0x02,
    0x97, 0x00, 0xF1,
};

static void InsertIntegerEntry(DictionaryObjectHandle* dict, string_type key, bigint_type value) {
    HandleGuard<NameObjectHandle, NameObject_Release> name;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    HandleGuard<ObjectHandle, Object_Release> object;

    ASSERT_EQ(NameObject_CreateFromDecodedString(key, name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(value, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(dict, name, object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

struct PngPredictorCase {
    std::string_view name;
    const unsigned char* input;
    size_type input_len;
    const unsigned char* expected;
    size_type expected_len;
    bigint_type colors;
    bigint_type bits_per_component;
    bigint_type columns;

    // Deduce the array lengths so call sites pass the vectors directly without
    // repeating sizeof for each one.
    template <size_t input_size, size_t expected_size>
    PngPredictorCase(
        std::string_view case_name,
        const unsigned char (&input_bytes)[input_size],
        const unsigned char (&expected_bytes)[expected_size],
        bigint_type color_count, bigint_type bit_depth, bigint_type column_count)
        : name(case_name),
          input(input_bytes), input_len(input_size),
          expected(expected_bytes), expected_len(expected_size),
          colors(color_count), bits_per_component(bit_depth), columns(column_count) {
    }
};

static void DecodePngPredictorAndCompare(const PngPredictorCase& param) {

    HandleGuard<FlateDecodeFilterHandle, FlateDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> params;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(FlateDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(param.input), param.input_len, input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Create(params.out()), VANILLAPDF_ERROR_SUCCESS);

    // DecodeParms for a PNG-predicted (Predictor >= 10) image.
    InsertIntegerEntry(params, "Predictor", 15);
    InsertIntegerEntry(params, "Colors", param.colors);
    InsertIntegerEntry(params, "BitsPerComponent", param.bits_per_component);
    InsertIntegerEntry(params, "Columns", param.columns);

    ASSERT_EQ(FlateDecodeFilter_DecodeParams(filter, input_buffer, params, decoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_buffer.get(), nullptr);

    string_type decoded_data = nullptr;
    size_type decoded_len = 0;
    ASSERT_EQ(Buffer_GetData(decoded_buffer, &decoded_data, &decoded_len), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_data, nullptr);

    ASSERT_EQ(decoded_len, param.expected_len);
    for (size_type i = 0; i < param.expected_len; ++i) {
        EXPECT_EQ(static_cast<unsigned char>(decoded_data[i]), param.expected[i]);
    }
}

class PngPredictorReconstructionTest : public ::testing::TestWithParam<PngPredictorCase> {};

TEST_P(PngPredictorReconstructionTest, ReconstructsExpectedImage) {
    DecodePngPredictorAndCompare(GetParam());
}

INSTANTIATE_TEST_SUITE_P(
    FlateDecodeFilter,
    PngPredictorReconstructionTest,
    ::testing::Values(
        PngPredictorCase{ "None",    INPUT_NONE,    EXPECTED_RAW, 3, 8, 4 },
        PngPredictorCase{ "Sub",     INPUT_SUB,     EXPECTED_RAW, 3, 8, 4 },
        PngPredictorCase{ "Up",      INPUT_UP,      EXPECTED_RAW, 3, 8, 4 },
        PngPredictorCase{ "Average", INPUT_AVERAGE, EXPECTED_RAW, 3, 8, 4 },
        PngPredictorCase{ "Paeth",   INPUT_PAETH,   EXPECTED_RAW, 3, 8, 4 },
        PngPredictorCase{ "SubByte_None",    SUBBYTE_INPUT_NONE,    SUBBYTE_EXPECTED_RAW, 3, 4, 4 },
        PngPredictorCase{ "SubByte_Sub",     SUBBYTE_INPUT_SUB,     SUBBYTE_EXPECTED_RAW, 3, 4, 4 },
        PngPredictorCase{ "SubByte_Up",      SUBBYTE_INPUT_UP,      SUBBYTE_EXPECTED_RAW, 3, 4, 4 },
        PngPredictorCase{ "SubByte_Average", SUBBYTE_INPUT_AVERAGE, SUBBYTE_EXPECTED_RAW, 3, 4, 4 },
        PngPredictorCase{ "SubByte_Paeth",   SUBBYTE_INPUT_PAETH,   SUBBYTE_EXPECTED_RAW, 3, 4, 4 }
    ),
    [](const ::testing::TestParamInfo<PngPredictorCase>& info) {
        return std::string(info.param.name);
    }
);

// PNG predictor malformed / edge input (#442): decode with a fixed geometry
// (Colors=1, BitsPerComponent=8, Columns=3) and return the raw C API result so
// the caller can assert on success/failure.
static error_type DecodePngPredictorRaw(
    const unsigned char* input, size_type input_len, BufferHandle** decoded_out) {

    HandleGuard<FlateDecodeFilterHandle, FlateDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> params;

    EXPECT_EQ(FlateDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(input), input_len, input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(DictionaryObject_Create(params.out()), VANILLAPDF_ERROR_SUCCESS);

    InsertIntegerEntry(params, "Predictor", 15);
    InsertIntegerEntry(params, "Colors", 1);
    InsertIntegerEntry(params, "BitsPerComponent", 8);
    InsertIntegerEntry(params, "Columns", 3);

    return FlateDecodeFilter_DecodeParams(filter, input_buffer, params, decoded_out);
}

TEST(FlateDecodeFilter, RejectsUnknownPngFilterType) {
    HandleGuard<BufferHandle, Buffer_Release> decoded;
    EXPECT_NE(DecodePngPredictorRaw(INPUT_UNKNOWN_FILTER, sizeof(INPUT_UNKNOWN_FILTER), decoded.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded.get(), nullptr);
}

TEST(FlateDecodeFilter, RejectsTruncatedScanline) {
    HandleGuard<BufferHandle, Buffer_Release> decoded;
    EXPECT_NE(DecodePngPredictorRaw(INPUT_TRUNCATED_SCANLINE, sizeof(INPUT_TRUNCATED_SCANLINE), decoded.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded.get(), nullptr);
}

TEST(FlateDecodeFilter, DecodesEmptyPredictedStream) {
    HandleGuard<BufferHandle, Buffer_Release> decoded;
    ASSERT_EQ(DecodePngPredictorRaw(INPUT_EMPTY_PREDICTED, sizeof(INPUT_EMPTY_PREDICTED), decoded.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded.get(), nullptr);

    string_type decoded_data = nullptr;
    size_type decoded_len = 0;
    ASSERT_EQ(Buffer_GetData(decoded, &decoded_data, &decoded_len), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded_len, 0u);
}

// The PNG predictor geometry comes straight out of /DecodeParms, so a
// malformed document can set it to anything. /Columns 0 in particular sized
// both scanline buffers to nothing while leaving a non-zero pixel stride, and
// the PNG filters then indexed an empty vector - an assertion failure in a
// debug build and an access violation in a release one.
struct PngPredictorGeometryCase {
    std::string_view name;
    bigint_type colors;
    bigint_type bits_per_component;
    bigint_type columns;
};

class PngPredictorGeometryTest : public ::testing::TestWithParam<PngPredictorGeometryCase> {};

TEST_P(PngPredictorGeometryTest, RejectsInvalidGeometry) {
    const auto& param = GetParam();

    HandleGuard<FlateDecodeFilterHandle, FlateDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> params;
    HandleGuard<BufferHandle, Buffer_Release> decoded;

    ASSERT_EQ(FlateDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_AVERAGE), sizeof(INPUT_AVERAGE), input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Create(params.out()), VANILLAPDF_ERROR_SUCCESS);

    InsertIntegerEntry(params, "Predictor", 15);
    InsertIntegerEntry(params, "Colors", param.colors);
    InsertIntegerEntry(params, "BitsPerComponent", param.bits_per_component);
    InsertIntegerEntry(params, "Columns", param.columns);

    EXPECT_NE(FlateDecodeFilter_DecodeParams(filter, input_buffer, params, decoded.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded.get(), nullptr);
}

INSTANTIATE_TEST_SUITE_P(
    FlateDecodeFilter,
    PngPredictorGeometryTest,
    ::testing::Values(
        PngPredictorGeometryCase{ "ZeroColumns",           1, 8, 0 },
        PngPredictorGeometryCase{ "NegativeColumns",       1, 8, -1 },
        PngPredictorGeometryCase{ "ZeroColors",            0, 8, 4 },
        PngPredictorGeometryCase{ "NegativeColors",       -1, 8, 4 },
        PngPredictorGeometryCase{ "ZeroBitsPerComponent",  1, 0, 4 },
        PngPredictorGeometryCase{ "OddBitsPerComponent",   1, 3, 4 },
        PngPredictorGeometryCase{ "LargeBitsPerComponent", 1, 32, 4 }
    ),
    [](const ::testing::TestParamInfo<PngPredictorGeometryCase>& info) {
        return std::string(info.param.name);
    }
);

// /Colors and /Columns are each valid on their own, but their product does not
// fit into the 32 bit scanline size. The overflow is reported as out of range,
// not as a general error.
TEST(FlateDecodeFilter, RejectsOverflowingScanlineSize) {
    HandleGuard<FlateDecodeFilterHandle, FlateDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> params;
    HandleGuard<BufferHandle, Buffer_Release> decoded;

    ASSERT_EQ(FlateDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_AVERAGE), sizeof(INPUT_AVERAGE), input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Create(params.out()), VANILLAPDF_ERROR_SUCCESS);

    InsertIntegerEntry(params, "Predictor", 15);
    InsertIntegerEntry(params, "Colors", 65536);
    InsertIntegerEntry(params, "BitsPerComponent", 8);
    InsertIntegerEntry(params, "Columns", 65536);

    EXPECT_EQ(FlateDecodeFilter_DecodeParams(filter, input_buffer, params, decoded.out()), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(decoded.get(), nullptr);
}

TEST(DCTDecodeFilter, Decode) {

    const unsigned char INPUT_DATA[] = {
        0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
        0x00, 0x01, 0x00, 0x00, 0xFF, 0xE2, 0x01, 0xD8, 0x49, 0x43, 0x43, 0x5F, 0x50, 0x52, 0x4F, 0x46,
        0x49, 0x4C, 0x45, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0xC8, 0x00, 0x00, 0x00, 0x00, 0x04, 0x30,
        0x00, 0x00, 0x6D, 0x6E, 0x74, 0x72, 0x52, 0x47, 0x42, 0x20, 0x58, 0x59, 0x5A, 0x20, 0x07, 0xE0,
        0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x61, 0x63, 0x73, 0x70, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xF6, 0xD6, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x00, 0xD3, 0x2D, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x09, 0x64, 0x65, 0x73, 0x63, 0x00, 0x00,
        0x00, 0xF0, 0x00, 0x00, 0x00, 0x24, 0x72, 0x58, 0x59, 0x5A, 0x00, 0x00, 0x01, 0x14, 0x00, 0x00,
        0x00, 0x14, 0x67, 0x58, 0x59, 0x5A, 0x00, 0x00, 0x01, 0x28, 0x00, 0x00, 0x00, 0x14, 0x62, 0x58,
        0x59, 0x5A, 0x00, 0x00, 0x01, 0x3C, 0x00, 0x00, 0x00, 0x14, 0x77, 0x74, 0x70, 0x74, 0x00, 0x00,
        0x01, 0x50, 0x00, 0x00, 0x00, 0x14, 0x72, 0x54, 0x52, 0x43, 0x00, 0x00, 0x01, 0x64, 0x00, 0x00,
        0x00, 0x28, 0x67, 0x54, 0x52, 0x43, 0x00, 0x00, 0x01, 0x64, 0x00, 0x00, 0x00, 0x28, 0x62, 0x54,
        0x52, 0x43, 0x00, 0x00, 0x01, 0x64, 0x00, 0x00, 0x00, 0x28, 0x63, 0x70, 0x72, 0x74, 0x00, 0x00,
        0x01, 0x8C, 0x00, 0x00, 0x00, 0x3C, 0x6D, 0x6C, 0x75, 0x63, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x01, 0x00, 0x00, 0x00, 0x0C, 0x65, 0x6E, 0x55, 0x53, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00,
        0x00, 0x1C, 0x00, 0x73, 0x00, 0x52, 0x00, 0x47, 0x00, 0x42, 0x58, 0x59, 0x5A, 0x20, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x6F, 0xA2, 0x00, 0x00, 0x38, 0xF5, 0x00, 0x00, 0x03, 0x90, 0x58, 0x59,
        0x5A, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x62, 0x99, 0x00, 0x00, 0xB7, 0x85, 0x00, 0x00,
        0x18, 0xDA, 0x58, 0x59, 0x5A, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x24, 0xA0, 0x00, 0x00,
        0x0F, 0x84, 0x00, 0x00, 0xB6, 0xCF, 0x58, 0x59, 0x5A, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xF6, 0xD6, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0xD3, 0x2D, 0x70, 0x61, 0x72, 0x61, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x02, 0x66, 0x66, 0x00, 0x00, 0xF2, 0xA7, 0x00, 0x00,
        0x0D, 0x59, 0x00, 0x00, 0x13, 0xD0, 0x00, 0x00, 0x0A, 0x5B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x6D, 0x6C, 0x75, 0x63, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
        0x00, 0x0C, 0x65, 0x6E, 0x55, 0x53, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x47,
        0x00, 0x6F, 0x00, 0x6F, 0x00, 0x67, 0x00, 0x6C, 0x00, 0x65, 0x00, 0x20, 0x00, 0x49, 0x00, 0x6E,
        0x00, 0x63, 0x00, 0x2E, 0x00, 0x20, 0x00, 0x32, 0x00, 0x30, 0x00, 0x31, 0x00, 0x36, 0xFF, 0xDB,
        0x00, 0x43, 0x00, 0x85, 0x5C, 0x64, 0x75, 0x64, 0x53, 0x85, 0x75, 0x6C, 0x75, 0x96, 0x8E, 0x85,
        0x9E, 0xC8, 0xFF, 0xD9, 0xC8, 0xB7, 0xB7, 0xC8, 0xFF, 0xFF, 0xFF, 0xF2, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xDB, 0x00, 0x43, 0x01, 0x8E, 0x96, 0x96, 0xC8, 0xAF, 0xC8, 0xFF, 0xD9,
        0xD9, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xC0, 0x00, 0x11, 0x08, 0x00, 0x5C, 0x00,
        0x90, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xFF, 0xC4, 0x00, 0x18, 0x00,
        0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x01, 0x02, 0x03, 0x04, 0xFF, 0xC4, 0x00, 0x1D, 0x10, 0x01, 0x01, 0x01, 0x01, 0x00, 0x02,
        0x03, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x11, 0x21, 0x31,
        0x03, 0x12, 0x41, 0x51, 0xFF, 0xC4, 0x00, 0x16, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0xFF, 0xC4, 0x00, 0x17,
        0x11, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x11, 0x01, 0x21, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11,
        0x00, 0x3F, 0x00, 0xF4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xCD, 0xD7, 0x16, 0x79,
        0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x05, 0x67, 0x55, 0x2E, 0x99,
        0xB5, 0x9D, 0xD5, 0xCC, 0x4A, 0xDE, 0x2F, 0xE3, 0x06, 0x6F, 0x94, 0xC6, 0xA3, 0xB0, 0x8A, 0xDB,
        0x00, 0x00, 0x00, 0x00, 0x31, 0x6D, 0x4A, 0x34, 0x76, 0x30, 0x25, 0x58, 0xD7, 0xDA, 0x2F, 0xDA,
        0x39, 0x05, 0x58, 0xEB, 0xD6, 0x77, 0x5C, 0xFB, 0x53, 0xA5, 0x22, 0xDA, 0x8B, 0x22, 0xB2, 0xAC,
        0xF0, 0xE3, 0x47, 0x54, 0x4E, 0xD6, 0xA6, 0xEC, 0x42, 0x94, 0x6E, 0x6E, 0x34, 0xE3, 0x23, 0x52,
        0xD8, 0xB5, 0x23, 0xA8, 0xCE, 0x75, 0xD6, 0x9A, 0x64, 0x45, 0x01, 0x9B, 0x94, 0xB3, 0x8D, 0xA2,
        0x45, 0xAE, 0x75, 0x1A, 0xBE, 0xD9, 0x65, 0x70, 0xE7, 0x6A, 0x59, 0x63, 0xA6, 0x67, 0x27, 0x53,
        0x5E, 0x69, 0x0A, 0xC4, 0xAA, 0x9C, 0x5B, 0x9B, 0x05, 0x04, 0xF2, 0x75, 0x15, 0x49, 0xED, 0x3A,
        0x08, 0xD5, 0x65, 0x66, 0x6D, 0x6F, 0x38, 0xFE, 0xAC, 0x2A, 0x7C, 0x73, 0xF5, 0xD1, 0x15, 0xB6,
        0x00, 0x00, 0x04, 0x06, 0x2F, 0xB2, 0x4E, 0xD3, 0xDD, 0x6E, 0x4E, 0x33, 0x98, 0xA2, 0x5C, 0xB4,
        0x35, 0x11, 0xCE, 0x4F, 0x2D, 0x9C, 0x54, 0xCC, 0x5D, 0x73, 0xDB, 0x16, 0x3A, 0x69, 0x86, 0x75,
        0xAC, 0x6B, 0x19, 0xEC, 0xF2, 0xBB, 0x93, 0x8D, 0x66, 0x72, 0x16, 0x75, 0xA9, 0xC6, 0x6F, 0x53,
        0x3E, 0x9A, 0x49, 0x38, 0xAA, 0x80, 0x00, 0x00, 0x02, 0x5F, 0x4A, 0x03, 0x32, 0x71, 0xA0, 0x00,
        0x00, 0x00, 0x06, 0x74, 0x99, 0xCF, 0xEB, 0x4A, 0x91, 0x68, 0x02, 0xA0, 0x00, 0x00, 0x03, 0xFF,
        0xD9
    };

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<DCTDecodeFilterHandle, DCTDecodeFilter_Release> filter_handle;

    ASSERT_EQ(DCTDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter_handle.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(input_data_buffer.get(), nullptr);

    ASSERT_EQ(DCTDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_data_buffer.get(), nullptr);
}

struct DCTMalformedCase {
    std::string_view name;
    std::vector<uint8_t> data;
};

class DCTDecodeMalformedTest : public ::testing::TestWithParam<DCTMalformedCase> {};

TEST_P(DCTDecodeMalformedTest, RejectsInvalidInput) {
    const auto& param = GetParam();

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<DCTDecodeFilterHandle, DCTDecodeFilter_Release> filter_handle;

    ASSERT_EQ(DCTDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    auto data_ptr = param.data.empty() ? "" : reinterpret_cast<string_type>(param.data.data());
    ASSERT_EQ(Buffer_CreateFromData(data_ptr,
        static_cast<size_type>(param.data.size()), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_NE(DCTDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded_data_buffer.get(), nullptr);
}

INSTANTIATE_TEST_SUITE_P(
    DCTDecodeFilter,
    DCTDecodeMalformedTest,
    ::testing::Values(
        DCTMalformedCase{ "Empty", {} },
        DCTMalformedCase{ "SingleByte", { 0xFF } },
        DCTMalformedCase{ "SOIOnly", { 0xFF, 0xD8 } },
        DCTMalformedCase{ "TruncatedHeader", { 0xFF, 0xD8, 0xFF, 0xE0, 0x00 } },
        DCTMalformedCase{ "NotJPEG", { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07 } },
        DCTMalformedCase{ "OversizedMarkerLength", { 0xFF, 0xD8, 0xFF, 0xDC, 0xDC, 0xDC, 0xDC, 0xDC, 0xDC, 0xDC, 0xDC, 0xDC, 0xDC, 0xD9 } },
        DCTMalformedCase{ "SkipPastBuffer", { 0xFF, 0xD8, 0xFF, 0xFF, 0xDC, 0xFF, 0xD8, 0xFF, 0xC9 } }
    ),
    [](const ::testing::TestParamInfo<DCTMalformedCase>& info) {
        return std::string(info.param.name);
    }
);

// The frame header declares 65497x14552 in three components, asking for 2.66 GiB of
// decoded samples out of 179 bytes of input. The compressed data cannot fill anything
// near that, but libjpeg pads the missing scanlines rather than stopping, so the size
// has to be refused before the buffer is allocated.
TEST(DCTDecodeFilter, RejectsOversizedDimensions) {

    const unsigned char INPUT_DATA[] = {
        0xFF, 0xD8, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xDB, 0x00, 0x43,
        0x01, 0x8E, 0x96, 0x96, 0xCA, 0xAF, 0xC8, 0xD9, 0xD9, 0xFF, 0xFA, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x55, 0x10, 0x50, 0x50, 0x50,
        0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x29, 0x47,
        0x00, 0x6F, 0x00, 0x71, 0x00, 0x67, 0x00, 0x65, 0x00, 0x20, 0x00, 0x49,
        0x00, 0x6E, 0x00, 0x63, 0x00, 0x2E, 0x00, 0x20, 0x00, 0x33, 0x00, 0x00,
        0x30, 0x00, 0x31, 0x00, 0x36, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x85, 0x5C,
        0x64, 0x75, 0x64, 0x53, 0x85, 0x75, 0x6C, 0x75, 0x96, 0x8E, 0x85, 0x9E,
        0xC8, 0xFF, 0xD9, 0xC8, 0xB7, 0xB7, 0xC8, 0xFF, 0xFF, 0xFF, 0xF2, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF,
        0xFF, 0xFF, 0x00, 0x2E, 0x00, 0x20, 0x00, 0x33, 0x00, 0x30, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xC0, 0x00, 0x11, 0x08, 0x38, 0xD8, 0xFF, 0xD9, 0x03,
        0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0x06, 0xFF, 0xDA,
        0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F
    };

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<DCTDecodeFilterHandle, DCTDecodeFilter_Release> filter_handle;

    ASSERT_EQ(DCTDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter_handle.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(input_data_buffer.get(), nullptr);

    // The specific code matters here. A failed allocation would also report an error,
    // and the point of the case is that the size is refused before it is attempted.
    EXPECT_EQ(DCTDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_IMAGE_CODEC);
    EXPECT_EQ(decoded_data_buffer.get(), nullptr);
}

#if VANILLAPDF_FEATURE_JPEG2000

TEST(JPXDecodeFilter, Decode) {

    const unsigned char INPUT_DATA[] = {
        0x00, 0x00, 0x00, 0x0C, 0x6A, 0x50, 0x20, 0x20, 0x0D, 0x0A, 0x87, 0x0A, 0x00, 0x00, 0x00, 0x14,
        0x66, 0x74, 0x79, 0x70, 0x6A, 0x70, 0x32, 0x20, 0x00, 0x00, 0x00, 0x00, 0x6A, 0x70, 0x32, 0x20,
        0x00, 0x00, 0x00, 0x2D, 0x6A, 0x70, 0x32, 0x68, 0x00, 0x00, 0x00, 0x16, 0x69, 0x68, 0x64, 0x72,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x03, 0x07, 0x07, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x0F, 0x63, 0x6F, 0x6C, 0x72, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
        0x00, 0x6A, 0x70, 0x32, 0x63, 0xFF, 0x4F, 0xFF, 0x51, 0x00, 0x2F, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x07,
        0x01, 0x01, 0x07, 0x01, 0x01, 0x07, 0x01, 0x01, 0xFF, 0x5C, 0x00, 0x0D, 0x40, 0x40, 0x48, 0x48,
        0x50, 0x48, 0x48, 0x50, 0x48, 0x48, 0x50, 0xFF, 0x52, 0x00, 0x0C, 0x00, 0x00, 0x00, 0x01, 0x01,
        0x03, 0x04, 0x04, 0x00, 0x01, 0xFF, 0x64, 0x00, 0x0E, 0x00, 0x01, 0x4C, 0x54, 0x5F, 0x4A, 0x50,
        0x32, 0x5F, 0x32, 0x32, 0x30, 0xFF, 0x90, 0x00, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1D, 0x00,
        0x01, 0xFF, 0x93, 0xDF, 0x80, 0x08, 0x07, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80,
        0x80, 0x80, 0xFF, 0xD9
    };

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<JPXDecodeFilterHandle, JPXDecodeFilter_Release> filter_handle;

    ASSERT_EQ(JPXDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter_handle.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(input_data_buffer.get(), nullptr);

    ASSERT_EQ(JPXDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_data_buffer.get(), nullptr);
}

struct JPXMalformedCase {
    std::string_view name;
    std::vector<uint8_t> data;
};

class JPXDecodeMalformedTest : public ::testing::TestWithParam<JPXMalformedCase> {};

TEST_P(JPXDecodeMalformedTest, RejectsInvalidInput) {
    const auto& param = GetParam();

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<JPXDecodeFilterHandle, JPXDecodeFilter_Release> filter_handle;

    ASSERT_EQ(JPXDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(param.data.data()),
        static_cast<size_type>(param.data.size()), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_NE(JPXDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded_data_buffer.get(), nullptr);
}

// SignatureBoxOnly is the JP2 signature box with nothing behind it. OpenJPEG asks
// for the following box, the source has no more data to give, and the decoder used
// to spin on that empty answer instead of stopping. Reaching the assertions at all
// is the point of the case, a regression hangs rather than fails.
INSTANTIATE_TEST_SUITE_P(
    JPXDecodeFilter,
    JPXDecodeMalformedTest,
    ::testing::Values(
        JPXMalformedCase{ "Empty", {} },
        JPXMalformedCase{ "SignatureBoxOnly", { 0x00, 0x00, 0x00, 0x0C, 0x6A, 0x50, 0x20, 0x20, 0x0D, 0x0A, 0x87, 0x0A } },
        JPXMalformedCase{ "TruncatedSignatureBox", { 0x00, 0x00, 0x00, 0x0C, 0x6A, 0x50 } },
        JPXMalformedCase{ "OversizedBoxLength", { 0x7F, 0xFF, 0xFF, 0xFF, 0x6A, 0x50, 0x20, 0x20, 0x0D, 0x0A, 0x87, 0x0A } },
        JPXMalformedCase{ "NotJPEG2000", { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07 } }
    ),
    [](const ::testing::TestParamInfo<JPXMalformedCase>& info) {
        return std::string(info.param.name);
    }
);

// The image decoded above with a single byte changed, so that the third component
// declares a horizontal subsampling of 65. OpenJPEG decodes that component into a
// single sample while the image grid stays three wide, and walking it through the
// image dimensions read past the end of its data.
TEST(JPXDecodeFilter, RejectsSubsampledComponent) {

    const unsigned char INPUT_DATA[] = {
        0x00, 0x00, 0x00, 0x0C, 0x6A, 0x50, 0x20, 0x20, 0x0D, 0x0A, 0x87, 0x0A,
        0x00, 0x00, 0x00, 0x14, 0x66, 0x74, 0x79, 0x70, 0x6A, 0x70, 0x32, 0x20,
        0x00, 0x00, 0x00, 0x00, 0x6A, 0x70, 0x32, 0x20, 0x00, 0x00, 0x00, 0x2D,
        0x6A, 0x70, 0x32, 0x68, 0x00, 0x00, 0x00, 0x16, 0x69, 0x68, 0x64, 0x72,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x03, 0x01, 0x00, 0x07, 0x07,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x63, 0x6F, 0x6C, 0x72, 0x01, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6A, 0x70, 0x32,
        0x63, 0xFF, 0x4F, 0xFF, 0x51, 0x00, 0x2F, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x07, 0x01, 0x01, 0x07, 0x01,
        0x01, 0x07, 0x41, 0x01, 0xFF, 0x5C, 0x00, 0x0D, 0x40, 0x40, 0x48, 0x48,
        0x50, 0x48, 0x48, 0x50, 0x48, 0x48, 0x50, 0xFF, 0x52, 0x00, 0x0C, 0x00,
        0x00, 0x00, 0x01, 0x01, 0x03, 0x04, 0x04, 0x30, 0x01, 0xFF, 0x64, 0x00,
        0x0E, 0x00, 0x01, 0x4C, 0x54, 0x5F, 0x4A, 0x50, 0x32, 0x5F, 0x32, 0x32,
        0x30, 0xFF, 0x90, 0x00, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1D, 0x00,
        0x3A, 0xFF, 0x93, 0xDF, 0x80, 0x08, 0x07, 0x80, 0x80, 0x80, 0x80, 0x80,
        0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xFF, 0xD9
    };

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<JPXDecodeFilterHandle, JPXDecodeFilter_Release> filter_handle;

    ASSERT_EQ(JPXDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter_handle.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(input_data_buffer.get(), nullptr);

    EXPECT_NE(JPXDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded_data_buffer.get(), nullptr);
}

// The image decoded above with its header rewritten to declare a 32768x32768 grid in
// three components, which is 3 GiB of samples out of 212 bytes. The size is refused
// before opj_decode, which would otherwise fill a four byte sample buffer per
// component first, taking the memory the rejection is meant to save.
TEST(JPXDecodeFilter, RejectsOversizedDimensions) {

    const unsigned char INPUT_DATA[] = {
        0x00, 0x00, 0x00, 0x0C, 0x6A, 0x50, 0x20, 0x20, 0x0D, 0x0A, 0x87, 0x0A,
        0x00, 0x00, 0x00, 0x14, 0x66, 0x74, 0x79, 0x70, 0x6A, 0x70, 0x32, 0x20,
        0x00, 0x00, 0x00, 0x00, 0x6A, 0x70, 0x32, 0x20, 0x00, 0x00, 0x00, 0x2D,
        0x6A, 0x70, 0x32, 0x68, 0x00, 0x00, 0x00, 0x16, 0x69, 0x68, 0x64, 0x72,
        0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x03, 0x07, 0x07,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x63, 0x6F, 0x6C, 0x72, 0x01, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x6A, 0x70, 0x32,
        0x63, 0xFF, 0x4F, 0xFF, 0x51, 0x00, 0x2F, 0x00, 0x00, 0x00, 0x00, 0x80,
        0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x07, 0x01, 0x01, 0x07, 0x01,
        0x01, 0x07, 0x01, 0x01, 0xFF, 0x5C, 0x00, 0x0D, 0x40, 0x40, 0x48, 0x48,
        0x50, 0x48, 0x48, 0x50, 0x48, 0x48, 0x50, 0xFF, 0x52, 0x00, 0x0C, 0x00,
        0x00, 0x00, 0x01, 0x01, 0x03, 0x04, 0x04, 0x00, 0x01, 0xFF, 0x64, 0x00,
        0x0E, 0x00, 0x01, 0x4C, 0x54, 0x5F, 0x4A, 0x50, 0x32, 0x5F, 0x32, 0x32,
        0x30, 0xFF, 0x90, 0x00, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1D, 0x00,
        0x01, 0xFF, 0x93, 0xDF, 0x80, 0x08, 0x07, 0x80, 0x80, 0x80, 0x80, 0x80,
        0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xFF, 0xD9
    };

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<JPXDecodeFilterHandle, JPXDecodeFilter_Release> filter_handle;

    ASSERT_EQ(JPXDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter_handle.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(input_data_buffer.get(), nullptr);

    // The specific code matters here. A failed allocation would also report an error,
    // and the point of the case is that the size is refused before it is attempted.
    EXPECT_EQ(JPXDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_IMAGE_CODEC);
    EXPECT_EQ(decoded_data_buffer.get(), nullptr);
}

#else

// Without OpenJPEG the filter still exists, so documents carrying JPXDecode images
// can be opened, and only the decode itself reports the missing support.
TEST(JPXDecodeFilter, DecodeNotSupported) {
    const unsigned char INPUT_DATA[] = { 0x00, 0x00, 0x00, 0x0C, 0x6A, 0x50, 0x20, 0x20, 0x0D, 0x0A, 0x87, 0x0A };

    HandleGuard<BufferHandle, Buffer_Release> input_data_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_data_buffer;
    HandleGuard<JPXDecodeFilterHandle, JPXDecodeFilter_Release> filter_handle;

    ASSERT_EQ(JPXDecodeFilter_Create(filter_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter_handle.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(input_data_buffer.get(), nullptr);

    EXPECT_EQ(JPXDecodeFilter_Decode(filter_handle, input_data_buffer, decoded_data_buffer.out()), VANILLAPDF_ERROR_NOT_SUPPORTED);
    EXPECT_EQ(decoded_data_buffer.get(), nullptr);
}

#endif

// --- RunLengthDecode -----------------------------------------------------
//
// Encoded data is a sequence of runs introduced by a single length byte
// (PDF 32000-1:2008, 7.4.5): 0-127 copies the following length + 1 bytes
// literally, 128 ends the data, and 129-255 repeats the following byte
// 257 - length times.

static void RunLengthDecodeAndCompare(
    const std::vector<uint8_t>& encoded, const std::vector<uint8_t>& expected) {

    HandleGuard<RunLengthDecodeFilterHandle, RunLengthDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(RunLengthDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(filter.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(encoded.data()), static_cast<size_type>(encoded.size()), input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(RunLengthDecodeFilter_Decode(filter, input_buffer, decoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_buffer.get(), nullptr);

    string_type decoded_data = nullptr;
    size_type decoded_len = 0;
    ASSERT_EQ(Buffer_GetData(decoded_buffer, &decoded_data, &decoded_len), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(decoded_len, expected.size());
    for (size_type i = 0; i < decoded_len; ++i) {
        EXPECT_EQ(static_cast<unsigned char>(decoded_data[i]), expected[i]);
    }
}

struct RunLengthDecodeCase {
    std::string_view name;
    std::vector<uint8_t> encoded;
    std::vector<uint8_t> expected;
};

class RunLengthDecodeTest : public ::testing::TestWithParam<RunLengthDecodeCase> {};

TEST_P(RunLengthDecodeTest, DecodesExpectedData) {
    const auto& param = GetParam();
    RunLengthDecodeAndCompare(param.encoded, param.expected);
}

INSTANTIATE_TEST_SUITE_P(
    RunLengthDecodeFilter,
    RunLengthDecodeTest,
    ::testing::Values(
        // A single literal sequence of three bytes
        RunLengthDecodeCase{ "Literal", { 0x02, 0x41, 0x42, 0x43, 0x80 }, { 0x41, 0x42, 0x43 } },

        // 257 - 253 = 4 repetitions of a single byte
        RunLengthDecodeCase{ "Run", { 0xFD, 0x5A, 0x80 }, { 0x5A, 0x5A, 0x5A, 0x5A } },

        // 257 - 255 = 2 repetitions, the shortest run that can be encoded
        RunLengthDecodeCase{ "ShortestRun", { 0xFF, 0x5A, 0x80 }, { 0x5A, 0x5A } },

        // 257 - 129 = 128 repetitions, the longest run that can be encoded
        RunLengthDecodeCase{ "LongestRun", { 0x81, 0x5A, 0x80 }, std::vector<uint8_t>(128, 0x5A) },

        // Literal and repeated runs mixed within a single stream
        RunLengthDecodeCase{ "MixedRuns", { 0x01, 0x41, 0x42, 0xFE, 0x5A, 0x00, 0x43, 0x80 }, { 0x41, 0x42, 0x5A, 0x5A, 0x5A, 0x43 } },

        // Nothing but the end of data marker
        RunLengthDecodeCase{ "EmptyData", { 0x80 }, {} },

        // Data following the end of data marker is discarded
        RunLengthDecodeCase{ "TrailingDataIgnored", { 0x00, 0x41, 0x80, 0x00, 0x42 }, { 0x41 } },

        // A missing end of data marker is tolerated, the input simply runs out
        RunLengthDecodeCase{ "MissingEndOfData", { 0x00, 0x41 }, { 0x41 } }
    ),
    [](const ::testing::TestParamInfo<RunLengthDecodeCase>& info) {
        return std::string(info.param.name);
    }
);

TEST(RunLengthDecodeFilter, RejectsTruncatedLiteral) {

    // The length byte announces three literal bytes, but only two follow
    const unsigned char INPUT_DATA[] = { 0x02, 0x41, 0x42 };

    HandleGuard<RunLengthDecodeFilterHandle, RunLengthDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(RunLengthDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_NE(RunLengthDecodeFilter_Decode(filter, input_buffer, decoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded_buffer.get(), nullptr);
}

TEST(RunLengthDecodeFilter, RejectsTruncatedRun) {

    // The length byte announces a repeated byte that never follows
    const unsigned char INPUT_DATA[] = { 0xFD };

    HandleGuard<RunLengthDecodeFilterHandle, RunLengthDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(RunLengthDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(INPUT_DATA), sizeof(INPUT_DATA), input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_NE(RunLengthDecodeFilter_Decode(filter, input_buffer, decoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(decoded_buffer.get(), nullptr);
}

// Round-trips data through the encoder and back, and additionally verifies the
// encoder output when the caller pins the expected encoding.
static void RunLengthEncodeDecodeAndCompare(
    const std::vector<uint8_t>& input, const std::vector<uint8_t>* expected_encoded) {

    HandleGuard<RunLengthDecodeFilterHandle, RunLengthDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<BufferHandle, Buffer_Release> encoded_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(RunLengthDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(input.data()), static_cast<size_type>(input.size()), input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(RunLengthDecodeFilter_Encode(filter, input_buffer, encoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(encoded_buffer.get(), nullptr);

    string_type encoded_data = nullptr;
    size_type encoded_len = 0;
    ASSERT_EQ(Buffer_GetData(encoded_buffer, &encoded_data, &encoded_len), VANILLAPDF_ERROR_SUCCESS);

    // The encoded data always ends with the end of data marker
    ASSERT_GT(encoded_len, 0u);
    EXPECT_EQ(static_cast<unsigned char>(encoded_data[encoded_len - 1]), 0x80);

    if (expected_encoded != nullptr) {
        ASSERT_EQ(encoded_len, expected_encoded->size());
        for (size_type i = 0; i < encoded_len; ++i) {
            EXPECT_EQ(static_cast<unsigned char>(encoded_data[i]), (*expected_encoded)[i]);
        }
    }

    ASSERT_EQ(RunLengthDecodeFilter_Decode(filter, encoded_buffer, decoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_buffer.get(), nullptr);

    string_type decoded_data = nullptr;
    size_type decoded_len = 0;
    ASSERT_EQ(Buffer_GetData(decoded_buffer, &decoded_data, &decoded_len), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(decoded_len, input.size());
    for (size_type i = 0; i < decoded_len; ++i) {
        EXPECT_EQ(static_cast<unsigned char>(decoded_data[i]), input[i]);
    }
}

struct RunLengthEncodeCase {
    std::string_view name;
    std::vector<uint8_t> input;
    std::vector<uint8_t> expected_encoded;
};

class RunLengthEncodeTest : public ::testing::TestWithParam<RunLengthEncodeCase> {};

TEST_P(RunLengthEncodeTest, EncodeDecodeCheck) {
    const auto& param = GetParam();
    RunLengthEncodeDecodeAndCompare(param.input, &param.expected_encoded);
}

INSTANTIATE_TEST_SUITE_P(
    RunLengthDecodeFilter,
    RunLengthEncodeTest,
    ::testing::Values(
        // An empty input produces nothing but the end of data marker
        RunLengthEncodeCase{ "Empty", {}, { 0x80 } },

        // Data without repetitions becomes a single literal sequence
        RunLengthEncodeCase{ "NoRepetitions", { 0x41, 0x42, 0x43 }, { 0x02, 0x41, 0x42, 0x43, 0x80 } },

        // Three repetitions are the shortest run that is worth encoding as a run
        RunLengthEncodeCase{ "ShortestWorthwhileRun", { 0x5A, 0x5A, 0x5A }, { 0xFE, 0x5A, 0x80 } },

        // Two repetitions cost less inside the surrounding literal sequence
        RunLengthEncodeCase{ "PairStaysLiteral", { 0x41, 0x5A, 0x5A, 0x42 }, { 0x03, 0x41, 0x5A, 0x5A, 0x42, 0x80 } },

        // A run in the middle terminates the literal sequence before it
        RunLengthEncodeCase{ "LiteralThenRun", { 0x41, 0x42, 0x5A, 0x5A, 0x5A, 0x5A }, { 0x01, 0x41, 0x42, 0xFD, 0x5A, 0x80 } }
    ),
    [](const ::testing::TestParamInfo<RunLengthEncodeCase>& info) {
        return std::string(info.param.name);
    }
);

TEST(RunLengthDecodeFilter, EncodeDecodeMaximumLengths) {

    // 128 bytes is the longest run and the longest literal sequence a single
    // length byte can express, so both have to spill into a second run here
    std::vector<uint8_t> input(200, 0x5A);
    for (size_t i = 0; i < 200; ++i) {
        input.push_back(static_cast<uint8_t>(i));
    }

    RunLengthEncodeDecodeAndCompare(input, nullptr);
}

static void ASCII85EncodeDecodeAndCompare(
    const std::vector<uint8_t>& input, const std::string* expected_encoded) {

    HandleGuard<ASCII85DecodeFilterHandle, ASCII85DecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<BufferHandle, Buffer_Release> encoded_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(ASCII85DecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(input.data()), static_cast<size_type>(input.size()), input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(ASCII85DecodeFilter_Encode(filter, input_buffer, encoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(encoded_buffer.get(), nullptr);

    string_type encoded_data = nullptr;
    size_type encoded_len = 0;
    ASSERT_EQ(Buffer_GetData(encoded_buffer, &encoded_data, &encoded_len), VANILLAPDF_ERROR_SUCCESS);

    if (expected_encoded != nullptr) {
        EXPECT_EQ(std::string(encoded_data, encoded_len), *expected_encoded);
    }

    ASSERT_EQ(ASCII85DecodeFilter_Decode(filter, encoded_buffer, decoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_buffer.get(), nullptr);

    string_type decoded_data = nullptr;
    size_type decoded_len = 0;
    ASSERT_EQ(Buffer_GetData(decoded_buffer, &decoded_data, &decoded_len), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(decoded_len, input.size());
    for (size_type i = 0; i < decoded_len; ++i) {
        EXPECT_EQ(static_cast<unsigned char>(decoded_data[i]), input[i]);
    }
}

struct ASCII85EncodeCase {
    std::string_view name;
    std::vector<uint8_t> input;
    std::string expected_encoded;
};

class ASCII85EncodeTest : public ::testing::TestWithParam<ASCII85EncodeCase> {};

TEST_P(ASCII85EncodeTest, EncodeDecodeCheck) {
    const auto& param = GetParam();
    ASCII85EncodeDecodeAndCompare(param.input, &param.expected_encoded);
}

INSTANTIATE_TEST_SUITE_P(
    ASCII85DecodeFilter,
    ASCII85EncodeTest,
    ::testing::Values(
        // An empty input produces nothing but the end of data marker
        ASCII85EncodeCase{ "Empty", {}, "~>" },

        // A complete group of four bytes becomes five characters
        ASCII85EncodeCase{ "CompleteGroup", { 'M', 'a', 'n', ' ' }, "9jqo^~>" },

        // The largest group value uses the highest digits
        ASCII85EncodeCase{ "MaximumValue", { 0xFF, 0xFF, 0xFF, 0xFF }, "s8W-!~>" },

        // A complete group of zero bytes is abbreviated to 'z'
        ASCII85EncodeCase{ "ZeroGroup", { 0x00, 0x00, 0x00, 0x00 }, "z~>" },

        // A final partial group of n bytes is written as n + 1 characters
        ASCII85EncodeCase{ "PartialGroupOneByte", { 'M' }, "9`~>" },
        ASCII85EncodeCase{ "PartialGroupTwoBytes", { 'M', 'a' }, "9jn~>" },
        ASCII85EncodeCase{ "PartialGroupThreeBytes", { 'M', 'a', 'n' }, "9jqo~>" },

        // The largest partial group value still fits into four bytes when padded with 'u'
        ASCII85EncodeCase{ "PartialMaximumValue", { 0xFF, 0xFF, 0xFF }, "s8W*~>" },

        // A partial group of zero bytes is never abbreviated to 'z'
        ASCII85EncodeCase{ "PartialZeroGroup", { 0x00, 0x00 }, "!!!~>" },

        // Groups are encoded one after another, followed by the partial group
        ASCII85EncodeCase{ "MultipleGroups", { 0x00, 0x00, 0x00, 0x00, 'M', 'a', 'n', ' ', 0x00 }, "z9jqo^!!~>" }
    ),
    [](const ::testing::TestParamInfo<ASCII85EncodeCase>& info) {
        return std::string(info.param.name);
    }
);

TEST(ASCII85DecodeFilter, EncodeDecodeAllByteValues) {
    std::vector<uint8_t> input;
    for (int i = 0; i < 256; ++i) {
        input.push_back(static_cast<uint8_t>(i));
    }

    ASCII85EncodeDecodeAndCompare(input, nullptr);
}

TEST(ASCII85DecodeFilter, EncodeDecodePartialGroups) {

    // Every byte value in a final partial group of each possible length
    for (int value = 0; value < 256; ++value) {
        for (size_t group_length = 1; group_length < 4; ++group_length) {
            std::vector<uint8_t> input(group_length, static_cast<uint8_t>(value));
            ASCII85EncodeDecodeAndCompare(input, nullptr);
        }
    }
}

struct ASCII85DecodeCase {
    std::string_view name;
    std::string encoded;
    error_type expected_error;
    std::vector<uint8_t> expected_decoded;
};

class ASCII85DecodeTest : public ::testing::TestWithParam<ASCII85DecodeCase> {};

TEST_P(ASCII85DecodeTest, DecodeCheck) {
    const auto& param = GetParam();

    HandleGuard<ASCII85DecodeFilterHandle, ASCII85DecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> encoded_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(ASCII85DecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(param.encoded.data(), static_cast<size_type>(param.encoded.size()), encoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(ASCII85DecodeFilter_Decode(filter, encoded_buffer, decoded_buffer.out()), param.expected_error);
    if (param.expected_error != VANILLAPDF_ERROR_SUCCESS) {
        return;
    }

    string_type decoded_data = nullptr;
    size_type decoded_len = 0;
    ASSERT_EQ(Buffer_GetData(decoded_buffer, &decoded_data, &decoded_len), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(decoded_len, param.expected_decoded.size());
    for (size_type i = 0; i < decoded_len; ++i) {
        EXPECT_EQ(static_cast<unsigned char>(decoded_data[i]), param.expected_decoded[i]);
    }
}

INSTANTIATE_TEST_SUITE_P(
    ASCII85DecodeFilter,
    ASCII85DecodeTest,
    ::testing::Values(
        // White space between the digits is ignored
        ASCII85DecodeCase{ "WhiteSpace", "9jq o^\n~>", VANILLAPDF_ERROR_SUCCESS, { 'M', 'a', 'n', ' ' } },

        // A single digit in the final group cannot carry even one byte
        ASCII85DecodeCase{ "PartialGroupOneDigit", "9jqo^9~>", VANILLAPDF_ERROR_PARSE_EXCEPTION, {} },

        // Five digits can express values that do not fit into four bytes
        ASCII85DecodeCase{ "GroupValueOverflow", "uuuuu~>", VANILLAPDF_ERROR_PARSE_EXCEPTION, {} },

        // A final partial group can overflow as well once padded with 'u'
        ASCII85DecodeCase{ "PartialGroupValueOverflow", "s9~>", VANILLAPDF_ERROR_PARSE_EXCEPTION, {} },

        // The 'z' abbreviation is not allowed inside a group
        ASCII85DecodeCase{ "ZeroInsideGroup", "9jzqo~>", VANILLAPDF_ERROR_PARSE_EXCEPTION, {} }
    ),
    [](const ::testing::TestParamInfo<ASCII85DecodeCase>& info) {
        return std::string(info.param.name);
    }
);

static void ASCIIHexEncodeDecodeAndCompare(
    const std::vector<uint8_t>& input, const std::string* expected_encoded) {

    HandleGuard<ASCIIHexDecodeFilterHandle, ASCIIHexDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> input_buffer;
    HandleGuard<BufferHandle, Buffer_Release> encoded_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(ASCIIHexDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(input.data()), static_cast<size_type>(input.size()), input_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(ASCIIHexDecodeFilter_Encode(filter, input_buffer, encoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(encoded_buffer.get(), nullptr);

    string_type encoded_data = nullptr;
    size_type encoded_len = 0;
    ASSERT_EQ(Buffer_GetData(encoded_buffer, &encoded_data, &encoded_len), VANILLAPDF_ERROR_SUCCESS);

    // The encoded data always ends with the end of data marker
    ASSERT_GT(encoded_len, 0u);
    EXPECT_EQ(encoded_data[encoded_len - 1], '>');

    if (expected_encoded != nullptr) {
        EXPECT_EQ(std::string(encoded_data, encoded_len), *expected_encoded);
    }

    ASSERT_EQ(ASCIIHexDecodeFilter_Decode(filter, encoded_buffer, decoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_buffer.get(), nullptr);

    string_type decoded_data = nullptr;
    size_type decoded_len = 0;
    ASSERT_EQ(Buffer_GetData(decoded_buffer, &decoded_data, &decoded_len), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(decoded_len, input.size());
    for (size_type i = 0; i < decoded_len; ++i) {
        EXPECT_EQ(static_cast<unsigned char>(decoded_data[i]), input[i]);
    }
}

struct ASCIIHexEncodeCase {
    std::string_view name;
    std::vector<uint8_t> input;
    std::string expected_encoded;
};

class ASCIIHexEncodeTest : public ::testing::TestWithParam<ASCIIHexEncodeCase> {};

TEST_P(ASCIIHexEncodeTest, EncodeDecodeCheck) {
    const auto& param = GetParam();
    ASCIIHexEncodeDecodeAndCompare(param.input, &param.expected_encoded);
}

INSTANTIATE_TEST_SUITE_P(
    ASCIIHexDecodeFilter,
    ASCIIHexEncodeTest,
    ::testing::Values(
        // An empty input produces nothing but the end of data marker
        ASCIIHexEncodeCase{ "Empty", {}, ">" },

        // Every byte becomes two upper case hexadecimal digits
        ASCIIHexEncodeCase{ "SingleByte", { 0xA5 }, "A5>" },

        // Both digits of a byte are padded, so leading zero nibbles are kept
        ASCIIHexEncodeCase{ "BoundaryValues", { 0x00, 0x0F, 0x10, 0x7F, 0x80, 0xFF }, "000F107F80FF>" },

        // Longer data stays on a single line without any line breaks
        ASCIIHexEncodeCase{
            "NoLineBreaks",
            std::vector<uint8_t>(33, 0xAB),
            "ABABABABABABABABABABABABABABABABABABABABABABABABABABABABABABABABAB>" }
    ),
    [](const ::testing::TestParamInfo<ASCIIHexEncodeCase>& info) {
        return std::string(info.param.name);
    }
);

TEST(ASCIIHexDecodeFilter, EncodeDecodeAllByteValues) {
    std::vector<uint8_t> input;
    for (int i = 0; i < 256; ++i) {
        input.push_back(static_cast<uint8_t>(i));
    }

    ASCIIHexEncodeDecodeAndCompare(input, nullptr);
}

struct ASCIIHexDecodeCase {
    std::string_view name;
    std::string encoded;
    error_type expected_error;
    std::vector<uint8_t> expected_decoded;
};

class ASCIIHexDecodeTest : public ::testing::TestWithParam<ASCIIHexDecodeCase> {};

TEST_P(ASCIIHexDecodeTest, DecodeCheck) {
    const auto& param = GetParam();

    HandleGuard<ASCIIHexDecodeFilterHandle, ASCIIHexDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> encoded_buffer;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer;

    ASSERT_EQ(ASCIIHexDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(param.encoded.data(), static_cast<size_type>(param.encoded.size()), encoded_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(ASCIIHexDecodeFilter_Decode(filter, encoded_buffer, decoded_buffer.out()), param.expected_error);
    if (param.expected_error != VANILLAPDF_ERROR_SUCCESS) {
        return;
    }

    string_type decoded_data = nullptr;
    size_type decoded_len = 0;
    ASSERT_EQ(Buffer_GetData(decoded_buffer, &decoded_data, &decoded_len), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(decoded_len, param.expected_decoded.size());
    for (size_type i = 0; i < decoded_len; ++i) {
        EXPECT_EQ(static_cast<unsigned char>(decoded_data[i]), param.expected_decoded[i]);
    }
}

INSTANTIATE_TEST_SUITE_P(
    ASCIIHexDecodeFilter,
    ASCIIHexDecodeTest,
    ::testing::Values(
        // An odd final digit is treated as if it is followed by the digit zero
        ASCIIHexDecodeCase{ "OddFinalDigit", "A>", VANILLAPDF_ERROR_SUCCESS, { 0xA0 } },
        ASCIIHexDecodeCase{ "OddFinalDigitAfterPairs", "41 4", VANILLAPDF_ERROR_SUCCESS, { 0x41, 0x40 } },

        // Lower case digits are accepted
        ASCIIHexDecodeCase{ "LowerCase", "a5ff>", VANILLAPDF_ERROR_SUCCESS, { 0xA5, 0xFF } },

        // White space between and inside the pairs is ignored
        ASCIIHexDecodeCase{ "WhiteSpace", "4 1\n42\t>", VANILLAPDF_ERROR_SUCCESS, { 0x41, 0x42 } },

        // Data after the end of data marker is ignored
        ASCIIHexDecodeCase{ "DataAfterMarker", "41>zz", VANILLAPDF_ERROR_SUCCESS, { 0x41 } },

        // Characters other than hexadecimal digits are rejected, in either position of a pair
        ASCIIHexDecodeCase{ "IllegalFirstCharacter", "G1>", VANILLAPDF_ERROR_PARSE_EXCEPTION, {} },
        ASCIIHexDecodeCase{ "IllegalSecondCharacter", "1G>", VANILLAPDF_ERROR_PARSE_EXCEPTION, {} },

        // A number prefix or a sign is not part of the hexadecimal digits
        ASCIIHexDecodeCase{ "NumberPrefix", "0x41>", VANILLAPDF_ERROR_PARSE_EXCEPTION, {} },
        ASCIIHexDecodeCase{ "Sign", "-1>", VANILLAPDF_ERROR_PARSE_EXCEPTION, {} }
    ),
    [](const ::testing::TestParamInfo<ASCIIHexDecodeCase>& info) {
        return std::string(info.param.name);
    }
);

TEST(FilterBase, ToUnknown_NullChecks) {
    IUnknownHandle* unknown = nullptr;

    EXPECT_EQ(FilterBase_ToUnknown(nullptr, &unknown), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(FilterBase, FromUnknown_NullChecks) {
    FilterBaseHandle* filter = nullptr;

    EXPECT_EQ(FilterBase_FromUnknown(nullptr, &filter), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

} /* filters */
