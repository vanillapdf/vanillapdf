#include "unittest.h"
#include "handle_guard.h"

namespace catalog {

TEST(Catalog, GetOpenActionNull) {
    ObjectHandle* obj = nullptr;
    EXPECT_EQ(Catalog_GetOpenAction(nullptr, &obj), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(Catalog, GetOpenActionFreshDocument) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);

    // Fresh document should not have OpenAction
    ObjectHandle* open_action = nullptr;
    EXPECT_EQ(Catalog_GetOpenAction(catalog, &open_action), VANILLAPDF_ERROR_OBJECT_MISSING);

    // Cleanup
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Catalog, ToAndFromUnknown) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    IUnknownHandle* unknown = nullptr;
    CatalogHandle* converted = nullptr;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);

    // Convert to unknown
    ASSERT_EQ(Catalog_ToUnknown(catalog, &unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown, nullptr);

    // Convert back
    ASSERT_EQ(Catalog_FromUnknown(unknown, &converted), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted, nullptr);

    // Cleanup
    ASSERT_EQ(Catalog_Release(converted), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IUnknown_Release(unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Catalog, GetOptionalEntriesFreshDocument) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);

    // Optional entries should return OBJECT_MISSING on fresh document
    PageLabelsHandle* labels = nullptr;
    EXPECT_EQ(Catalog_GetPageLabels(catalog, &labels), VANILLAPDF_ERROR_OBJECT_MISSING);

    PageLayout layout;
    EXPECT_EQ(Catalog_GetPageLayout(catalog, &layout), VANILLAPDF_ERROR_OBJECT_MISSING);

    PDFVersion version;
    EXPECT_EQ(Catalog_GetVersion(catalog, &version), VANILLAPDF_ERROR_OBJECT_MISSING);

    DeveloperExtensionsHandle* extensions = nullptr;
    EXPECT_EQ(Catalog_GetExtensions(catalog, &extensions), VANILLAPDF_ERROR_OBJECT_MISSING);

    ViewerPreferencesHandle* prefs = nullptr;
    EXPECT_EQ(Catalog_GetViewerPreferences(catalog, &prefs), VANILLAPDF_ERROR_OBJECT_MISSING);

    OutlineHandle* outlines = nullptr;
    EXPECT_EQ(Catalog_GetOutlines(catalog, &outlines), VANILLAPDF_ERROR_OBJECT_MISSING);

    NamedDestinationsHandle* dests = nullptr;
    EXPECT_EQ(Catalog_GetDestinations(catalog, &dests), VANILLAPDF_ERROR_OBJECT_MISSING);

    NameDictionaryHandle* names = nullptr;
    EXPECT_EQ(Catalog_GetNames(catalog, &names), VANILLAPDF_ERROR_OBJECT_MISSING);

    InteractiveFormHandle* form = nullptr;
    EXPECT_EQ(Catalog_GetAcroForm(catalog, &form), VANILLAPDF_ERROR_OBJECT_MISSING);

    // Cleanup
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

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

static void AppendInteger(ArrayObjectHandle* array, bigint_type value) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer_object;
    HandleGuard<ObjectHandle, Object_Release> base_object;

    ASSERT_EQ(IntegerObject_Create(integer_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_SetIntegerValue(integer_object, value), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer_object, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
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

static void CheckSubrange(PageRangeHandle* page_range, size_type at, bigint_type expected_first_page, bigint_type expected_last_page) {
    HandleGuard<PageSubRangeHandle, PageSubRange_Release> subrange;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> first_page;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> last_page;

    ASSERT_EQ(PageRange_GetSubrange(page_range, at, subrange.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageSubRange_GetFirstPage(subrange, first_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageSubRange_GetLastPage(subrange, last_page.out()), VANILLAPDF_ERROR_SUCCESS);

    bigint_type first_page_value = 0;
    bigint_type last_page_value = 0;
    ASSERT_EQ(IntegerObject_GetIntegerValue(first_page, &first_page_value), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_GetIntegerValue(last_page, &last_page_value), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(first_page_value, expected_first_page);
    EXPECT_EQ(last_page_value, expected_last_page);
}

// /PrintPageRange [1 2 5 7] holds the subranges 1-2 and 5-7. Every subrange
// takes two entries of the array, so the second subrange starts at entry 2.
TEST(Catalog, PrintPageRangeSubranges) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "catalog_test", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> page_range_array;
    ASSERT_EQ(ArrayObject_Create(page_range_array.out()), VANILLAPDF_ERROR_SUCCESS);
    AppendInteger(page_range_array, 1);
    AppendInteger(page_range_array, 2);
    AppendInteger(page_range_array, 5);
    AppendInteger(page_range_array, 7);

    HandleGuard<ObjectHandle, Object_Release> page_range_object;
    ASSERT_EQ(ArrayObject_ToObject(page_range_array, page_range_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> viewer_preferences_dictionary;
    ASSERT_EQ(DictionaryObject_Create(viewer_preferences_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertObject(viewer_preferences_dictionary, "PrintPageRange", page_range_object);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> catalog_dictionary;
    GetCatalogDictionary(file, catalog_dictionary);
    InsertDictionary(catalog_dictionary, "ViewerPreferences", viewer_preferences_dictionary);

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<ViewerPreferencesHandle, ViewerPreferences_Release> viewer_preferences;
    HandleGuard<PageRangeHandle, PageRange_Release> page_range;

    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetViewerPreferences(catalog, viewer_preferences.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ViewerPreferences_GetPrintPageRange(viewer_preferences, page_range.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type size = 0;
    ASSERT_EQ(PageRange_GetSize(page_range, &size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(size, 2u);

    CheckSubrange(page_range, 0, 1, 2);
    CheckSubrange(page_range, 1, 5, 7);

    // An index past the last subrange is outside of the page range
    HandleGuard<PageSubRangeHandle, PageSubRange_Release> missing_subrange;
    EXPECT_EQ(PageRange_GetSubrange(page_range, 2, missing_subrange.out()), VANILLAPDF_ERROR_OUT_OF_RANGE);
}

} // namespace catalog
