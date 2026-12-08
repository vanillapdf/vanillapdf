#include "unittest.h"
#include "handle_guard.h"

#include <string>
#include <string_view>

namespace date {

TEST(Date, CreateEmptyAndSetValues) {
    DateHandle* date = nullptr;
    integer_type year = 0;
    integer_type month = 0;
    integer_type day = 0;

    // Create empty date
    ASSERT_EQ(Date_CreateEmpty(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(date, nullptr);

    // Set values
    ASSERT_EQ(Date_SetYear(date, 2025), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetMonth(date, 6), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetDay(date, 15), VANILLAPDF_ERROR_SUCCESS);

    // Get and verify values
    ASSERT_EQ(Date_GetYear(date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2025);

    ASSERT_EQ(Date_GetMonth(date, &month), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(month, 6);

    ASSERT_EQ(Date_GetDay(date, &day), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(day, 15);

    // Cleanup
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Date, CreateCurrentAndModify) {
    DateHandle* date = nullptr;
    integer_type year = 0;
    integer_type month = 0;

    // Create current date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(date, nullptr);

    // Modify year
    ASSERT_EQ(Date_SetYear(date, 1999), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_GetYear(date, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 1999);

    // Modify month
    ASSERT_EQ(Date_SetMonth(date, 12), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_GetMonth(date, &month), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(month, 12);

    // Cleanup
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Date, SetAllTimeComponents) {
    DateHandle* date = nullptr;
    integer_type hour = 0;
    integer_type minute = 0;
    integer_type second = 0;

    // Create current date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);

    // Set time components
    ASSERT_EQ(Date_SetHour(date, 14), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetMinute(date, 30), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetSecond(date, 45), VANILLAPDF_ERROR_SUCCESS);

    // Get and verify
    ASSERT_EQ(Date_GetHour(date, &hour), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(hour, 14);

    ASSERT_EQ(Date_GetMinute(date, &minute), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(minute, 30);

    ASSERT_EQ(Date_GetSecond(date, &second), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(second, 45);

    // Cleanup
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Date, SetTimezoneAndOffsets) {
    DateHandle* date = nullptr;
    TimezoneType timezone = TimezoneType_Undefined;
    integer_type hour_offset = 0;
    integer_type minute_offset = 0;

    // Create current date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);

    // Set timezone to later (positive offset)
    ASSERT_EQ(Date_SetTimezone(date, TimezoneType_Later), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetHourOffset(date, 5), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetMinuteOffset(date, 30), VANILLAPDF_ERROR_SUCCESS);

    // Get and verify
    ASSERT_EQ(Date_GetTimezone(date, &timezone), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(timezone, TimezoneType_Later);

    ASSERT_EQ(Date_GetHourOffset(date, &hour_offset), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(hour_offset, 5);

    ASSERT_EQ(Date_GetMinuteOffset(date, &minute_offset), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(minute_offset, 30);

    // Cleanup
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Date, ToAndFromUnknown) {
    DateHandle* date = nullptr;
    IUnknownHandle* unknown = nullptr;
    DateHandle* converted = nullptr;
    integer_type year = 0;

    // Create and set date
    ASSERT_EQ(Date_CreateCurrent(&date), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_SetYear(date, 2020), VANILLAPDF_ERROR_SUCCESS);

    // Convert to unknown
    ASSERT_EQ(Date_ToUnknown(date, &unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown, nullptr);

    // Convert back
    ASSERT_EQ(Date_FromUnknown(unknown, &converted), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted, nullptr);

    // Verify year preserved
    ASSERT_EQ(Date_GetYear(converted, &year), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(year, 2020);

    // Cleanup
    ASSERT_EQ(Date_Release(converted), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IUnknown_Release(unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Date_Release(date), VANILLAPDF_ERROR_SUCCESS);
}

using DateSetter = error_type (CALLING_CONVENTION *)(DateHandle*, integer_type);
using DateGetter = error_type (CALLING_CONVENTION *)(DateHandle*, integer_type*);

struct DateComponentRangeCase {
    std::string_view name;
    DateSetter setter;
    DateGetter getter;
    integer_type lowest;
    integer_type highest;
};

class DateComponentRangeTest : public ::testing::TestWithParam<DateComponentRangeCase> {};

// A value outside of the allowed range of a component is rejected before it
// changes the date, so the date never holds a value it cannot write
TEST_P(DateComponentRangeTest, RejectsValueOutOfRange) {
    const auto& param = GetParam();

    HandleGuard<DateHandle, Date_Release> date;
    ASSERT_EQ(Date_CreateEmpty(date.out()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(param.setter(date, param.lowest), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(param.setter(date, param.highest), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(param.setter(date, param.lowest - 1), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(param.setter(date, param.highest + 1), VANILLAPDF_ERROR_OUT_OF_RANGE);

    integer_type value = 0;
    ASSERT_EQ(param.getter(date, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, param.highest);
}

INSTANTIATE_TEST_SUITE_P(
    Date,
    DateComponentRangeTest,
    ::testing::Values(
        DateComponentRangeCase{ "Month", Date_SetMonth, Date_GetMonth, 1, 12 },
        DateComponentRangeCase{ "Day", Date_SetDay, Date_GetDay, 1, 31 },
        DateComponentRangeCase{ "Hour", Date_SetHour, Date_GetHour, 0, 23 },
        DateComponentRangeCase{ "Minute", Date_SetMinute, Date_GetMinute, 0, 59 },
        DateComponentRangeCase{ "Second", Date_SetSecond, Date_GetSecond, 0, 59 },
        DateComponentRangeCase{ "HourOffset", Date_SetHourOffset, Date_GetHourOffset, 0, 23 },
        DateComponentRangeCase{ "MinuteOffset", Date_SetMinuteOffset, Date_GetMinuteOffset, 0, 59 }
    ),
    [](const ::testing::TestParamInfo<DateComponentRangeCase>& info) {
        return std::string(info.param.name);
    }
);

struct DocumentDateCase {
    std::string_view name;
    std::string modification_date;
};

class DocumentDateTest : public ::testing::TestWithParam<DocumentDateCase> {};

// A date read from a document comes from the document, not from the caller,
// so a date that is not valid is reported as a parse error. The annotation
// date getters report the error, the document information dictionary treats
// a date that is not valid as missing.
TEST_P(DocumentDateTest, RejectsInvalidDate) {
    const auto& param = GetParam();

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<TextAnnotationHandle, TextAnnotation_Release> text_annotation;
    HandleGuard<AnnotationHandle, Annotation_Release> annotation;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> annotation_dictionary;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_CreateFromDocument(document, text_annotation.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TextAnnotation_ToBaseAnnotation(text_annotation, annotation.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Annotation_GetBaseObject(annotation, annotation_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> date_string;
    HandleGuard<StringObjectHandle, StringObject_Release> date_string_base;
    HandleGuard<ObjectHandle, Object_Release> date_object;

    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString(param.modification_date.c_str(), date_string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(date_string, date_string_base.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_ToObject(date_string_base, date_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> modification_date_name;
    ASSERT_EQ(NameObject_CreateFromDecodedString("M", modification_date_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(annotation_dictionary, modification_date_name, date_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DateHandle, Date_Release> modification_date;
    EXPECT_EQ(TextAnnotation_GetModificationDate(text_annotation, modification_date.out()), VANILLAPDF_ERROR_PARSE_EXCEPTION);
}

INSTANTIATE_TEST_SUITE_P(
    Date,
    DocumentDateTest,
    ::testing::Values(
        // The format matches, but the month is out of range
        DocumentDateCase{ "MonthOutOfRange", "D:20251301000000Z" },

        // The string does not match the date format
        DocumentDateCase{ "NotADate", "not a date" }
    ),
    [](const ::testing::TestParamInfo<DocumentDateCase>& info) {
        return std::string(info.param.name);
    }
);

} // namespace date
