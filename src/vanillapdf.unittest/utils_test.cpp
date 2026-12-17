#include "unittest.h"
#include "handle_guard.h"

#include <cstdlib>
#include <string>
#include <string_view>

namespace utils {

class BufferParamTest : public ::testing::TestWithParam<std::string_view> {
};

TEST_P(BufferParamTest, CreateFromData) {
    auto data = GetParam();

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    string_type check_data_ptr = nullptr;
    size_type check_data_len = 0;

    // Create buffer with data
    ASSERT_EQ(Buffer_CreateFromData(data.data(), data.size(), buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    // Read data information from buffer
    ASSERT_EQ(Buffer_GetData(buffer_ptr, &check_data_ptr, &check_data_len), VANILLAPDF_ERROR_SUCCESS);

    // Verify the data and length returned by Buffer_GetData
    ASSERT_EQ(check_data_len, data.size());
    for (uint32_t i = 0; i < data.size(); ++i) {
        EXPECT_EQ(check_data_ptr[i], data[i]);
    }
}

INSTANTIATE_TEST_SUITE_P(
    /* empty */,
    BufferParamTest,
    ::testing::Values(
        "",
        "Hello",
        "1234567890",
        "special_chars!@#$%^&*()",
        "\x00\x01\xFE\xFF"
    )
);

TEST(Buffer, CreateRelease) {

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;

    ASSERT_EQ(Buffer_Create(buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);
}

TEST(Buffer, NullCheck) {
    EXPECT_EQ(Buffer_Create(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Buffer_Release(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(Buffer, CreateFromNullZeroLength) {
    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    string_type check_data_ptr = nullptr;
    size_type check_data_len = 0;

    // A null pointer with zero length is a valid representation of an empty buffer
    ASSERT_EQ(Buffer_CreateFromData(nullptr, 0, buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    // The resulting buffer is empty
    ASSERT_EQ(Buffer_GetData(buffer_ptr, &check_data_ptr, &check_data_len), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(check_data_len, 0);
}

TEST(Buffer, CreateFromNullNonZeroLengthRejected) {
    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;

    // A null pointer with a non-zero length is invalid and must be rejected
    EXPECT_EQ(Buffer_CreateFromData(nullptr, 1, buffer_ptr.out()), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(buffer_ptr.get(), nullptr);
}

TEST(Buffer, SetDataNullZeroLength) {
    const char INITIAL_DATA[] = "initial";

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    string_type check_data_ptr = nullptr;
    size_type check_data_len = 0;

    ASSERT_EQ(Buffer_CreateFromData(INITIAL_DATA, sizeof(INITIAL_DATA) - 1, buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    // A null pointer with zero length clears the buffer instead of failing
    ASSERT_EQ(Buffer_SetData(buffer_ptr, nullptr, 0), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_GetData(buffer_ptr, &check_data_ptr, &check_data_len), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(check_data_len, 0);
}

TEST(Buffer, SetDataNullNonZeroLengthRejected) {
    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;

    ASSERT_EQ(Buffer_Create(buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    // A null pointer with a non-zero length is invalid and must be rejected
    EXPECT_EQ(Buffer_SetData(buffer_ptr, nullptr, 1), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(Buffer, Conversion) {
    HandleGuard<BufferHandle, Buffer_Release> buffer_handle;
    HandleGuard<IUnknownHandle, IUnknown_Release> unknown_buffer_handle;

    ASSERT_EQ(Buffer_Create(buffer_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_handle.get(), nullptr);

    ASSERT_EQ(Buffer_ToUnknown(buffer_handle, unknown_buffer_handle.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown_buffer_handle.get(), nullptr);
}

// Base64

static std::string_view GetBufferView(BufferHandle* buffer) {
    string_type data = nullptr;
    size_type size = 0;
    EXPECT_EQ(Buffer_GetData(buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    return std::string_view(data, size);
}

static error_type DecodeBase64(std::string_view text, HandleGuard<BufferHandle, Buffer_Release>& decoded) {
    HandleGuard<BufferHandle, Buffer_Release> input;
    EXPECT_EQ(Buffer_CreateFromData(text.data(), text.size(), input.out()), VANILLAPDF_ERROR_SUCCESS);
    return Buffer_FromBase64(input, decoded.out());
}

struct Base64Vector {
    std::string_view decoded;
    std::string_view encoded;
};

class Base64VectorTest : public ::testing::TestWithParam<Base64Vector> {
};

// RFC 4648, section 10, plus bytes that use the last characters of the alphabet
INSTANTIATE_TEST_SUITE_P(
    /* empty */,
    Base64VectorTest,
    ::testing::Values(
        Base64Vector{ "", "" },
        Base64Vector{ "f", "Zg==" },
        Base64Vector{ "fo", "Zm8=" },
        Base64Vector{ "foo", "Zm9v" },
        Base64Vector{ "foob", "Zm9vYg==" },
        Base64Vector{ "fooba", "Zm9vYmE=" },
        Base64Vector{ "foobar", "Zm9vYmFy" },
        Base64Vector{ std::string_view("\x00\x00\x00", 3), "AAAA" },
        Base64Vector{ "\xFB\xFF\xBF", "+/+/" },
        Base64Vector{ "\xFF\xFF\xFF\xFF", "/////w==" }
    )
);

TEST_P(Base64VectorTest, Encode) {
    auto vector = GetParam();

    HandleGuard<BufferHandle, Buffer_Release> input;
    HandleGuard<BufferHandle, Buffer_Release> encoded;

    ASSERT_EQ(Buffer_CreateFromData(vector.decoded.data(), vector.decoded.size(), input.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_ToBase64(input, encoded.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(GetBufferView(encoded), vector.encoded);
}

TEST_P(Base64VectorTest, Decode) {
    auto vector = GetParam();

    HandleGuard<BufferHandle, Buffer_Release> decoded;
    ASSERT_EQ(DecodeBase64(vector.encoded, decoded), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(GetBufferView(decoded), vector.decoded);
}

TEST(Buffer, Base64NullCheck) {
    HandleGuard<BufferHandle, Buffer_Release> buffer;
    HandleGuard<BufferHandle, Buffer_Release> result;

    ASSERT_EQ(Buffer_Create(buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(Buffer_ToBase64(nullptr, result.out()), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Buffer_ToBase64(buffer, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Buffer_FromBase64(nullptr, result.out()), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(Buffer_FromBase64(buffer, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(Buffer, Base64DecodeSkipsWhiteSpace) {
    HandleGuard<BufferHandle, Buffer_Release> decoded;
    ASSERT_EQ(DecodeBase64(" Zm9v\r\nYmE=\t\n", decoded), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(GetBufferView(decoded), "fooba");
}

class Base64InvalidTest : public ::testing::TestWithParam<std::string_view> {
};

INSTANTIATE_TEST_SUITE_P(
    /* empty */,
    Base64InvalidTest,
    ::testing::Values(
        // A character outside the alphabet
        "Zm9v!mFy",
        "Zm9-YmFy",
        std::string_view("Zm9v\0mFy", 8),

        // Not a multiple of 4
        "Z",
        "Zm9",
        "Zm9vY",
        "Zm9vYmF",

        // Data after the padding, too much padding
        "Zg==Zg==",
        "Zm=v",
        "Z===",
        "===="
    )
);

TEST_P(Base64InvalidTest, DecodeRejected) {
    HandleGuard<BufferHandle, Buffer_Release> decoded;
    EXPECT_EQ(DecodeBase64(GetParam(), decoded), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(decoded.get(), nullptr);
}

TEST(Buffer, Base64RoundTripAllByteValues) {
    // Every byte value, at every position of a group of 3
    std::string data;
    for (int repeat = 0; repeat < 3; repeat += 1) {
        for (int value = 0; value < 256; value += 1) {
            data.push_back(static_cast<char>(value));
        }

        data.push_back('x');
    }

    HandleGuard<BufferHandle, Buffer_Release> input;
    HandleGuard<BufferHandle, Buffer_Release> encoded;
    HandleGuard<BufferHandle, Buffer_Release> decoded;

    ASSERT_EQ(Buffer_CreateFromData(data.data(), data.size(), input.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_ToBase64(input, encoded.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_FromBase64(encoded, decoded.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(GetBufferView(decoded), data);
}

void SetCheckLoggingSeverity(LoggingSeverity desired_severity) {
    LoggingSeverity logging_severity = LoggingSeverity_Undefined;

    ASSERT_EQ(Logging_SetSeverity(desired_severity), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Logging_GetSeverity(&logging_severity), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(logging_severity, desired_severity);
}

TEST(Logging, Severity) {
    SetCheckLoggingSeverity(LoggingSeverity_Trace);
    SetCheckLoggingSeverity(LoggingSeverity_Debug);
    SetCheckLoggingSeverity(LoggingSeverity_Info);
    SetCheckLoggingSeverity(LoggingSeverity_Warning);
    SetCheckLoggingSeverity(LoggingSeverity_Error);
    SetCheckLoggingSeverity(LoggingSeverity_Critical);
    SetCheckLoggingSeverity(LoggingSeverity_Off);
}

#if GTEST_HAS_DEATH_TEST

// Releases a file after Logging_Shutdown. The file destructor logs, which
// crashed when the shutdown left no default logger.
static void UseLibraryAfterShutdown() {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    if (InputOutputStream_CreateFromMemory(io_stream.out()) != VANILLAPDF_ERROR_SUCCESS) {
        std::exit(1);
    }

    FileHandle* file = nullptr;
    if (File_CreateStream(io_stream, "logging-shutdown", &file) != VANILLAPDF_ERROR_SUCCESS) {
        std::exit(2);
    }

    if (Logging_Shutdown() != VANILLAPDF_ERROR_SUCCESS) {
        std::exit(3);
    }

    if (File_Release(file) != VANILLAPDF_ERROR_SUCCESS) {
        std::exit(4);
    }

    LoggingSeverity logging_severity = LoggingSeverity_Undefined;
    if (Logging_GetSeverity(&logging_severity) != VANILLAPDF_ERROR_SUCCESS) {
        std::exit(5);
    }

    if (Logging_Shutdown() != VANILLAPDF_ERROR_SUCCESS) {
        std::exit(6);
    }

    std::exit(0);
}

// Runs in a child process, so that the shutdown does not affect the other tests
TEST(Logging, UseAfterShutdown) {
    EXPECT_EXIT(UseLibraryAfterShutdown(), ::testing::ExitedWithCode(0), "");
}

#endif // GTEST_HAS_DEATH_TEST

TEST(ObjectDiagnostics, NullCheck) {
    EXPECT_EQ(ObjectDiagnostics_GetActiveObjectCount(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(ObjectDiagnostics_GetPeakObjectCount(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(ObjectDiagnostics_GetTotalObjectsCreated(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(ObjectDiagnostics, ActiveCountTracksCreateRelease) {
    bigint_type baseline = 0;
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&baseline), VANILLAPDF_ERROR_SUCCESS);

    {
        HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
        ASSERT_EQ(Buffer_Create(buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);

        bigint_type after_create = 0;
        ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&after_create), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_GT(after_create, baseline);
    }

    bigint_type after_release = 0;
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&after_release), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(after_release, baseline);
}

TEST(ObjectDiagnostics, PeakTracksHighWatermark) {
    ASSERT_EQ(ObjectDiagnostics_ResetCounters(), VANILLAPDF_ERROR_SUCCESS);

    bigint_type peak_before = 0;
    ASSERT_EQ(ObjectDiagnostics_GetPeakObjectCount(&peak_before), VANILLAPDF_ERROR_SUCCESS);

    {
        HandleGuard<BufferHandle, Buffer_Release> buf1;
        HandleGuard<BufferHandle, Buffer_Release> buf2;
        ASSERT_EQ(Buffer_Create(buf1.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Buffer_Create(buf2.out()), VANILLAPDF_ERROR_SUCCESS);

        bigint_type peak_during = 0;
        ASSERT_EQ(ObjectDiagnostics_GetPeakObjectCount(&peak_during), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_GT(peak_during, peak_before);
    }

    // Peak should not decrease after releasing objects
    bigint_type peak_after = 0;
    bigint_type active_after = 0;
    ASSERT_EQ(ObjectDiagnostics_GetPeakObjectCount(&peak_after), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&active_after), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_GT(peak_after, active_after);
}

TEST(ObjectDiagnostics, TotalOnlyIncreases) {
    bigint_type total_before = 0;
    ASSERT_EQ(ObjectDiagnostics_GetTotalObjectsCreated(&total_before), VANILLAPDF_ERROR_SUCCESS);

    {
        HandleGuard<BufferHandle, Buffer_Release> buf;
        ASSERT_EQ(Buffer_Create(buf.out()), VANILLAPDF_ERROR_SUCCESS);
    }

    bigint_type total_after = 0;
    ASSERT_EQ(ObjectDiagnostics_GetTotalObjectsCreated(&total_after), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_GT(total_after, total_before);
}

TEST(ObjectDiagnostics, ResetCounters) {
    // Create and release an object to ensure counters are non-trivial
    {
        HandleGuard<BufferHandle, Buffer_Release> buf;
        ASSERT_EQ(Buffer_Create(buf.out()), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(ObjectDiagnostics_ResetCounters(), VANILLAPDF_ERROR_SUCCESS);

    bigint_type active = 0;
    bigint_type peak = 0;
    bigint_type total = 0;
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&active), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ObjectDiagnostics_GetPeakObjectCount(&peak), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ObjectDiagnostics_GetTotalObjectsCreated(&total), VANILLAPDF_ERROR_SUCCESS);

    // After reset, peak and total should equal active
    EXPECT_EQ(peak, active);
    EXPECT_EQ(total, active);
}

} /* utils */

namespace errors {

void CheckPrintableErrorText(error_type value, std::string_view expected) {
    size_type text_size = 0;

    // Get length of the text needed
    ASSERT_EQ(Errors_GetPrintableErrorTextLength(value, &text_size), VANILLAPDF_ERROR_SUCCESS);

    std::string error_text;
    error_text.resize(text_size);

    // Extract actual error text representation
    ASSERT_EQ(Errors_GetPrintableErrorText(value, error_text.data(), text_size), VANILLAPDF_ERROR_SUCCESS);

    // Compare the values
    EXPECT_STREQ(error_text.data(), expected.data());
}

TEST(Errors, CheckPrintableErrors) {

    // global error states
    CheckPrintableErrorText(VANILLAPDF_ERROR_SUCCESS, "VANILLAPDF_ERROR_SUCCESS");
    CheckPrintableErrorText(VANILLAPDF_ERROR_PARAMETER_VALUE, "VANILLAPDF_ERROR_PARAMETER_VALUE");
    CheckPrintableErrorText(VANILLAPDF_ERROR_NOT_SUPPORTED, "VANILLAPDF_ERROR_NOT_SUPPORTED");
    CheckPrintableErrorText(VANILLAPDF_ERROR_USER_CANCELLED, "VANILLAPDF_ERROR_USER_CANCELLED");
    CheckPrintableErrorText(VANILLAPDF_ERROR_DATA_CORRUPTION, "VANILLAPDF_ERROR_DATA_CORRUPTION");
    CheckPrintableErrorText(VANILLAPDF_ERROR_IO, "VANILLAPDF_ERROR_IO");
    CheckPrintableErrorText(VANILLAPDF_ERROR_CRYPTO, "VANILLAPDF_ERROR_CRYPTO");
    CheckPrintableErrorText(VANILLAPDF_ERROR_IMAGE_CODEC, "VANILLAPDF_ERROR_IMAGE_CODEC");
    CheckPrintableErrorText(VANILLAPDF_ERROR_INVALID_LICENSE, "VANILLAPDF_ERROR_INVALID_LICENSE");
    CheckPrintableErrorText(VANILLAPDF_ERROR_LICENSE_REQUIRED, "VANILLAPDF_ERROR_LICENSE_REQUIRED");
    CheckPrintableErrorText(VANILLAPDF_ERROR_INSUFFICIENT_SPACE, "VANILLAPDF_ERROR_INSUFFICIENT_SPACE");
    CheckPrintableErrorText(VANILLAPDF_ERROR_INVALID_OPERATION, "VANILLAPDF_ERROR_INVALID_OPERATION");
    CheckPrintableErrorText(VANILLAPDF_ERROR_OUT_OF_RANGE, "VANILLAPDF_ERROR_OUT_OF_RANGE");
    CheckPrintableErrorText(VANILLAPDF_ERROR_GENERAL, "VANILLAPDF_ERROR_GENERAL");

    // syntax errors
    CheckPrintableErrorText(VANILLAPDF_ERROR_CONVERSION, "VANILLAPDF_ERROR_CONVERSION");
    CheckPrintableErrorText(VANILLAPDF_ERROR_FILE_DISPOSED, "VANILLAPDF_ERROR_FILE_DISPOSED");
    CheckPrintableErrorText(VANILLAPDF_ERROR_FILE_NOT_INITIALIZED, "VANILLAPDF_ERROR_FILE_NOT_INITIALIZED");
    CheckPrintableErrorText(VANILLAPDF_ERROR_OBJECT_MISSING, "VANILLAPDF_ERROR_OBJECT_MISSING");
    CheckPrintableErrorText(VANILLAPDF_ERROR_PARSE_EXCEPTION, "VANILLAPDF_ERROR_PARSE_EXCEPTION");
    CheckPrintableErrorText(VANILLAPDF_ERROR_INVALID_PASSWORD, "VANILLAPDF_ERROR_INVALID_PASSWORD");
    CheckPrintableErrorText(VANILLAPDF_ERROR_DUPLICATE_KEY, "VANILLAPDF_ERROR_DUPLICATE_KEY");

    // semantic
    CheckPrintableErrorText(VANILLAPDF_ERROR_OPTIONAL_ENTRY_MISSING, "VANILLAPDF_ERROR_OPTIONAL_ENTRY_MISSING");
    CheckPrintableErrorText(VANILLAPDF_ERROR_SEMANTIC_CONTEXT, "VANILLAPDF_ERROR_SEMANTIC_CONTEXT");
}

} /* errors */
