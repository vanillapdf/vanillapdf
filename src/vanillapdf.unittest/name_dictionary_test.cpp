#include <gtest/gtest.h>

#include <vanillapdf/c_vanillapdf_api.h>

#include "test_data.h"
#include "handle_guard.h"

#include <vector>

// Test fixture for tests that require a document context with indirect objects
// Creates a document programmatically with an indirect page - no disk files needed
class DestinationNameTreeWithDocument : public ::testing::Test {
protected:
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<PageObjectHandle, PageObject_Release> page;

    void SetUp() override {
        // Create in-memory stream for the document
        ASSERT_EQ(InputOutputStream_CreateFromMemory(stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(stream.get(), nullptr);

        // Create file on the stream
        ASSERT_EQ(File_CreateStream(stream, "test_doc.pdf", file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(file.get(), nullptr);

        // Create new document (this is an empty document)
        ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(document.get(), nullptr);

        // Create a page from the document - this creates an INDIRECT page object
        ASSERT_EQ(PageObject_CreateFromDocument(document, page.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(page.get(), nullptr);

        // Add the page to the document's page tree
        HandleGuard<CatalogHandle, Catalog_Release> catalog;
        ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(catalog.get(), nullptr);

        HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
        ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(page_tree.get(), nullptr);

        // Note: PageTree_InsertPage(tree, 0, page) is broken - see issue #226
        // Use AppendPage as workaround
        ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);
    }

    // Helper to create a Fit destination with an indirect array
    // The array must be made indirect for NameTree::Insert to work
    // Note: arr ownership is transferred to caller via out_array, so it stays as raw pointer
    void CreateFitDestinationWithPage(DestinationHandle** result, ArrayObjectHandle** out_array) {
        ArrayObjectHandle* arr = nullptr;
        ASSERT_EQ(ArrayObject_Create(&arr), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(arr, nullptr);

        // Add page number (0) as IntegerObject
        HandleGuard<IntegerObjectHandle, IntegerObject_Release> page_num;
        ASSERT_EQ(IntegerObject_CreateFromIntegerValue(0, page_num.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(page_num.get(), nullptr);
        HandleGuard<ObjectHandle, Object_Release> page_obj;
        ASSERT_EQ(IntegerObject_ToObject(page_num, page_obj.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(page_obj.get(), nullptr);
        ASSERT_EQ(ArrayObject_Append(arr, page_obj), VANILLAPDF_ERROR_SUCCESS);

        // Add /Fit name
        HandleGuard<NameObjectHandle, NameObject_Release> fit_name;
        ASSERT_EQ(NameObject_CreateFromDecodedString("Fit", fit_name.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(fit_name.get(), nullptr);
        HandleGuard<ObjectHandle, Object_Release> fit_obj;
        ASSERT_EQ(NameObject_ToObject(fit_name, fit_obj.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(fit_obj.get(), nullptr);
        ASSERT_EQ(ArrayObject_Append(arr, fit_obj), VANILLAPDF_ERROR_SUCCESS);

        // Make the array indirect by allocating an xref entry
        HandleGuard<ObjectHandle, Object_Release> arr_obj;
        ASSERT_EQ(ArrayObject_ToObject(arr, arr_obj.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(arr_obj.get(), nullptr);

        HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> xref_entry;
        ASSERT_EQ(File_AllocateNewEntry(file, xref_entry.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(xref_entry.get(), nullptr);
        ASSERT_EQ(XrefUsedEntry_SetReference(xref_entry, arr_obj), VANILLAPDF_ERROR_SUCCESS);

        // Create destination from array (now indirect)
        ASSERT_EQ(Destination_CreateFromArray(arr, result), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(*result, nullptr);
        *out_array = arr;
    }
};

// Test creating and releasing NameDictionary
TEST(NameDictionary, CreateAndRelease) {
    HandleGuard<NameDictionaryHandle, NameDictionary_Release> dict;
    ASSERT_EQ(NameDictionary_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dict.get(), nullptr);
}

// Test ContainsDestinations on empty NameDictionary
TEST(NameDictionary, ContainsDestinations_Empty) {
    HandleGuard<NameDictionaryHandle, NameDictionary_Release> dict;
    ASSERT_EQ(NameDictionary_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type contains = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(NameDictionary_ContainsDestinations(dict, &contains), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(contains, VANILLAPDF_RV_FALSE);
}

// Test GetDestinations returns OBJECT_MISSING on empty NameDictionary
TEST(NameDictionary, GetDestinations_Empty) {
    HandleGuard<NameDictionaryHandle, NameDictionary_Release> dict;
    ASSERT_EQ(NameDictionary_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);

    DestinationNameTreeHandle* tree = nullptr;
    ASSERT_EQ(NameDictionary_GetDestinations(dict, &tree), VANILLAPDF_ERROR_OBJECT_MISSING);
}

// Test ToUnknown and FromUnknown
TEST(NameDictionary, ToAndFromUnknown) {
    HandleGuard<NameDictionaryHandle, NameDictionary_Release> dict;
    ASSERT_EQ(NameDictionary_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<IUnknownHandle, IUnknown_Release> unknown;
    ASSERT_EQ(NameDictionary_ToUnknown(dict, unknown.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown.get(), nullptr);

    HandleGuard<NameDictionaryHandle, NameDictionary_Release> dict2;
    ASSERT_EQ(NameDictionary_FromUnknown(unknown, dict2.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dict2.get(), nullptr);
}

// Test creating and releasing DestinationNameTree
TEST(DestinationNameTree, CreateAndRelease) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree.get(), nullptr);
}

// Test Contains on empty tree
TEST(DestinationNameTree, Contains_Empty) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree.get(), nullptr);

    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> name;
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString("test", name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name.get(), nullptr);

    HandleGuard<StringObjectHandle, StringObject_Release> name_str;
    ASSERT_EQ(LiteralStringObject_ToStringObject(name, name_str.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_str.get(), nullptr);

    boolean_type contains = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(DestinationNameTree_Contains(tree, name_str, &contains), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(contains, VANILLAPDF_RV_FALSE);
}

// Test TryFind on empty tree
TEST(DestinationNameTree, TryFind_Empty) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree.get(), nullptr);

    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> name;
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString("test", name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name.get(), nullptr);

    HandleGuard<StringObjectHandle, StringObject_Release> name_str;
    ASSERT_EQ(LiteralStringObject_ToStringObject(name, name_str.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_str.get(), nullptr);

    DestinationHandle* dest = nullptr;
    boolean_type found = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(DestinationNameTree_TryFind(tree, name_str, &dest, &found), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(found, VANILLAPDF_RV_FALSE);
}

// Test GetIterator on empty tree
TEST(DestinationNameTree, Iterator_Empty) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DestinationNameTreeIteratorHandle, DestinationNameTreeIterator_Release> iter;
    ASSERT_EQ(DestinationNameTree_GetIterator(tree, iter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(iter.get(), nullptr);

    boolean_type valid = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(DestinationNameTreeIterator_IsValid(iter, &valid), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(valid, VANILLAPDF_RV_FALSE);
}

// Test ToUnknown and FromUnknown for DestinationNameTree
TEST(DestinationNameTree, ToAndFromUnknown) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<IUnknownHandle, IUnknown_Release> unknown;
    ASSERT_EQ(DestinationNameTree_ToUnknown(tree, unknown.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(unknown.get(), nullptr);

    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree2;
    ASSERT_EQ(DestinationNameTree_FromUnknown(unknown, tree2.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree2.get(), nullptr);
}

// Test SetDestinations and GetDestinations
TEST(NameDictionary, SetAndGetDestinations) {
    HandleGuard<NameDictionaryHandle, NameDictionary_Release> dict;
    ASSERT_EQ(NameDictionary_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);

    // Set the tree
    ASSERT_EQ(NameDictionary_SetDestinations(dict, tree), VANILLAPDF_ERROR_SUCCESS);

    // Now it should contain destinations
    boolean_type contains = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(NameDictionary_ContainsDestinations(dict, &contains), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(contains, VANILLAPDF_RV_TRUE);

    // Get the tree back
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree2;
    ASSERT_EQ(NameDictionary_GetDestinations(dict, tree2.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree2.get(), nullptr);
}

// Test Insert and Find (requires document context for indirect objects)
TEST_F(DestinationNameTreeWithDocument, InsertAndFind) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree.get(), nullptr);

    // Create a Fit destination using the page from document
    DestinationHandle* dest = nullptr;
    ArrayObjectHandle* dest_arr = nullptr;
    CreateFitDestinationWithPage(&dest, &dest_arr);

    // Create a name
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> name;
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString("TestDest", name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name.get(), nullptr);

    HandleGuard<StringObjectHandle, StringObject_Release> name_str;
    ASSERT_EQ(LiteralStringObject_ToStringObject(name, name_str.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_str.get(), nullptr);

    // Insert the destination
    ASSERT_EQ(DestinationNameTree_Insert(tree, name_str, dest), VANILLAPDF_ERROR_SUCCESS);

    // Now Contains should return true
    boolean_type contains = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(DestinationNameTree_Contains(tree, name_str, &contains), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(contains, VANILLAPDF_RV_TRUE);

    // Find should return the destination
    HandleGuard<DestinationHandle, Destination_Release> found_dest;
    ASSERT_EQ(DestinationNameTree_Find(tree, name_str, found_dest.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(found_dest.get(), nullptr);

    // Verify it's a Fit destination
    DestinationType dest_type = DestinationType_Undefined;
    ASSERT_EQ(Destination_GetDestinationType(found_dest, &dest_type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(dest_type, DestinationType_Fit);

    Destination_Release(dest);
    ArrayObject_Release(dest_arr);
}

// Test TryFind with existing item (requires document context for indirect objects)
TEST_F(DestinationNameTreeWithDocument, TryFind_Found) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree.get(), nullptr);

    // Create and insert a destination using the page from document
    DestinationHandle* dest = nullptr;
    ArrayObjectHandle* dest_arr = nullptr;
    CreateFitDestinationWithPage(&dest, &dest_arr);

    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> name;
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString("MyDest", name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name.get(), nullptr);

    HandleGuard<StringObjectHandle, StringObject_Release> name_str;
    ASSERT_EQ(LiteralStringObject_ToStringObject(name, name_str.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_str.get(), nullptr);

    ASSERT_EQ(DestinationNameTree_Insert(tree, name_str, dest), VANILLAPDF_ERROR_SUCCESS);

    // TryFind should return true and set the destination
    HandleGuard<DestinationHandle, Destination_Release> found_dest;
    boolean_type found = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(DestinationNameTree_TryFind(tree, name_str, found_dest.out(), &found), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(found, VANILLAPDF_RV_TRUE);
    ASSERT_NE(found_dest.get(), nullptr);

    Destination_Release(dest);
    ArrayObject_Release(dest_arr);
}

// Test Remove (requires document context)
TEST_F(DestinationNameTreeWithDocument, Remove) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree.get(), nullptr);

    // Create and insert a destination using the page from document
    DestinationHandle* dest = nullptr;
    ArrayObjectHandle* dest_arr = nullptr;
    CreateFitDestinationWithPage(&dest, &dest_arr);

    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> name;
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString("ToRemove", name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name.get(), nullptr);

    HandleGuard<StringObjectHandle, StringObject_Release> name_str;
    ASSERT_EQ(LiteralStringObject_ToStringObject(name, name_str.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_str.get(), nullptr);

    ASSERT_EQ(DestinationNameTree_Insert(tree, name_str, dest), VANILLAPDF_ERROR_SUCCESS);

    // Verify it exists
    boolean_type contains = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(DestinationNameTree_Contains(tree, name_str, &contains), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(contains, VANILLAPDF_RV_TRUE);

    // Remove it
    boolean_type removed = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(DestinationNameTree_Remove(tree, name_str, &removed), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(removed, VANILLAPDF_RV_TRUE);

    // Verify it no longer exists
    contains = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(DestinationNameTree_Contains(tree, name_str, &contains), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(contains, VANILLAPDF_RV_FALSE);

    // Removing again should return false
    removed = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(DestinationNameTree_Remove(tree, name_str, &removed), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(removed, VANILLAPDF_RV_FALSE);

    Destination_Release(dest);
    ArrayObject_Release(dest_arr);
}

// Test iterator with multiple items (requires document context)
TEST_F(DestinationNameTreeWithDocument, Iterator_WithItems) {
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;
    ASSERT_EQ(DestinationNameTree_Create(tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(tree.get(), nullptr);

    // Create first destination
    DestinationHandle* dest1 = nullptr;
    ArrayObjectHandle* dest_arr1 = nullptr;
    CreateFitDestinationWithPage(&dest1, &dest_arr1);

    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> name1;
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString("TestDest", name1.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name1.get(), nullptr);
    HandleGuard<StringObjectHandle, StringObject_Release> name_str1;
    ASSERT_EQ(LiteralStringObject_ToStringObject(name1, name_str1.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_str1.get(), nullptr);

    ASSERT_EQ(DestinationNameTree_Insert(tree, name_str1, dest1), VANILLAPDF_ERROR_SUCCESS);

    // Create a second destination. A second Insert previously failed with
    // "The key Limits was already present in the dictionary" - see issue #227
    DestinationHandle* dest2 = nullptr;
    ArrayObjectHandle* dest_arr2 = nullptr;
    CreateFitDestinationWithPage(&dest2, &dest_arr2);

    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> name2;
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedString("OtherDest", name2.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name2.get(), nullptr);
    HandleGuard<StringObjectHandle, StringObject_Release> name_str2;
    ASSERT_EQ(LiteralStringObject_ToStringObject(name2, name_str2.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(name_str2.get(), nullptr);

    ASSERT_EQ(DestinationNameTree_Insert(tree, name_str2, dest2), VANILLAPDF_ERROR_SUCCESS);

    // Get iterator
    HandleGuard<DestinationNameTreeIteratorHandle, DestinationNameTreeIterator_Release> iter;
    ASSERT_EQ(DestinationNameTree_GetIterator(tree, iter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(iter.get(), nullptr);

    // Count items
    int count = 0;
    boolean_type valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(DestinationNameTreeIterator_IsValid(iter, &valid), VANILLAPDF_ERROR_SUCCESS);
    while (valid == VANILLAPDF_RV_TRUE) {
        // Get key
        HandleGuard<StringObjectHandle, StringObject_Release> key;
        ASSERT_EQ(DestinationNameTreeIterator_GetKey(iter, key.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(key.get(), nullptr);

        // Get value
        HandleGuard<DestinationHandle, Destination_Release> value;
        ASSERT_EQ(DestinationNameTreeIterator_GetValue(iter, value.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(value.get(), nullptr);

        count++;
        ASSERT_EQ(DestinationNameTreeIterator_Next(iter), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DestinationNameTreeIterator_IsValid(iter, &valid), VANILLAPDF_ERROR_SUCCESS);
    }

    EXPECT_EQ(count, 2);

    Destination_Release(dest1);
    ArrayObject_Release(dest_arr1);
    Destination_Release(dest2);
    ArrayObject_Release(dest_arr2);
}

namespace name_tree_limits {

static void InsertObject(DictionaryObjectHandle* dictionary, string_type key, ObjectHandle* value) {
    HandleGuard<NameObjectHandle, NameObject_Release> key_name;
    ASSERT_EQ(NameObject_CreateFromDecodedString(key, key_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(dictionary, key_name, value, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

static void InsertArray(DictionaryObjectHandle* dictionary, string_type key, ArrayObjectHandle* value) {
    HandleGuard<ObjectHandle, Object_Release> value_object;
    ASSERT_EQ(ArrayObject_ToObject(value, value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertObject(dictionary, key, value_object);
}

static void InsertDictionary(DictionaryObjectHandle* dictionary, string_type key, DictionaryObjectHandle* value) {
    HandleGuard<ObjectHandle, Object_Release> value_object;
    ASSERT_EQ(DictionaryObject_ToObject(value, value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertObject(dictionary, key, value_object);
}

static void CreateString(string_type value, HandleGuard<StringObjectHandle, StringObject_Release>& result) {
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string;
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString(value, literal_string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(literal_string, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

static void AppendString(ArrayObjectHandle* array, string_type value) {
    HandleGuard<StringObjectHandle, StringObject_Release> string_object;
    HandleGuard<ObjectHandle, Object_Release> base_object;
    CreateString(value, string_object);
    ASSERT_EQ(StringObject_ToObject(string_object, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(array, base_object), VANILLAPDF_ERROR_SUCCESS);
}

static void AppendArray(ArrayObjectHandle* array, ArrayObjectHandle* value) {
    HandleGuard<ObjectHandle, Object_Release> base_object;
    ASSERT_EQ(ArrayObject_ToObject(value, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(array, base_object), VANILLAPDF_ERROR_SUCCESS);
}

static void AppendDictionary(ArrayObjectHandle* array, DictionaryObjectHandle* value) {
    HandleGuard<ObjectHandle, Object_Release> base_object;
    ASSERT_EQ(DictionaryObject_ToObject(value, base_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(array, base_object), VANILLAPDF_ERROR_SUCCESS);
}

// The destination [page_number /Fit]
static void AppendDestination(ArrayObjectHandle* array, bigint_type page_number) {
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> destination;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> page_number_object;
    HandleGuard<ObjectHandle, Object_Release> page_number_base;
    HandleGuard<NameObjectHandle, NameObject_Release> fit_name;
    HandleGuard<ObjectHandle, Object_Release> fit_base;

    ASSERT_EQ(ArrayObject_Create(destination.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(page_number, page_number_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(page_number_object, page_number_base.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(destination, page_number_base), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromDecodedString("Fit", fit_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(fit_name, fit_base.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(destination, fit_base), VANILLAPDF_ERROR_SUCCESS);

    AppendArray(array, destination);
}

static void CreateLimits(string_type least, string_type greatest, HandleGuard<ArrayObjectHandle, ArrayObject_Release>& result) {
    ASSERT_EQ(ArrayObject_Create(result.out()), VANILLAPDF_ERROR_SUCCESS);
    AppendString(result, least);
    AppendString(result, greatest);
}

struct LeafEntry {
    LeafEntry(string_type key, bigint_type page_number) : key(key), page_number(page_number) {
    }

    string_type key;
    bigint_type page_number;
};

// A leaf node: /Limits [first last] /Names [key destination ...]
static void CreateLeaf(const std::vector<LeafEntry>& entries, HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& result) {
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> limits;
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> names;

    CreateLimits(entries.front().key, entries.back().key, limits);

    ASSERT_EQ(ArrayObject_Create(names.out()), VANILLAPDF_ERROR_SUCCESS);
    for (auto& entry : entries) {
        AppendString(names, entry.key);
        AppendDestination(names, entry.page_number);
    }

    ASSERT_EQ(DictionaryObject_Create(result.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertArray(result, "Limits", limits);
    InsertArray(result, "Names", names);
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

// A document whose /Dests name tree has three levels. A tree read from a
// document is searched through the /Limits of its nodes, without reading all
// of its keys.
//
// root
// +-- intermediate, /Limits [alpha echo]
// |   +-- leaf, /Limits [alpha charlie]: alpha 1, bravo 2, charlie 3
// |   +-- leaf, /Limits [delta echo]: delta 4, echo 5
// +-- leaf, /Limits [foxtrot <C3BC>ber]: foxtrot 6, <C3A9>tude 7, <C3BC>ber 8
//
// The last leaf holds keys over 0x7F, which sort after the ASCII keys only
// when the bytes are compared unsigned (ISO 32000-1, 7.9.6).
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/795
class NameTreeLimitsTest : public ::testing::Test {
protected:
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<DestinationNameTreeHandle, DestinationNameTree_Release> tree;

    void SetUp() override {
        ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(io_stream, "name_tree_limits_test", file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> first_leaf;
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> second_leaf;
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> third_leaf;

        CreateLeaf({ LeafEntry("alpha", 1), LeafEntry("bravo", 2), LeafEntry("charlie", 3) }, first_leaf);
        CreateLeaf({ LeafEntry("delta", 4), LeafEntry("echo", 5) }, second_leaf);
        CreateLeaf({ LeafEntry("foxtrot", 6), LeafEntry("\xC3\xA9tude", 7), LeafEntry("\xC3\xBC" "ber", 8) }, third_leaf);

        HandleGuard<ArrayObjectHandle, ArrayObject_Release> intermediate_kids;
        HandleGuard<ArrayObjectHandle, ArrayObject_Release> intermediate_limits;
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> intermediate;

        ASSERT_EQ(ArrayObject_Create(intermediate_kids.out()), VANILLAPDF_ERROR_SUCCESS);
        AppendDictionary(intermediate_kids, first_leaf);
        AppendDictionary(intermediate_kids, second_leaf);
        CreateLimits("alpha", "echo", intermediate_limits);

        ASSERT_EQ(DictionaryObject_Create(intermediate.out()), VANILLAPDF_ERROR_SUCCESS);
        InsertArray(intermediate, "Limits", intermediate_limits);
        InsertArray(intermediate, "Kids", intermediate_kids);

        HandleGuard<ArrayObjectHandle, ArrayObject_Release> root_kids;
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> root;

        ASSERT_EQ(ArrayObject_Create(root_kids.out()), VANILLAPDF_ERROR_SUCCESS);
        AppendDictionary(root_kids, intermediate);
        AppendDictionary(root_kids, third_leaf);

        ASSERT_EQ(DictionaryObject_Create(root.out()), VANILLAPDF_ERROR_SUCCESS);
        InsertArray(root, "Kids", root_kids);

        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> names;
        ASSERT_EQ(DictionaryObject_Create(names.out()), VANILLAPDF_ERROR_SUCCESS);
        InsertDictionary(names, "Dests", root);

        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> catalog_dictionary;
        GetCatalogDictionary(file, catalog_dictionary);
        InsertDictionary(catalog_dictionary, "Names", names);

        HandleGuard<CatalogHandle, Catalog_Release> catalog;
        HandleGuard<NameDictionaryHandle, NameDictionary_Release> name_dictionary;

        ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Catalog_GetNames(catalog, name_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(NameDictionary_GetDestinations(name_dictionary, tree.out()), VANILLAPDF_ERROR_SUCCESS);
    }

    void ExpectFound(string_type key, bigint_type expected_page_number) {
        SCOPED_TRACE(key);

        HandleGuard<StringObjectHandle, StringObject_Release> name;
        CreateString(key, name);

        boolean_type contains = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(DestinationNameTree_Contains(tree, name, &contains), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(contains, VANILLAPDF_RV_TRUE);

        HandleGuard<DestinationHandle, Destination_Release> destination;
        ASSERT_EQ(DestinationNameTree_Find(tree, name, destination.out()), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<ObjectHandle, Object_Release> page_number_base;
        HandleGuard<IntegerObjectHandle, IntegerObject_Release> page_number_object;
        bigint_type page_number = 0;

        ASSERT_EQ(Destination_GetPageNumber(destination, page_number_base.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IntegerObject_FromObject(page_number_base, page_number_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IntegerObject_GetIntegerValue(page_number_object, &page_number), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(page_number, expected_page_number);
    }

    void ExpectMissing(string_type key) {
        SCOPED_TRACE(key);

        HandleGuard<StringObjectHandle, StringObject_Release> name;
        CreateString(key, name);

        boolean_type contains = VANILLAPDF_RV_TRUE;
        ASSERT_EQ(DestinationNameTree_Contains(tree, name, &contains), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(contains, VANILLAPDF_RV_FALSE);

        DestinationHandle* destination = nullptr;
        boolean_type found = VANILLAPDF_RV_TRUE;
        ASSERT_EQ(DestinationNameTree_TryFind(tree, name, &destination, &found), VANILLAPDF_ERROR_SUCCESS);
        EXPECT_EQ(found, VANILLAPDF_RV_FALSE);

        HandleGuard<DestinationHandle, Destination_Release> missing_destination;
        EXPECT_EQ(DestinationNameTree_Find(tree, name, missing_destination.out()), VANILLAPDF_ERROR_OBJECT_MISSING);
    }
};

TEST_F(NameTreeLimitsTest, FindsEveryKey) {
    ExpectFound("alpha", 1);
    ExpectFound("bravo", 2);
    ExpectFound("charlie", 3);
    ExpectFound("delta", 4);
    ExpectFound("echo", 5);
    ExpectFound("foxtrot", 6);
}

TEST_F(NameTreeLimitsTest, FindsKeysOverAscii) {
    ExpectFound("\xC3\xA9tude", 7);
    ExpectFound("\xC3\xBC" "ber", 8);
}

TEST_F(NameTreeLimitsTest, MissingKeys) {

    // Before the least key, between two leaves, inside the limits of a leaf
    // that does not hold it, and after the greatest key
    ExpectMissing("aardvark");
    ExpectMissing("cobra");
    ExpectMissing("dog");
    ExpectMissing("\xFF");
}

// Iterating reads all keys into the map, after which the lookups use the map
TEST_F(NameTreeLimitsTest, FindsKeysAfterIteration) {
    HandleGuard<DestinationNameTreeIteratorHandle, DestinationNameTreeIterator_Release> iterator;
    ASSERT_EQ(DestinationNameTree_GetIterator(tree, iterator.out()), VANILLAPDF_ERROR_SUCCESS);

    ExpectFound("bravo", 2);
    ExpectFound("\xC3\xA9tude", 7);
    ExpectMissing("cobra");
}

} // namespace name_tree_limits
