#include "unittest.h"
#include "handle_guard.h"

namespace page_tree {

TEST(PageTree, FindPageIndexNull) {
    size_type result;
    EXPECT_EQ(PageTree_FindPageIndex(nullptr, nullptr, &result), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(PageTree, GetPageCountAndAccess) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    size_type page_count = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);

    // Get initial page count (Document_CreateFile creates 1 page)
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_GE(page_count, 1u);

    // Access first page
    PageObjectHandle* page = nullptr;
    ASSERT_EQ(PageTree_GetPage(page_tree, 1, &page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page, nullptr);

    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageTree, InsertAndRemovePage) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    size_type page_count = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);

    // Get initial page count
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    size_type initial_count = page_count;

    // Create a new page
    PageObjectHandle* new_page = nullptr;
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &new_page), VANILLAPDF_ERROR_SUCCESS);

    // Set media box
    RectangleHandle* media_box = nullptr;
    ASSERT_EQ(Rectangle_Create(&media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(new_page, media_box), VANILLAPDF_ERROR_SUCCESS);

    // Insert page at position 1
    ASSERT_EQ(PageTree_InsertPage(page_tree, 1, new_page), VANILLAPDF_ERROR_SUCCESS);

    // Verify count increased
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_count, initial_count + 1);

    // Remove the inserted page
    ASSERT_EQ(PageTree_RemovePage(page_tree, 1), VANILLAPDF_ERROR_SUCCESS);

    // Verify count restored
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_count, initial_count);

    // Cleanup
    ASSERT_EQ(Rectangle_Release(media_box), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(new_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageTree, InsertPageZeroIndexIsRejected) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    size_type page_count = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);

    PageObjectHandle* new_page = nullptr;
    ASSERT_EQ(PageObject_CreateFromDocument(doc, &new_page), VANILLAPDF_ERROR_SUCCESS);

    // Page indices are 1-based; index 0 must be rejected, not silently
    // reinterpreted as "insert at the front"
    EXPECT_EQ(PageTree_InsertPage(page_tree, 0, new_page), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(PageTree_RemovePage(page_tree, 0), VANILLAPDF_ERROR_OUT_OF_RANGE);

    // 1-based index 1 still works, including on the front of the tree
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    size_type initial_count = page_count;
    ASSERT_EQ(PageTree_InsertPage(page_tree, 1, new_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_count, initial_count + 1);

    // Past the last page is out of range, only one past the last page appends
    PageObjectHandle* beyond_page = nullptr;
    EXPECT_EQ(PageTree_GetPage(page_tree, page_count + 1, &beyond_page), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(PageTree_RemovePage(page_tree, page_count + 1), VANILLAPDF_ERROR_OUT_OF_RANGE);
    EXPECT_EQ(PageTree_InsertPage(page_tree, page_count + 2, new_page), VANILLAPDF_ERROR_OUT_OF_RANGE);

    // Cleanup
    ASSERT_EQ(PageObject_Release(new_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageTree, ToAndFromUnknown) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    IUnknownHandle* unknown = nullptr;
    PageTreeHandle* converted = nullptr;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);

    // Convert to unknown
    ASSERT_EQ(PageTree_ToUnknown(page_tree, &unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown, nullptr);

    // Convert back
    ASSERT_EQ(PageTree_FromUnknown(unknown, &converted), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(converted, nullptr);

    // Cleanup
    ASSERT_EQ(PageTree_Release(converted), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IUnknown_Release(unknown), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

TEST(PageTree, FindPageIndex) {
    FileHandle* file = nullptr;
    DocumentHandle* doc = nullptr;
    InputOutputStreamHandle* io_stream = nullptr;
    CatalogHandle* catalog = nullptr;
    PageTreeHandle* page_tree = nullptr;
    PageObjectHandle* page = nullptr;
    DictionaryObjectHandle* page_dict = nullptr;
    ObjectHandle* page_obj = nullptr;
    size_type found_index = 0;

    // Create in-memory document
    ASSERT_EQ(InputOutputStream_CreateFromMemory(&io_stream), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", &file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, &doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(doc, &catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, &page_tree), VANILLAPDF_ERROR_SUCCESS);

    // Get first page
    ASSERT_EQ(PageTree_GetPage(page_tree, 1, &page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page, nullptr);

    // Get base dictionary object
    ASSERT_EQ(PageObject_GetBaseObject(page, &page_dict), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page_dict, nullptr);

    // Convert to ObjectHandle
    ASSERT_EQ(DictionaryObject_ToObject(page_dict, &page_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(page_obj, nullptr);

    // Find page index
    ASSERT_EQ(PageTree_FindPageIndex(page_tree, page_obj, &found_index), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(found_index, 1u);

    // Cleanup
    ASSERT_EQ(Object_Release(page_obj), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Release(page_dict), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_Release(page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_Release(page_tree), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_Release(catalog), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Release(doc), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Release(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_Release(io_stream), VANILLAPDF_ERROR_SUCCESS);
}

static void GetPageObject(PageObjectHandle* page, HandleGuard<ObjectHandle, Object_Release>& result) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_ToObject(page_dictionary, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

// FindPageIndex answers from the page numbers built with the page cache, so
// they have to follow every change of the page tree.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/795
TEST(PageTree, FindPageIndexFollowsChanges) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageObjectHandle, PageObject_Release> first_page;
    HandleGuard<PageObjectHandle, PageObject_Release> second_page;
    HandleGuard<PageObjectHandle, PageObject_Release> third_page;
    HandleGuard<PageObjectHandle, PageObject_Release> detached_page;

    ASSERT_EQ(PageTree_GetPage(page_tree, 1, first_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(document, second_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(document, third_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(document, detached_page.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> first_object;
    HandleGuard<ObjectHandle, Object_Release> second_object;
    HandleGuard<ObjectHandle, Object_Release> third_object;
    HandleGuard<ObjectHandle, Object_Release> detached_object;

    GetPageObject(first_page, first_object);
    GetPageObject(second_page, second_object);
    GetPageObject(third_page, third_object);
    GetPageObject(detached_page, detached_object);

    // Build the page numbers before the tree changes
    size_type page_index = 0;
    ASSERT_EQ(PageTree_FindPageIndex(page_tree, first_object, &page_index), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_index, 1u);

    ASSERT_EQ(PageTree_AppendPage(page_tree, second_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(page_tree, third_page), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(PageTree_FindPageIndex(page_tree, second_object, &page_index), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_index, 2u);
    ASSERT_EQ(PageTree_FindPageIndex(page_tree, third_object, &page_index), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_index, 3u);

    // A page that is not in the tree has no index
    EXPECT_EQ(PageTree_FindPageIndex(page_tree, detached_object, &page_index), VANILLAPDF_ERROR_OBJECT_MISSING);

    // Removing the first page moves the others one place forward
    ASSERT_EQ(PageTree_RemovePage(page_tree, 1), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(PageTree_FindPageIndex(page_tree, first_object, &page_index), VANILLAPDF_ERROR_OBJECT_MISSING);
    ASSERT_EQ(PageTree_FindPageIndex(page_tree, second_object, &page_index), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_index, 1u);
    ASSERT_EQ(PageTree_FindPageIndex(page_tree, third_object, &page_index), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_index, 2u);
}

// Registers an object as a new indirect object within the file,
// which is a precondition for anything referenced by an indirect reference
static void RegisterIndirectObject(FileHandle* file, ObjectHandle* object) {
    HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> entry;
    ASSERT_EQ(File_AllocateNewEntry(file, entry.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefUsedEntry_SetReference(entry, object), VANILLAPDF_ERROR_SUCCESS);
}

static void CreateReference(ObjectHandle* object, HandleGuard<ObjectHandle, Object_Release>& result) {
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> reference;
    ASSERT_EQ(IndirectReferenceObject_Create(reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(reference, object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_ToObject(reference, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

static void GetReferencedDictionary(DictionaryObjectHandle* dictionary, const NameObjectHandle* key, HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& result) {
    HandleGuard<ObjectHandle, Object_Release> entry;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> reference;
    HandleGuard<ObjectHandle, Object_Release> referenced_object;

    ASSERT_EQ(DictionaryObject_Find(dictionary, key, entry.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(entry, reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(reference, referenced_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_FromObject(referenced_object, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

// A walk that fails on a cycle stores nothing. Pages collected before the
// cycle was found would otherwise stay in the cache, and the next walk would
// add them a second time.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/802
TEST(PageTree, FailedWalkLeavesNoPartialCache) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageObjectHandle, PageObject_Release> first_page;
    HandleGuard<PageObjectHandle, PageObject_Release> second_page;
    ASSERT_EQ(PageTree_GetPage(page_tree, 1, first_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(document, second_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(page_tree, second_page), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> first_page_dictionary;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> root_dictionary;
    HandleGuard<ObjectHandle, Object_Release> root_kids_object;
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> root_kids;
    ASSERT_EQ(PageObject_GetBaseObject(first_page, first_page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    GetReferencedDictionary(first_page_dictionary, NameConstant_Parent, root_dictionary);
    ASSERT_EQ(DictionaryObject_Find(root_dictionary, NameConstant_Kids, root_kids_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_FromObject(root_kids_object, root_kids.out()), VANILLAPDF_ERROR_SUCCESS);

    // A Pages node that lists itself in /Kids, appended after the two pages:
    // the walk collects both pages before it finds the cycle
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> cycle_node;
    HandleGuard<ObjectHandle, Object_Release> cycle_node_object;
    HandleGuard<ObjectHandle, Object_Release> cycle_node_reference;
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> cycle_node_kids;
    HandleGuard<ObjectHandle, Object_Release> cycle_node_kids_object;
    HandleGuard<NameObjectHandle, NameObject_Release> pages_type;
    HandleGuard<ObjectHandle, Object_Release> pages_type_object;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> cycle_node_count;
    HandleGuard<ObjectHandle, Object_Release> cycle_node_count_object;

    ASSERT_EQ(DictionaryObject_Create(cycle_node.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_ToObject(cycle_node, cycle_node_object.out()), VANILLAPDF_ERROR_SUCCESS);
    RegisterIndirectObject(file, cycle_node_object);
    CreateReference(cycle_node_object, cycle_node_reference);

    ASSERT_EQ(NameObject_CreateFromDecodedString("Pages", pages_type.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(pages_type, pages_type_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(0, cycle_node_count.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(cycle_node_count, cycle_node_count_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Create(cycle_node_kids.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(cycle_node_kids, cycle_node_reference), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_ToObject(cycle_node_kids, cycle_node_kids_object.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DictionaryObject_InsertConst(cycle_node, NameConstant_Type, pages_type_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_InsertConst(cycle_node, NameConstant_Kids, cycle_node_kids_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_InsertConst(cycle_node, NameConstant_Count, cycle_node_count_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(root_kids, cycle_node_reference), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<PageObjectHandle, PageObject_Release> failed_page;
    EXPECT_EQ(PageTree_GetPage(page_tree, 1, failed_page.out()), VANILLAPDF_ERROR_PARSE_EXCEPTION);

    // Without the cycle, the next walk finds the two pages, and only them
    size_type root_kids_size = 0;
    ASSERT_EQ(ArrayObject_GetSize(root_kids, &root_kids_size), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(root_kids_size, 3u);
    ASSERT_EQ(ArrayObject_Remove(root_kids, 2), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<ObjectHandle, Object_Release> second_object;
    GetPageObject(second_page, second_object);

    size_type page_index = 0;
    ASSERT_EQ(PageTree_FindPageIndex(page_tree, second_object, &page_index), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_index, 2u);

    HandleGuard<PageObjectHandle, PageObject_Release> third_page;
    EXPECT_EQ(PageTree_GetPage(page_tree, 3, third_page.out()), VANILLAPDF_ERROR_OUT_OF_RANGE);
}

} // namespace page_tree
