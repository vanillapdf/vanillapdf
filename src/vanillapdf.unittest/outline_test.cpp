#include "unittest.h"
#include "handle_guard.h"

namespace outline {

static void InsertObject(DictionaryObjectHandle* dictionary, string_type key, ObjectHandle* value) {
    HandleGuard<NameObjectHandle, NameObject_Release> key_name;
    ASSERT_EQ(NameObject_CreateFromDecodedString(key, key_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(dictionary, key_name, value, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

static void InsertDictionary(DictionaryObjectHandle* dictionary, string_type key, DictionaryObjectHandle* value) {
    HandleGuard<ObjectHandle, Object_Release> value_object;
    ASSERT_EQ(DictionaryObject_ToObject(value, value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertObject(dictionary, key, value_object);
}

static void AppendReal(ArrayObjectHandle* array, real_type value) {
    HandleGuard<RealObjectHandle, RealObject_Release> real_object;
    HandleGuard<ObjectHandle, Object_Release> base_object;

    ASSERT_EQ(RealObject_Create(real_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_SetValue(real_object, value), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_ToObject(real_object, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(array, base_object), VANILLAPDF_ERROR_SUCCESS);
}

// Finds the catalog dictionary through the /Root entry of the trailer
static void GetCatalogDictionary(FileHandle* file, HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& result) {
    HandleGuard<XrefChainHandle, XrefChain_Release> xref_chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> xref_iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    HandleGuard<NameObjectHandle, NameObject_Release> root_name;
    HandleGuard<ObjectHandle, Object_Release> root_object;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> root_reference;
    HandleGuard<ObjectHandle, Object_Release> catalog_object;

    ASSERT_EQ(File_XrefChain(file, xref_chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(xref_chain, xref_iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(xref_iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(NameObject_CreateFromDecodedString("Root", root_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(trailer, root_name, root_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(root_object, root_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(root_reference, catalog_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_FromObject(catalog_object, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Creates an in-memory document with an outline of one item, colored [1 0.5 0]
class OutlineItemColorTest : public ::testing::Test {
protected:
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<OutlineItemColorHandle, OutlineItemColor_Release> color;

    void SetUp() override {
        ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(io_stream, "outline_test", file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ArrayObjectHandle, ArrayObject_Release> color_array;
        ASSERT_EQ(ArrayObject_Create(color_array.out()), VANILLAPDF_ERROR_SUCCESS);
        AppendReal(color_array, 1.0);
        AppendReal(color_array, 0.5);
        AppendReal(color_array, 0.0);

        HandleGuard<ObjectHandle, Object_Release> color_object;
        ASSERT_EQ(ArrayObject_ToObject(color_array, color_object.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> outline_item_dictionary;
        ASSERT_EQ(DictionaryObject_Create(outline_item_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
        InsertObject(outline_item_dictionary, "C", color_object);

        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> outline_dictionary;
        ASSERT_EQ(DictionaryObject_Create(outline_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
        InsertDictionary(outline_dictionary, "First", outline_item_dictionary);
        InsertDictionary(outline_dictionary, "Last", outline_item_dictionary);

        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> catalog_dictionary;
        GetCatalogDictionary(file, catalog_dictionary);
        InsertDictionary(catalog_dictionary, "Outlines", outline_dictionary);

        HandleGuard<CatalogHandle, Catalog_Release> catalog;
        HandleGuard<OutlineHandle, Outline_Release> outline;
        HandleGuard<OutlineItemHandle, OutlineItem_Release> outline_item;

        ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Catalog_GetOutlines(catalog, outline.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Outline_GetFirst(outline, outline_item.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(OutlineItem_GetColor(outline_item, color.out()), VANILLAPDF_ERROR_SUCCESS);
    }
};

TEST_F(OutlineItemColorTest, GetValue) {
    real_type red = -1;
    real_type green = -1;
    real_type blue = -1;

    ASSERT_EQ(OutlineItemColor_GetRedValue(color, &red), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(OutlineItemColor_GetGreenValue(color, &green), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(OutlineItemColor_GetBlueValue(color, &blue), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(red, 1.0);
    EXPECT_EQ(green, 0.5);
    EXPECT_EQ(blue, 0.0);
}

TEST_F(OutlineItemColorTest, SetValue) {
    ASSERT_EQ(OutlineItemColor_SetRedValue(color, 0.25), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(OutlineItemColor_SetGreenValue(color, 0.0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(OutlineItemColor_SetBlueValue(color, 0.75), VANILLAPDF_ERROR_SUCCESS);

    real_type red = -1;
    real_type green = -1;
    real_type blue = -1;

    ASSERT_EQ(OutlineItemColor_GetRedValue(color, &red), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(OutlineItemColor_GetGreenValue(color, &green), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(OutlineItemColor_GetBlueValue(color, &blue), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(red, 0.25);
    EXPECT_EQ(green, 0.0);
    EXPECT_EQ(blue, 0.75);
}

TEST(OutlineItemColor, NullCheck) {
    real_type value = 0;

    EXPECT_EQ(OutlineItemColor_GetRedValue(nullptr, &value), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(OutlineItemColor_GetGreenValue(nullptr, &value), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(OutlineItemColor_GetBlueValue(nullptr, &value), VANILLAPDF_ERROR_PARAMETER_VALUE);

    EXPECT_EQ(OutlineItemColor_SetRedValue(nullptr, 0.5), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(OutlineItemColor_SetGreenValue(nullptr, 0.5), VANILLAPDF_ERROR_PARAMETER_VALUE);
    EXPECT_EQ(OutlineItemColor_SetBlueValue(nullptr, 0.5), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

} // outline
