#include "unittest.h"
#include "handle_guard.h"
#include "test_document.h"

#include <limits>
#include <string>

namespace objects {

TEST(LiteralStringObject, ParenthesesIncluded) {

    // In the previous algorithm implementation there was incorrect logic for handling unescaped parentheses.
    // Let's double down on this, that they should be part of the result.

    // NOTE:
    // Currently the wrapping parentheses are not part of the input, thus the result is the same in this case.

    const char TEST_DATA[] = "(test)";

    string_type buffer_data = nullptr;
    size_type buffer_size = 0;

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string_ptr;

    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString(TEST_DATA, literal_string_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(literal_string_ptr.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_GetValue(literal_string_ptr, buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(buffer_ptr, &buffer_data, &buffer_size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_data, nullptr);

    // Verify the data and length returned by Buffer_GetData
    ASSERT_EQ(buffer_size, strlen(TEST_DATA));

    for (uint32_t i = 0; i < buffer_size; ++i) {
        EXPECT_EQ(buffer_data[i], TEST_DATA[i]);
    }
}

TEST(LiteralStringObject, UnbalancedParentheses) {

    const char TEST_DATA[] = "())";

    BufferHandle* buffer_ptr = nullptr;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string_ptr;

    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString(TEST_DATA, literal_string_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(literal_string_ptr.get(), nullptr);

    // Invalid content was provided and it should trigger and error
    EXPECT_NE(LiteralStringObject_GetValue(literal_string_ptr, &buffer_ptr), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(buffer_ptr, nullptr);
}

TEST(LiteralStringObject, OctalTwoDigitCompare) {

    // There was a bug in the application, which was expecting octal format to always include 3 digits.
    // To my understanding ddd means no 3 digits, no questions, however I might be wrong sometimes.

    // Quote from specs:
    // EXAMPLE 5 the literal
    // (\0053)
    // denotes a string containing two characters, \005 (Control - E) followed by the digit 3, whereas both
    // (\053)
    // and
    // (\53)
    // denote strings containing the single character \053, a plus sign(+)

    string_type buffer_data = nullptr;
    size_type buffer_size = 0;

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string_ptr;

    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString("\\53", literal_string_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(literal_string_ptr.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_GetValue(literal_string_ptr, buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(buffer_ptr, &buffer_data, &buffer_size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_data, nullptr);

    ASSERT_EQ(buffer_size, 1);
    EXPECT_EQ(buffer_data[0], 053);
}

TEST(LiteralStringObject, EscapeSequences) {

    const char TEST_DATA[] = "\\n\\r\\t\\b\\f\\(\\)\\\\";

    string_type buffer_data = nullptr;
    size_type buffer_size = 0;

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string_ptr;

    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString(TEST_DATA, literal_string_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(literal_string_ptr.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_GetValue(literal_string_ptr, buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(buffer_ptr, &buffer_data, &buffer_size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_data, nullptr);

    const char EXPECTED[] = { '\n', '\r', '\t', '\b', '\f', '(', ')', '\\' };

    ASSERT_EQ(buffer_size, sizeof(EXPECTED));
    for (uint32_t i = 0; i < buffer_size; ++i) {
        EXPECT_EQ(buffer_data[i], EXPECTED[i]);
    }
}

TEST(LiteralStringObject, BackslashEOL) {

    const char TEST_DATA[] = "ABC\\\nDEF";

    string_type buffer_data = nullptr;
    size_type buffer_size = 0;

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string_ptr;

    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString(TEST_DATA, literal_string_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(literal_string_ptr.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_GetValue(literal_string_ptr, buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(buffer_ptr, &buffer_data, &buffer_size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_data, nullptr);

    const char EXPECTED[] = "ABCDEF";

    ASSERT_EQ(buffer_size, strlen(EXPECTED));
    for (uint32_t i = 0; i < buffer_size; ++i) {
        EXPECT_EQ(buffer_data[i], EXPECTED[i]);
    }
}

TEST(HexadecimalStringObject, GetValue) {

    string_type buffer_data = nullptr;
    size_type buffer_size = 0;

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    HandleGuard<HexadecimalStringObjectHandle, HexadecimalStringObject_Release> hexadecimal_string_ptr;

    ASSERT_EQ(HexadecimalStringObject_CreateFromEncodedString("0027", hexadecimal_string_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(hexadecimal_string_ptr.get(), nullptr);

    ASSERT_EQ(HexadecimalStringObject_GetValue(hexadecimal_string_ptr, buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_ptr.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(buffer_ptr, &buffer_data, &buffer_size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(buffer_data, nullptr);

    ASSERT_EQ(buffer_size, 2);
    EXPECT_EQ(buffer_data[0], 0x00);
    EXPECT_EQ(buffer_data[1], 0x27);
}

TEST(HexadecimalStringObject, SetValue) {

    const char NEW_VALUE[] = { 0x00, 0x27 };

    string_type buffer_data = nullptr;
    size_type buffer_size = 0;

    HandleGuard<BufferHandle, Buffer_Release> buffer_ptr;
    HandleGuard<BufferHandle, Buffer_Release> buffer_check_ptr;
    HandleGuard<HexadecimalStringObjectHandle, HexadecimalStringObject_Release> hexadecimal_string_ptr;

    ASSERT_EQ(Buffer_Create(buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_SetData(buffer_ptr, NEW_VALUE, sizeof(NEW_VALUE)), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(HexadecimalStringObject_Create(hexadecimal_string_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HexadecimalStringObject_SetValue(hexadecimal_string_ptr, buffer_ptr), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HexadecimalStringObject_GetValue(hexadecimal_string_ptr, buffer_check_ptr.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_GetData(buffer_check_ptr, &buffer_data, &buffer_size), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(buffer_size, static_cast<decltype(buffer_size)>(2));
    EXPECT_EQ(buffer_data[0], 0x00);
    EXPECT_EQ(buffer_data[1], 0x27);
}

TEST(DictionaryObject, InsertOverwrite) {

    const char AUTHOR_NAME[] = "Vanilla.PDF Labs s.r.o.";
    const char NEW_AUTHOR_NAME[] = "Another Author";

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary_object;

    HandleGuard<ObjectHandle, Object_Release> author_base_object;
    HandleGuard<StringObjectHandle, StringObject_Release> author_string_object;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> author_literal_string_object;

    HandleGuard<ObjectHandle, Object_Release> new_author_base_object;
    HandleGuard<StringObjectHandle, StringObject_Release> new_author_string_object;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> new_author_literal_string_object;

    string_type check_string_data = NULL;
    size_type check_string_size = 0;

    ASSERT_EQ(DictionaryObject_Create(dictionary_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dictionary_object.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString(AUTHOR_NAME, author_literal_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(author_literal_string_object.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_ToStringObject(author_literal_string_object, author_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(author_string_object.get(), nullptr);

    ASSERT_EQ(StringObject_ToObject(author_string_object, author_base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(author_base_object.get(), nullptr);

    // Insert First, overwrite true
    ASSERT_EQ(DictionaryObject_InsertConst(dictionary_object, NameConstant_Author, author_base_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    // Create a new object with a different value
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString(NEW_AUTHOR_NAME, new_author_literal_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(new_author_literal_string_object.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_ToStringObject(new_author_literal_string_object, new_author_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(new_author_string_object.get(), nullptr);

    ASSERT_EQ(StringObject_ToObject(new_author_string_object, new_author_base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(new_author_base_object.get(), nullptr);

    // Insert Second, overwrite false, expect failure
    ASSERT_NE(DictionaryObject_InsertConst(dictionary_object, NameConstant_Author, new_author_base_object, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    // Verify dictionary still contains the original value
    {
        HandleGuard<ObjectHandle, Object_Release> check_base_object;
        HandleGuard<StringObjectHandle, StringObject_Release> check_string_object;
        HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> check_literal_string_object;
        HandleGuard<BufferHandle, Buffer_Release> check_string_buffer;

        ASSERT_EQ(DictionaryObject_Find(dictionary_object, NameConstant_Author, check_base_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_base_object.get(), nullptr);
        EXPECT_EQ(check_base_object.get(), author_base_object.get());

        ASSERT_EQ(StringObject_FromObject(check_base_object, check_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_string_object.get(), nullptr);

        ASSERT_EQ(LiteralStringObject_FromStringObject(check_string_object, check_literal_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_literal_string_object.get(), nullptr);

        ASSERT_EQ(LiteralStringObject_GetValue(check_literal_string_object, check_string_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_string_buffer.get(), nullptr);

        ASSERT_EQ(Buffer_GetData(check_string_buffer, &check_string_data, &check_string_size), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_string_data, nullptr);

        ASSERT_EQ(check_string_size, strlen(AUTHOR_NAME));
        for (uint32_t i = 0; i < check_string_size; ++i) {
            EXPECT_EQ(check_string_data[i], AUTHOR_NAME[i]);
        }
    }

    // Insert Second, overwrite true
    ASSERT_EQ(DictionaryObject_InsertConst(dictionary_object, NameConstant_Author, new_author_base_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    // Find the item in the dictionary and verify it was overwritten
    {
        HandleGuard<ObjectHandle, Object_Release> check_base_object;
        HandleGuard<StringObjectHandle, StringObject_Release> check_string_object;
        HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> check_literal_string_object;
        HandleGuard<BufferHandle, Buffer_Release> check_string_buffer;

        ASSERT_EQ(DictionaryObject_Find(dictionary_object, NameConstant_Author, check_base_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_base_object.get(), nullptr);
        EXPECT_EQ(check_base_object.get(), new_author_base_object.get());

        ASSERT_EQ(StringObject_FromObject(check_base_object, check_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_string_object.get(), nullptr);

        ASSERT_EQ(LiteralStringObject_FromStringObject(check_string_object, check_literal_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_literal_string_object.get(), nullptr);

        ASSERT_EQ(LiteralStringObject_GetValue(check_literal_string_object, check_string_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_string_buffer.get(), nullptr);

        ASSERT_EQ(Buffer_GetData(check_string_buffer, &check_string_data, &check_string_size), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(check_string_data, nullptr);

        ASSERT_EQ(check_string_size, strlen(NEW_AUTHOR_NAME));
        for (uint32_t i = 0; i < check_string_size; ++i) {
            EXPECT_EQ(check_string_data[i], NEW_AUTHOR_NAME[i]);
        }
    }
}

TEST(DictionaryObject, TryFind) {

    const char AUTHOR_NAME[] = "Vanilla.PDF Labs s.r.o.";

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary_object;

    HandleGuard<ObjectHandle, Object_Release> author_base_object;
    HandleGuard<StringObjectHandle, StringObject_Release> author_string_object;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> author_literal_string_object;

    boolean_type object_found = false;
    HandleGuard<ObjectHandle, Object_Release> found_object_reference;

    ASSERT_EQ(DictionaryObject_Create(dictionary_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dictionary_object.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString(AUTHOR_NAME, author_literal_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(author_literal_string_object.get(), nullptr);

    ASSERT_EQ(LiteralStringObject_ToStringObject(author_literal_string_object, author_string_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(author_string_object.get(), nullptr);

    ASSERT_EQ(StringObject_ToObject(author_string_object, author_base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(author_base_object.get(), nullptr);

    // Insert one element into the dictionary
    ASSERT_EQ(DictionaryObject_InsertConst(dictionary_object, NameConstant_Author, author_base_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    // TryFind should return success with results being filled within output variables
    ASSERT_EQ(DictionaryObject_TryFind(dictionary_object, NameConstant_Author, &object_found, found_object_reference.out()), VANILLAPDF_ERROR_SUCCESS);

    // Entries are present in the dictionary
    EXPECT_EQ(object_found, true);
    EXPECT_EQ(found_object_reference.get(), author_base_object.get());
}

TEST(DictionaryObject, TryFindMissing) {

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary_object;

    boolean_type object_found = false;
    ObjectHandle* found_object_reference = nullptr;

    ASSERT_EQ(DictionaryObject_Create(dictionary_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dictionary_object.get(), nullptr);

    // TryFind should return success, however the results should be empty
    ASSERT_EQ(DictionaryObject_TryFind(dictionary_object, NameConstant_Author, &object_found, &found_object_reference), VANILLAPDF_ERROR_SUCCESS);

    // Entries are not present in the dictionary
    EXPECT_EQ(object_found, false);
    EXPECT_EQ(found_object_reference, nullptr);
}

TEST(StreamObject, OnChangeEvent) {

    HandleGuard<StreamObjectHandle, StreamObject_Release> stream_object;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary_object;

    ASSERT_EQ(StreamObject_Create(stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(stream_object.get(), nullptr);

    ASSERT_EQ(DictionaryObject_Create(dictionary_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dictionary_object.get(), nullptr);

    ASSERT_EQ(StreamObject_SetHeader(stream_object, dictionary_object), VANILLAPDF_ERROR_SUCCESS);
}

TEST(DictionaryObject, InsertRejectsStream) {

    // A stream is always an indirect object and cannot be stored directly in a dictionary

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dictionary;
    ASSERT_EQ(DictionaryObject_Create(dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_EQ(NameObject_CreateFromEncodedString("Stream", key.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    ASSERT_EQ(StreamObject_Create(stream.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> stream_object;
    ASSERT_EQ(StreamObject_ToObject(stream, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(DictionaryObject_Insert(dictionary, key, stream_object, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(DictionaryObject_InsertConst(dictionary, key, stream_object, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_PARAMETER_VALUE);

    size_type size = 0;
    ASSERT_EQ(DictionaryObject_GetSize(dictionary, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 0u);
}

TEST(ArrayObject, InsertRejectsStream) {

    // A stream is always an indirect object and cannot be stored directly in an array

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> array;
    ASSERT_EQ(ArrayObject_Create(array.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    ASSERT_EQ(IntegerObject_Create(integer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> integer_object;
    ASSERT_EQ(IntegerObject_ToObject(integer, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(array, integer_object), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    ASSERT_EQ(StreamObject_Create(stream.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> stream_object;
    ASSERT_EQ(StreamObject_ToObject(stream, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(ArrayObject_Append(array, stream_object), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(ArrayObject_Insert(array, 0, stream_object), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(ArrayObject_SetValue(array, 0, stream_object), VANILLAPDF_ERROR_PARAMETER_VALUE);

    size_type size = 0;
    ASSERT_EQ(ArrayObject_GetSize(array, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 1u);
}

TEST(RealObject, SerializationPrecision) {
    HandleGuard<RealObjectHandle, RealObject_Release> real_object;
    HandleGuard<ObjectHandle, Object_Release> base_object;
    HandleGuard<BufferHandle, Buffer_Release> object_pdf_buffer;

    string_type object_pdf_data = nullptr;
    size_type object_pdf_size = 0;

    const real_type REAL_VALUE_DATA = 752.43f;
    const integer_type REAL_VALUE_DATA_PRECISION = 2;
    const char REAL_VALUE_STRING_CHECK[] = "752.43";

    ASSERT_EQ(RealObject_CreateFromData(REAL_VALUE_DATA, REAL_VALUE_DATA_PRECISION, real_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(real_object.get(), nullptr);

    ASSERT_EQ(RealObject_SetValue(real_object, REAL_VALUE_DATA), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_ToObject(real_object, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_object.get(), nullptr);

    ASSERT_EQ(Object_ToPdf(base_object, object_pdf_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(object_pdf_buffer.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(object_pdf_buffer, &object_pdf_data, &object_pdf_size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(object_pdf_data, nullptr);

    // Verify the data and length returned by Buffer_GetData
    ASSERT_EQ(object_pdf_size, strlen(REAL_VALUE_STRING_CHECK));

    for (uint32_t i = 0; i < object_pdf_size; ++i) {
        EXPECT_EQ(object_pdf_data[i], REAL_VALUE_STRING_CHECK[i]);
    }
}

// Wraps a real object in an integer object sharing the same numeric value,
// the same way bindings read a real number as an integer
static void CreateIntegerFromReal(real_type value, HandleGuard<IntegerObjectHandle, IntegerObject_Release>& result) {
    HandleGuard<RealObjectHandle, RealObject_Release> real_object;
    HandleGuard<ObjectHandle, Object_Release> base_object;

    ASSERT_EQ(RealObject_Create(real_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_SetValue(real_object, value), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_ToObject(real_object, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_FromObject(base_object, result.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(result.get(), nullptr);
}

static void ExpectIntegerValue(real_type value, bigint_type expected) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer_object;
    CreateIntegerFromReal(value, integer_object);

    bigint_type result = 0;
    EXPECT_EQ(IntegerObject_GetIntegerValue(integer_object, &result), VANILLAPDF_ERROR_SUCCESS) << "value " << value;
    EXPECT_EQ(result, expected) << "value " << value;
}

static void ExpectIntegerConversionError(real_type value) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer_object;
    CreateIntegerFromReal(value, integer_object);

    bigint_type result = 0;
    EXPECT_EQ(IntegerObject_GetIntegerValue(integer_object, &result), VANILLAPDF_ERROR_CONVERSION) << "value " << value;
}

static void ExpectUnsignedIntegerValue(real_type value, biguint_type expected) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer_object;
    CreateIntegerFromReal(value, integer_object);

    biguint_type result = 0;
    EXPECT_EQ(IntegerObject_GetUnsignedIntegerValue(integer_object, &result), VANILLAPDF_ERROR_SUCCESS) << "value " << value;
    EXPECT_EQ(result, expected) << "value " << value;
}

static void ExpectUnsignedIntegerConversionError(real_type value) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer_object;
    CreateIntegerFromReal(value, integer_object);

    biguint_type result = 0;
    EXPECT_EQ(IntegerObject_GetUnsignedIntegerValue(integer_object, &result), VANILLAPDF_ERROR_CONVERSION) << "value " << value;
}

// 2^63 and 2^64 are exact in a double
const real_type TWO_POW_63 = 9223372036854775808.0;
const real_type TWO_POW_64 = 18446744073709551616.0;

TEST(RealObject, ReadAsIntegerWholeNumber) {
    ExpectIntegerValue(100.0, 100);
    ExpectIntegerValue(-3.0, -3);
    ExpectIntegerValue(0.0, 0);
    ExpectIntegerValue(-0.0, 0);
    ExpectIntegerValue(-TWO_POW_63, std::numeric_limits<bigint_type>::lowest());
}

TEST(RealObject, ReadAsIntegerFraction) {
    ExpectIntegerConversionError(0.5);
    ExpectIntegerConversionError(-0.5);
    ExpectIntegerConversionError(400.7);
}

TEST(RealObject, ReadAsIntegerOutOfRange) {
    ExpectIntegerConversionError(TWO_POW_63);
    ExpectIntegerConversionError(TWO_POW_64);
    ExpectIntegerConversionError(-TWO_POW_64);
    ExpectIntegerConversionError(std::numeric_limits<real_type>::quiet_NaN());
    ExpectIntegerConversionError(std::numeric_limits<real_type>::infinity());
    ExpectIntegerConversionError(-std::numeric_limits<real_type>::infinity());
}

TEST(RealObject, ReadAsUnsignedInteger) {
    ExpectUnsignedIntegerValue(100.0, 100);
    ExpectUnsignedIntegerValue(0.0, 0);
    ExpectUnsignedIntegerValue(-0.0, 0);
    ExpectUnsignedIntegerValue(TWO_POW_63, 9223372036854775808ULL);

    ExpectUnsignedIntegerConversionError(0.5);
    ExpectUnsignedIntegerConversionError(-0.5);
    ExpectUnsignedIntegerConversionError(-1.0);
    ExpectUnsignedIntegerConversionError(TWO_POW_64);
    ExpectUnsignedIntegerConversionError(std::numeric_limits<real_type>::quiet_NaN());
    ExpectUnsignedIntegerConversionError(std::numeric_limits<real_type>::infinity());
}

// An unsigned value read as a signed integer: the largest signed value is in range
TEST(IntegerObject, ReadUnsignedAsSignedAtLimit) {
    const biguint_type signed_max = static_cast<biguint_type>(std::numeric_limits<bigint_type>::max());

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> at_limit;
    ASSERT_EQ(IntegerObject_CreateFromUnsignedIntegerValue(signed_max, at_limit.out()), VANILLAPDF_ERROR_SUCCESS);

    bigint_type result = 0;
    EXPECT_EQ(IntegerObject_GetIntegerValue(at_limit, &result), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(result, std::numeric_limits<bigint_type>::max());

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> above_limit;
    ASSERT_EQ(IntegerObject_CreateFromUnsignedIntegerValue(signed_max + 1, above_limit.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(IntegerObject_GetIntegerValue(above_limit, &result), VANILLAPDF_ERROR_CONVERSION);
}

TEST(IntegerObject, ReadAsReal) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer_object;
    HandleGuard<ObjectHandle, Object_Release> base_object;
    HandleGuard<RealObjectHandle, RealObject_Release> real_object;

    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(-42, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer_object, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_FromObject(base_object, real_object.out()), VANILLAPDF_ERROR_SUCCESS);

    real_type result = 0;
    EXPECT_EQ(RealObject_GetValue(real_object, &result), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(result, -42.0);
}

TEST(NameObject, CreateRelease) {
    HandleGuard<NameObjectHandle, NameObject_Release> name_ptr;

    ASSERT_EQ(NameObject_Create(name_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_ptr.get(), nullptr);
}

TEST(NameObject, NullCheck) {
    EXPECT_EQ(NameObject_Create(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(NameObject_Release(nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

struct EncodedNameCase {
    std::string_view name;  // Test case name for display
    std::string_view encoded;
    std::string_view expected_decoded;
};

class NameObjectParamTest : public ::testing::TestWithParam<EncodedNameCase> {};

TEST_P(NameObjectParamTest, CreateFromEncodedString) {

    const auto& param = GetParam();

    HandleGuard<NameObjectHandle, NameObject_Release> name_ptr;
    HandleGuard<BufferHandle, Buffer_Release> decoded_buffer_ptr;

    string_type decoded_buffer_data = nullptr;
    size_type decoded_buffer_size = 0;

    ASSERT_EQ(NameObject_CreateFromEncodedString(param.encoded.data(), name_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_ptr.get(), nullptr);

    ASSERT_EQ(NameObject_GetValue(name_ptr, decoded_buffer_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(decoded_buffer_ptr.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(decoded_buffer_ptr, &decoded_buffer_data, &decoded_buffer_size), VANILLAPDF_ERROR_SUCCESS);

    // Verify the data and length returned by Buffer_GetData
    ASSERT_EQ(decoded_buffer_size, param.expected_decoded.size());

    for (uint32_t i = 0; i < decoded_buffer_size; ++i) {
        EXPECT_EQ(decoded_buffer_data[i], param.expected_decoded[i]);
    }
}

INSTANTIATE_TEST_SUITE_P(
    EncodedNames,
    NameObjectParamTest,
    ::testing::Values(
        EncodedNameCase{ "Empty", "", "" },
        EncodedNameCase{ "Simple", "Hello", "Hello" },
        EncodedNameCase{ "HexSequence", "#01#02#03#FA#FB#FC#FD#FE#FF", "\x01\x02\x03\xFA\xFB\xFC\xFD\xFE\xFF" },
        EncodedNameCase{ "Space", "#20", " " },
        EncodedNameCase{ "ABC", "#41#42#43", "ABC" },
        EncodedNameCase{ "LowAndFF", "#01#FF", "\x01\xFF" },
        EncodedNameCase{ "MixedEncoding", "Test#20Name", "Test Name" },
        EncodedNameCase{ "EscapedHashes", "Name#23With#23Hashes", "Name#With#Hashes" }
    ),
    [](const ::testing::TestParamInfo<EncodedNameCase>& info) {
        return std::string(info.param.name);
    }
);

TEST(NameObject, ToPdfEncoding) {

    const char DECODED[] = "A#B C\nD";
    const char EXPECTED_PDF[] = "/A#23B#20C#0AD";

    HandleGuard<BufferHandle, Buffer_Release> pdf_buffer;
    HandleGuard<NameObjectHandle, NameObject_Release> name_ptr;
    HandleGuard<ObjectHandle, Object_Release> base_object;

    string_type pdf_data = nullptr;
    size_type pdf_size = 0;

    ASSERT_EQ(NameObject_CreateFromDecodedString(DECODED, name_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_ptr.get(), nullptr);

    ASSERT_EQ(NameObject_ToObject(name_ptr, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(base_object.get(), nullptr);

    ASSERT_EQ(Object_ToPdf(base_object, pdf_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pdf_buffer.get(), nullptr);

    ASSERT_EQ(Buffer_GetData(pdf_buffer, &pdf_data, &pdf_size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(pdf_data, nullptr);

    ASSERT_EQ(pdf_size, strlen(EXPECTED_PDF));
    for (uint32_t i = 0; i < pdf_size; ++i) {
        EXPECT_EQ(pdf_data[i], EXPECTED_PDF[i]);
    }
}

TEST(NameObject, InvalidEncodedInput) {

    NameObjectHandle* name_ptr = nullptr;

    EXPECT_NE(NameObject_CreateFromEncodedString("Invalid Name", &name_ptr), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(name_ptr, nullptr);

    EXPECT_NE(NameObject_CreateFromEncodedString("#0", &name_ptr), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(name_ptr, nullptr);
}

TEST(NameObject, CreateFromEncodedNulRejected) {

    NameObjectHandle* name_ptr = nullptr;

    EXPECT_EQ(NameObject_CreateFromEncodedString("A#00B", &name_ptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(name_ptr, nullptr);

    EXPECT_EQ(NameObject_CreateFromEncodedString("#00", &name_ptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(name_ptr, nullptr);
}

TEST(NameObject, SetValueNulRejected) {

    const char ORIGINAL[] = "Original";
    const char NUL_VALUE[] = { 'A', '\0', 'B' };

    HandleGuard<NameObjectHandle, NameObject_Release> name_ptr;
    HandleGuard<BufferHandle, Buffer_Release> nul_buffer;
    HandleGuard<BufferHandle, Buffer_Release> value_buffer;

    string_type value_data = nullptr;
    size_type value_size = 0;

    ASSERT_EQ(NameObject_CreateFromDecodedString(ORIGINAL, name_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(NUL_VALUE, sizeof(NUL_VALUE), nul_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(NameObject_SetValue(name_ptr, nul_buffer), VANILLAPDF_ERROR_PARAMETER_VALUE);

    // The name keeps its previous value
    ASSERT_EQ(NameObject_GetValue(name_ptr, value_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_GetData(value_buffer, &value_data, &value_size), VANILLAPDF_ERROR_SUCCESS);

    auto value_view = std::string_view(value_data, value_size);
    EXPECT_EQ(value_view, ORIGINAL);
}

TEST(NameObject, LongNameAccepted) {

    // Longer than the 127 byte guidance of PDF 1.7 Annex C, which is not a syntax limit
    const std::string LONG_NAME(200, 'N');

    HandleGuard<NameObjectHandle, NameObject_Release> encoded_name;
    HandleGuard<NameObjectHandle, NameObject_Release> set_name;
    HandleGuard<BufferHandle, Buffer_Release> long_buffer;
    HandleGuard<BufferHandle, Buffer_Release> value_buffer;

    string_type value_data = nullptr;
    size_type value_size = 0;

    ASSERT_EQ(NameObject_CreateFromEncodedString(LONG_NAME.c_str(), encoded_name.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(NameObject_Create(set_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(LONG_NAME.data(), LONG_NAME.size(), long_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_SetValue(set_name, long_buffer), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(NameObject_GetValue(set_name, value_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_GetData(value_buffer, &value_data, &value_size), VANILLAPDF_ERROR_SUCCESS);

    auto value_view = std::string_view(value_data, value_size);
    EXPECT_EQ(value_view, LONG_NAME);

    boolean_type equal = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(NameObject_Equals(encoded_name, set_name, &equal), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(equal, VANILLAPDF_RV_TRUE);
}

namespace {

// Parses a content stream with a single Tf operation and returns its font name.
// The content parser reads names the same way as the document parser.
void ParseTextFontName(const std::string& content, HandleGuard<NameObjectHandle, NameObject_Release>& font_name) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<BufferHandle, Buffer_Release> buffer;
    HandleGuard<InputStreamHandle, InputStream_Release> stream;
    HandleGuard<ContentParserHandle, ContentParser_Release> parser;
    HandleGuard<ContentInstructionCollectionHandle, ContentInstructionCollection_Release> instructions;
    HandleGuard<ContentInstructionHandle, ContentInstruction_Release> instruction;
    HandleGuard<ContentOperationHandle, ContentOperation_Release> operation;
    HandleGuard<ContentOperationTextFontHandle, ContentOperationTextFont_Release> text_font;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io, "name_test", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(content.data(), content.size(), buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputStream_CreateFromBuffer(buffer, stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ContentParser_Create(file, stream, parser.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ContentParser_ReadInstructionCollection(parser, instructions.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type count = 0;
    ASSERT_EQ(ContentInstructionCollection_GetSize(instructions, &count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(count, 1u);

    ASSERT_EQ(ContentInstructionCollection_At(instructions, 0, instruction.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ContentOperation_FromInstruction(instruction, operation.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ContentOperationTextFont_FromContentOperation(operation, text_font.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ContentOperationTextFont_GetName(text_font, font_name.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Returns the bytes of the name value, including any NUL byte
void GetNameBytes(NameObjectHandle* name, std::string& result) {
    HandleGuard<BufferHandle, Buffer_Release> value_buffer;

    string_type value_data = nullptr;
    size_type value_size = 0;

    ASSERT_EQ(NameObject_GetValue(name, value_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_GetData(value_buffer, &value_data, &value_size), VANILLAPDF_ERROR_SUCCESS);

    result.assign(value_data, value_size);
}

} // namespace

// Damaged documents contain names with the #00 escape. The parser keeps reading them,
// even though the C API rejects a NUL byte in a new name.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/783
TEST(NameObject, ParsedNulAccepted) {
    const std::string EXPECTED_VALUE("F\0", 2);

    HandleGuard<NameObjectHandle, NameObject_Release> font_name;
    ParseTextFontName("/F#00 12 Tf", font_name);
    ASSERT_FALSE(HasFatalFailure());

    std::string font_name_value;
    GetNameBytes(font_name, font_name_value);
    EXPECT_EQ(font_name_value, EXPECTED_VALUE);
}

// A full save clones every object of the document. The clone of a parsed name
// with a NUL byte must not fail the check of SetValue, so the document can be saved.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/783
TEST(NameObject, ParsedNulSurvivesFullSave) {
    const char ENTRY_KEY[] = "VanillaTest";
    const std::string EXPECTED_VALUE("F\0", 2);

    HandleGuard<NameObjectHandle, NameObject_Release> font_name;
    ParseTextFontName("/F#00 12 Tf", font_name);
    ASSERT_FALSE(HasFatalFailure());

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> source_page;
    HandleGuard<NameObjectHandle, NameObject_Release> entry_key;
    HandleGuard<ObjectHandle, Object_Release> font_name_object;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    test_document::GetLastPageDictionary(source_document, source_page);
    ASSERT_FALSE(HasFatalFailure());

    ASSERT_EQ(NameObject_CreateFromEncodedString(ENTRY_KEY, entry_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(font_name, font_name_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(source_page, entry_key, font_name_object, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    HandleGuard<FileHandle, File_Release> saved_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_stream, "saved.pdf", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(source_document, saved_file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened_document;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> reopened_page;
    HandleGuard<ObjectHandle, Object_Release> reopened_value_object;
    HandleGuard<NameObjectHandle, NameObject_Release> reopened_value;

    test_document::OpenDocument(saved_stream, "reopened.pdf", reopened_file, reopened_document);
    ASSERT_FALSE(HasFatalFailure());

    test_document::GetLastPageDictionary(reopened_document, reopened_page);
    ASSERT_FALSE(HasFatalFailure());

    ASSERT_EQ(DictionaryObject_Find(reopened_page, entry_key, reopened_value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_FromObject(reopened_value_object, reopened_value.out()), VANILLAPDF_ERROR_SUCCESS);

    std::string reopened_value_bytes;
    GetNameBytes(reopened_value, reopened_value_bytes);
    EXPECT_EQ(reopened_value_bytes, EXPECTED_VALUE);
}

TEST(NameObject, Equals) {

    HandleGuard<NameObjectHandle, NameObject_Release> first_ptr;
    HandleGuard<NameObjectHandle, NameObject_Release> second_ptr;
    boolean_type are_equal = VANILLAPDF_RV_FALSE;

    ASSERT_EQ(NameObject_CreateFromDecodedString("Name", first_ptr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromDecodedString("Name", second_ptr.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(NameObject_Equals(first_ptr, second_ptr, &are_equal), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(are_equal, VANILLAPDF_RV_TRUE);

    ASSERT_EQ(NameObject_CreateFromDecodedString("Other", second_ptr.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(NameObject_Equals(first_ptr, second_ptr, &are_equal), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(are_equal, VANILLAPDF_RV_FALSE);
}

// ---- Issue #301: Hash stale after child mutation ----

TEST(DictionaryObject, HashUpdatesAfterChildMutation) {

    // Regression test for issue #301:
    // After a child integer value is mutated in-place the dictionary hash must change.

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dict;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> int_obj;
    HandleGuard<ObjectHandle, Object_Release> int_base_obj;
    HandleGuard<ObjectHandle, Object_Release> dict_base_obj;

    ASSERT_EQ(DictionaryObject_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(42, int_obj.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(int_obj, int_base_obj.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_InsertConst(dict, NameConstant_Type, int_base_obj, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DictionaryObject_ToObject(dict, dict_base_obj.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type hash_before = 0;
    ASSERT_EQ(Object_Hash(dict_base_obj, &hash_before), VANILLAPDF_ERROR_SUCCESS);

    // Mutate the child value without touching the dictionary structure
    ASSERT_EQ(IntegerObject_SetIntegerValue(int_obj, 99), VANILLAPDF_ERROR_SUCCESS);

    size_type hash_after = 0;
    ASSERT_EQ(Object_Hash(dict_base_obj, &hash_after), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_NE(hash_before, hash_after);
}

TEST(ArrayObject, HashUpdatesAfterChildMutation) {

    // Regression test for issue #301:
    // After a child integer value is mutated in-place the array hash must change.

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> arr;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> int_obj;
    HandleGuard<ObjectHandle, Object_Release> int_base_obj;
    HandleGuard<ObjectHandle, Object_Release> arr_base_obj;

    ASSERT_EQ(ArrayObject_Create(arr.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(42, int_obj.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(int_obj, int_base_obj.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(arr, int_base_obj), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(ArrayObject_ToObject(arr, arr_base_obj.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type hash_before = 0;
    ASSERT_EQ(Object_Hash(arr_base_obj, &hash_before), VANILLAPDF_ERROR_SUCCESS);

    // Mutate the child value without touching the array structure
    ASSERT_EQ(IntegerObject_SetIntegerValue(int_obj, 99), VANILLAPDF_ERROR_SUCCESS);

    size_type hash_after = 0;
    ASSERT_EQ(Object_Hash(arr_base_obj, &hash_after), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_NE(hash_before, hash_after);
}

TEST(IndirectReferenceObject, HashUpdatesAfterNumberChange) {

    // Regression test for issue #301:
    // After the referenced object number changes the hash must change.

    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> ref_obj;
    HandleGuard<ObjectHandle, Object_Release> ref_base_obj;

    ASSERT_EQ(IndirectReferenceObject_Create(ref_obj.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetObjectNumber(ref_obj, 10), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetGenerationNumber(ref_obj, 0), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(IndirectReferenceObject_ToObject(ref_obj, ref_base_obj.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type hash_before = 0;
    ASSERT_EQ(Object_Hash(ref_base_obj, &hash_before), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(IndirectReferenceObject_SetObjectNumber(ref_obj, 20), VANILLAPDF_ERROR_SUCCESS);

    size_type hash_after = 0;
    ASSERT_EQ(Object_Hash(ref_base_obj, &hash_after), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_NE(hash_before, hash_after);
}

TEST(ArrayObject, IndexOutOfRange) {
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> array;
    ASSERT_EQ(ArrayObject_Create(array.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    ASSERT_EQ(IntegerObject_Create(integer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> value;
    ASSERT_EQ(IntegerObject_ToObject(integer, value.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(array, value), VANILLAPDF_ERROR_SUCCESS);

    // Reading, writing and removing at the size, and inserting one past the size, are outside of the array
    HandleGuard<ObjectHandle, Object_Release> beyond;
    EXPECT_EQ(ArrayObject_GetValue(array, 1, beyond.out()), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(ArrayObject_SetValue(array, 1, value), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(ArrayObject_Remove(array, 1), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(ArrayObject_Insert(array, 2, value), VANILLAPDF_ERROR_OUT_OF_RANGE);

    size_type size = 0;
    ASSERT_EQ(ArrayObject_GetSize(array, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(size, 1u);
}

} /* objects */
