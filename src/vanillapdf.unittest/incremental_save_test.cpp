#include "unittest.h"
#include "handle_guard.h"
#include "incremental_update.h"

#include "vanillapdf/c_vanillapdf_api.h"

#include "test_fixtures.h"

#include <string>

namespace incremental_save {

using incremental_update::CountObjects;
using incremental_update::GetUpdate;

// An incremental update appends the changed objects and a new cross-reference
// section after the original bytes, which stay untouched (7.5.6). The source
// is a document the library saved itself, which ends in a cross-reference
// table. Sources with cross-reference streams, hybrid sections and object
// streams are covered by the incremental mode of scripts/conformance_check.py.

static std::string ReadAll(InputOutputStreamHandle* stream) {
    offset_type size = 0;
    EXPECT_EQ(InputOutputStream_GetOutputPosition(stream, &size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(InputOutputStream_SetInputPosition(stream, 0), VANILLAPDF_ERROR_SUCCESS);

    std::string result(static_cast<size_t>(size), '\0');
    bigint_type read_length = 0;
    EXPECT_EQ(InputOutputStream_Read(stream, size, result.data(), &read_length), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(read_length, size);

    EXPECT_EQ(InputOutputStream_SetInputPosition(stream, 0), VANILLAPDF_ERROR_SUCCESS);
    return result;
}

static void CreateSavedDocument(HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_stream) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> saved_file;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_stream, "saved.pdf", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(source_document, saved_file), VANILLAPDF_ERROR_SUCCESS);
}

static void OpenDocument(
    InputOutputStreamHandle* stream,
    const char* name,
    HandleGuard<FileHandle, File_Release>& file,
    HandleGuard<DocumentHandle, Document_Release>& document
) {
    ASSERT_EQ(File_OpenStream(stream, name, file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
}

// No cross-reference table, so the parser recovers the chain from the objects it finds
static void OpenRecoveredDocument(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& stream,
    HandleGuard<FileHandle, File_Release>& file,
    HandleGuard<DocumentHandle, Document_Release>& document
) {
    const char* contents =
        "%PDF-1.7\n"
        "1 0 obj\n<</Type /Catalog /Pages 2 0 R>>\nendobj\n"
        "2 0 obj\n<</Type /Pages /Kids [3 0 R] /Count 1>>\nendobj\n"
        "3 0 obj\n<</Type /Page /Parent 2 0 R>>\nendobj\n"
        "trailer\n<</Root 1 0 R /Size 4>>\n"
        "%%EOF\n";

    ASSERT_EQ(InputOutputStream_CreateFromMemory(stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_WriteString(stream, contents), VANILLAPDF_ERROR_SUCCESS);
    OpenDocument(stream, "recovered.pdf", file, document);
}

static error_type SaveIncremental(
    DocumentHandle* document,
    const char* name,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& output_stream
) {
    HandleGuard<FileHandle, File_Release> output_file;
    EXPECT_EQ(InputOutputStream_CreateFromMemory(output_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(File_CreateStream(output_stream, name, output_file.out()), VANILLAPDF_ERROR_SUCCESS);
    return Document_SaveIncrementalFile(document, output_file);
}

static void GetFirstPage(DocumentHandle* document, HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& page_dictionary) {
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_GetPage(page_tree, 1, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
}

// A private entry on the first page - the page lives in an object stream
static void SetPageMarker(DocumentHandle* document, bigint_type value) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetFirstPage(document, page_dictionary);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    HandleGuard<ObjectHandle, Object_Release> integer_object;
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(value, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, key, integer_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

// Zero when the page carries no marker
static void GetPageMarker(DocumentHandle* document, bigint_type* value) {
    *value = 0;

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetFirstPage(document, page_dictionary);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type found = VANILLAPDF_RV_FALSE;
    HandleGuard<ObjectHandle, Object_Release> marker;
    ASSERT_EQ(DictionaryObject_TryFind(page_dictionary, key, &found, marker.out()), VANILLAPDF_ERROR_SUCCESS);
    if (found != VANILLAPDF_RV_TRUE) {
        return;
    }

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    ASSERT_EQ(IntegerObject_FromObject(marker, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_GetIntegerValue(integer, value), VANILLAPDF_ERROR_SUCCESS);
}

// The /Size of the newest trailer, which is the first section of the chain
static void GetTrailerSize(InputOutputStreamHandle* stream, const char* name, bigint_type* value) {
    *value = 0;

    HandleGuard<FileHandle, File_Release> file;
    ASSERT_EQ(File_OpenStream(stream, name, file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<ObjectHandle, Object_Release> size;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    ASSERT_EQ(NameObject_CreateFromEncodedString("Size", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(trailer, key, size.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_FromObject(size, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_GetIntegerValue(integer, value), VANILLAPDF_ERROR_SUCCESS);
}

TEST(IncrementalSave, ModifiedObjectIsReadBack) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);
    auto saved_bytes = ReadAll(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    SetPageMarker(document, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadAll(output_stream);
    ASSERT_GE(output_bytes.size(), saved_bytes.size());
    EXPECT_EQ(output_bytes.compare(0, saved_bytes.size(), saved_bytes), 0);

    // The document that was saved still sees its own change
    bigint_type marker = 0;
    GetPageMarker(document, &marker);
    EXPECT_EQ(marker, 42);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    marker = 0;
    GetPageMarker(reopened, &marker);
    EXPECT_EQ(marker, 42);
}

TEST(IncrementalSave, SecondSaveStacksOnTheFirst) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    SetPageMarker(document, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> first_stream;
    ASSERT_EQ(SaveIncremental(document, "first.pdf", first_stream), VANILLAPDF_ERROR_SUCCESS);
    auto first_bytes = ReadAll(first_stream);

    HandleGuard<FileHandle, File_Release> first_file;
    HandleGuard<DocumentHandle, Document_Release> first_document;
    OpenDocument(first_stream, "first.pdf", first_file, first_document);
    SetPageMarker(first_document, 43);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_stream;
    ASSERT_EQ(SaveIncremental(first_document, "second.pdf", second_stream), VANILLAPDF_ERROR_SUCCESS);

    auto second_bytes = ReadAll(second_stream);
    ASSERT_GE(second_bytes.size(), first_bytes.size());
    EXPECT_EQ(second_bytes.compare(0, first_bytes.size(), first_bytes), 0);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(second_stream, "second.pdf", reopened_file, reopened);

    bigint_type marker = 0;
    GetPageMarker(reopened, &marker);
    EXPECT_EQ(marker, 43);
}

// The entry of an older section describes a previous revision of the object.
// A change of that revision must not replace the current one in the update.
TEST(IncrementalSave, ChangeOfOlderRevisionIsNotWritten) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    SetPageMarker(document, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> first_stream;
    ASSERT_EQ(SaveIncremental(document, "first.pdf", first_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> first_file;
    HandleGuard<DocumentHandle, Document_Release> first_document;
    OpenDocument(first_stream, "first.pdf", first_file, first_document);

    // The object number of the page, which both sections describe
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    HandleGuard<ObjectHandle, Object_Release> page_object;
    biguint_type page_object_number = 0;
    GetFirstPage(first_document, page_dictionary);
    ASSERT_EQ(DictionaryObject_ToObject(page_dictionary, page_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_GetObjectNumber(page_object, &page_object_number), VANILLAPDF_ERROR_SUCCESS);

    // The second section of the chain is the original file
    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> iterator;
    HandleGuard<XrefHandle, Xref_Release> original_xref;
    ASSERT_EQ(File_XrefChain(first_file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_Next(iterator), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(iterator, original_xref.out()), VANILLAPDF_ERROR_SUCCESS);

    // The page of the original file, a separate object from the current page
    HandleGuard<XrefEntryHandle, XrefEntry_Release> original_entry;
    HandleGuard<ObjectHandle, Object_Release> original_page_object;
    XrefEntryType original_entry_type = XrefEntryType_Null;
    ASSERT_EQ(Xref_Find(original_xref, page_object_number, original_entry.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefEntry_GetType(original_entry, &original_entry_type), VANILLAPDF_ERROR_SUCCESS);

    if (original_entry_type == XrefEntryType_Compressed) {
        HandleGuard<XrefCompressedEntryHandle, XrefCompressedEntry_Release> compressed_entry;
        ASSERT_EQ(XrefCompressedEntry_FromEntry(original_entry, compressed_entry.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefCompressedEntry_GetReference(compressed_entry, original_page_object.out()), VANILLAPDF_ERROR_SUCCESS);
    } else {
        HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> used_entry;
        ASSERT_EQ(XrefUsedEntry_FromEntry(original_entry, used_entry.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefUsedEntry_GetReference(used_entry, original_page_object.out()), VANILLAPDF_ERROR_SUCCESS);
    }

    // Change only the previous revision of the page
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> original_page_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    HandleGuard<ObjectHandle, Object_Release> integer_object;
    ASSERT_EQ(DictionaryObject_FromObject(original_page_object, original_page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(7, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(original_page_dictionary, key, integer_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    // The current page is a different object and keeps its marker
    bigint_type marker = 0;
    GetPageMarker(first_document, &marker);
    ASSERT_EQ(marker, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_stream;
    ASSERT_EQ(SaveIncremental(first_document, "second.pdf", second_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(second_stream, "second.pdf", reopened_file, reopened);

    marker = 0;
    GetPageMarker(reopened, &marker);
    EXPECT_EQ(marker, 42);
}

TEST(IncrementalSave, NewObjectIsReadBack) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);

    // A new indirect object, reached from the page by reference
    HandleGuard<FormXObjectHandle, FormXObject_Release> form;
    HandleGuard<XObjectHandle, XObject_Release> xobject;
    HandleGuard<ObjectHandle, Object_Release> form_object;
    ASSERT_EQ(FormXObject_CreateFromDocument(document, form.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FormXObject_ToBaseXObject(form, xobject.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XObject_GetBaseObject(xobject, form_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> reference;
    HandleGuard<ObjectHandle, Object_Release> reference_object;
    ASSERT_EQ(IndirectReferenceObject_Create(reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(reference, form_object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_ToObject(reference, reference_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetFirstPage(document, page_dictionary);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaForm", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, key, reference_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> reopened_page;
    GetFirstPage(reopened, reopened_page);

    HandleGuard<ObjectHandle, Object_Release> found;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> found_reference;
    HandleGuard<ObjectHandle, Object_Release> found_form;
    ASSERT_EQ(DictionaryObject_Find(reopened_page, key, found.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(found, found_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(found_reference, found_form.out()), VANILLAPDF_ERROR_SUCCESS);

    ObjectType type = ObjectType_Undefined;
    ASSERT_EQ(Object_GetObjectType(found_form, &type), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(type, ObjectType_Stream);
}

// Saving must not change the document being saved: its own cross-reference
// table still resolves the modified object afterwards, not only the cached
// wrappers that happen to hold it
TEST(IncrementalSave, SavedDocumentKeepsItsObjects) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    SetPageMarker(document, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    // Object 3 is the page in the saved fixture
    HandleGuard<ObjectHandle, Object_Release> page;
    ASSERT_EQ(File_GetIndirectObject(file, 3, 0, page.out()), VANILLAPDF_ERROR_SUCCESS);

    ObjectType type = ObjectType_Undefined;
    ASSERT_EQ(Object_GetObjectType(page, &type), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(type, ObjectType_Dictionary);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_EQ(DictionaryObject_FromObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type found = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(DictionaryObject_Contains(page_dictionary, key, &found), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(found, VANILLAPDF_RV_TRUE);
}

// Without changes there is nothing to append: a section with no entries would
// also have no /Prev, which cuts the update off from the original file
TEST(IncrementalSave, UnchangedSaveKeepsOriginalBytes) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);
    auto saved_bytes = ReadAll(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadAll(output_stream);
    EXPECT_EQ(output_bytes, saved_bytes);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    bigint_type marker = -1;
    GetPageMarker(reopened, &marker);
    EXPECT_EQ(marker, 0);
}

// 7.5.5: /Size is one greater than the highest object number in the whole
// file, not the number of entries in the new section
TEST(IncrementalSave, SizeCoversWholeFile) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    bigint_type saved_size = 0;
    GetTrailerSize(saved_stream, "saved.pdf", &saved_size);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    SetPageMarker(document, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    bigint_type incremental_size = 0;
    GetTrailerSize(output_stream, "incremental.pdf", &incremental_size);
    EXPECT_EQ(incremental_size, saved_size);
}

// Inserts or replaces an entry in the trailer of the newest section of an opened file
static void SetTrailerEntry(FileHandle* file, const char* name, ObjectHandle* value) {
    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_EQ(NameObject_CreateFromEncodedString(name, key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(trailer, key, value, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

// A malformed /Size of the source is skipped, the new /Size comes from the entries
static void ExpectSizeFromEntries(ObjectHandle* malformed_size) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    bigint_type saved_size = 0;
    GetTrailerSize(saved_stream, "saved.pdf", &saved_size);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    SetTrailerEntry(file, "Size", malformed_size);
    SetPageMarker(document, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    bigint_type incremental_size = 0;
    GetTrailerSize(output_stream, "incremental.pdf", &incremental_size);
    EXPECT_EQ(incremental_size, saved_size);
}

TEST(IncrementalSave, NegativeSourceSizeIsSkipped) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    HandleGuard<ObjectHandle, Object_Release> integer_object;
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(-1, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);

    ExpectSizeFromEntries(integer_object);
}

TEST(IncrementalSave, NonIntegerSourceSizeIsSkipped) {
    HandleGuard<NameObjectHandle, NameObject_Release> name;
    HandleGuard<ObjectHandle, Object_Release> name_object;
    ASSERT_EQ(NameObject_CreateFromEncodedString("Unknown", name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(name, name_object.out()), VANILLAPDF_ERROR_SUCCESS);

    ExpectSizeFromEntries(name_object);
}

TEST(IncrementalSave, SizeCoversNewObject) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    bigint_type saved_size = 0;
    GetTrailerSize(saved_stream, "saved.pdf", &saved_size);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);

    // A new indirect object takes the next free object number
    HandleGuard<FormXObjectHandle, FormXObject_Release> form;
    ASSERT_EQ(FormXObject_CreateFromDocument(document, form.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    bigint_type incremental_size = 0;
    GetTrailerSize(output_stream, "incremental.pdf", &incremental_size);
    EXPECT_EQ(incremental_size, saved_size + 1);
}

// Without a usable cross-reference table the parser recovers the chain from
// the objects it finds, so no section lists object 0. It heads the list of
// free objects (7.5.4) and must still not be given to a new object.
TEST(IncrementalSave, NewObjectIsNotObjectZero) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenRecoveredDocument(stream, file, document);

    HandleGuard<FormXObjectHandle, FormXObject_Release> form;
    HandleGuard<XObjectHandle, XObject_Release> xobject;
    HandleGuard<ObjectHandle, Object_Release> form_object;
    ASSERT_EQ(FormXObject_CreateFromDocument(document, form.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FormXObject_ToBaseXObject(form, xobject.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XObject_GetBaseObject(xobject, form_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> reference;
    ASSERT_EQ(IndirectReferenceObject_Create(reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(reference, form_object), VANILLAPDF_ERROR_SUCCESS);

    biguint_type object_number = 0;
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObjectNumber(reference, &object_number), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(object_number, 4u);
}

// A recovered chain has no section the update could refer to with /Prev
TEST(IncrementalSave, RecoveredFileIsRefused) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenRecoveredDocument(stream, file, document);

    boolean_type is_recovered = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(File_IsRecovered(file, &is_recovered), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_recovered, VANILLAPDF_RV_TRUE);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    EXPECT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_NOT_SUPPORTED);
}

// A new document has its section only in memory: there are no original bytes,
// and no section the update could refer to with /Prev
TEST(IncrementalSave, NewDocumentIsRefused) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    EXPECT_EQ(SaveIncremental(source_document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_INVALID_OPERATION);
}

// The first element of /ID in the newest trailer, the permanent identifier of the document (14.4)
static void GetPermanentId(InputOutputStreamHandle* stream, const char* name, std::string& value) {
    HandleGuard<FileHandle, File_Release> file;
    ASSERT_EQ(File_OpenStream(stream, name, file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<ObjectHandle, Object_Release> id_object;
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> id_array;
    HandleGuard<ObjectHandle, Object_Release> permanent_id_object;
    HandleGuard<StringObjectHandle, StringObject_Release> permanent_id;
    HandleGuard<BufferHandle, Buffer_Release> permanent_id_buffer;
    ASSERT_EQ(NameObject_CreateFromEncodedString("ID", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(trailer, key, id_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_FromObject(id_object, id_array.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_GetValue(id_array, 0, permanent_id_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_FromObject(permanent_id_object, permanent_id.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_GetValue(permanent_id, permanent_id_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(permanent_id_buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    value.assign(data, size);
}

// Removes an entry from the trailer of the newest section of an opened file
static void RemoveTrailerEntry(FileHandle* file, const char* name) {
    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    boolean_type removed = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(NameObject_CreateFromEncodedString(name, key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Remove(trailer, key, &removed), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(removed, VANILLAPDF_RV_TRUE);
}

// An update trailer can leave out document keys that an older trailer holds.
// The update takes them from the newest trailer that has them, so the document
// keeps its permanent identifier and its catalog.
TEST(IncrementalSave, DocumentKeysComeFromOlderTrailer) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    std::string saved_permanent_id;
    GetPermanentId(saved_stream, "saved.pdf", saved_permanent_id);
    ASSERT_FALSE(saved_permanent_id.empty());

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    SetPageMarker(document, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> first_stream;
    ASSERT_EQ(SaveIncremental(document, "first.pdf", first_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> first_file;
    HandleGuard<DocumentHandle, Document_Release> first_document;
    OpenDocument(first_stream, "first.pdf", first_file, first_document);
    SetPageMarker(first_document, 43);

    // The keys are removed after the change, which needs the catalog
    RemoveTrailerEntry(first_file, "ID");
    RemoveTrailerEntry(first_file, "Root");

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_stream;
    ASSERT_EQ(SaveIncremental(first_document, "second.pdf", second_stream), VANILLAPDF_ERROR_SUCCESS);

    std::string second_permanent_id;
    GetPermanentId(second_stream, "second.pdf", second_permanent_id);
    EXPECT_EQ(second_permanent_id, saved_permanent_id);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(second_stream, "second.pdf", reopened_file, reopened);

    bigint_type marker = 0;
    GetPageMarker(reopened, &marker);
    EXPECT_EQ(marker, 43);
}

// Whether the trailer of the newest section holds the entry
static void NewestTrailerContains(InputOutputStreamHandle* stream, const char* name, const char* entry_name, boolean_type* result) {
    *result = VANILLAPDF_RV_FALSE;

    HandleGuard<FileHandle, File_Release> file;
    ASSERT_EQ(File_OpenStream(stream, name, file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_EQ(NameObject_CreateFromEncodedString(entry_name, key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Contains(trailer, key, result), VANILLAPDF_ERROR_SUCCESS);
}

// The update trailer carries only the document keys. Any other entry of the
// source trailer describes the section it was written for: a stale /XRefStm
// would send a reader to a cross-reference stream that is not part of the
// update (7.5.8.4).
TEST(IncrementalSave, TrailerHoldsOnlyDocumentKeys) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    SetPageMarker(document, 42);

    // Offset 0 is the file header, not a cross-reference stream
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> xref_stream_offset;
    HandleGuard<ObjectHandle, Object_Release> xref_stream_offset_object;
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(0, xref_stream_offset.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(xref_stream_offset, xref_stream_offset_object.out()), VANILLAPDF_ERROR_SUCCESS);
    SetTrailerEntry(file, "XRefStm", xref_stream_offset_object);

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> private_value;
    HandleGuard<ObjectHandle, Object_Release> private_value_object;
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(7, private_value.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(private_value, private_value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    SetTrailerEntry(file, "VanillaTrailerMarker", private_value_object);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    boolean_type contains_xref_stream = VANILLAPDF_RV_TRUE;
    NewestTrailerContains(output_stream, "incremental.pdf", "XRefStm", &contains_xref_stream);
    EXPECT_EQ(contains_xref_stream, VANILLAPDF_RV_FALSE);

    boolean_type contains_private_entry = VANILLAPDF_RV_TRUE;
    NewestTrailerContains(output_stream, "incremental.pdf", "VanillaTrailerMarker", &contains_private_entry);
    EXPECT_EQ(contains_private_entry, VANILLAPDF_RV_FALSE);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    bigint_type marker = 0;
    GetPageMarker(reopened, &marker);
    EXPECT_EQ(marker, 42);
}

// Writes a fixture into a memory stream
static void CreateFileFromFixture(
    const unsigned char* fixture_bytes,
    size_t fixture_length,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& stream
) {
    auto fixture_data = reinterpret_cast<string_type>(fixture_bytes);
    auto fixture_size = static_cast<size_type>(fixture_length);

    HandleGuard<BufferHandle, Buffer_Release> fixture_buffer;
    ASSERT_EQ(Buffer_CreateFromData(fixture_data, fixture_size, fixture_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InputOutputStream_CreateFromMemory(stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_WriteBuffer(stream, fixture_buffer), VANILLAPDF_ERROR_SUCCESS);
}

static void GetStreamObject(FileHandle* file, biguint_type object_number, HandleGuard<StreamObjectHandle, StreamObject_Release>& stream_object) {
    HandleGuard<ObjectHandle, Object_Release> object;
    ASSERT_EQ(File_GetIndirectObject(file, object_number, 0, object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_FromObject(object, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
}

// The decoded body of a stream
static void GetStreamBody(FileHandle* file, biguint_type object_number, std::string& body) {
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream_object;
    GetStreamObject(file, object_number, stream_object);

    HandleGuard<BufferHandle, Buffer_Release> body_buffer;
    ASSERT_EQ(StreamObject_GetBody(stream_object, body_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(body_buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    body.assign(data, size);
}

// The update holds a copy of the changed stream, while the objects its /Filter
// and /DecodeParms refer to stay only in the original bytes. The filter is
// still applied when the new body is encoded. Object 3 of the fixture is the
// stream, its body is "q Q" encoded with /ASCIIHexDecode.
static void ExpectChangedStreamIsReadBack(
    const unsigned char* fixture_bytes,
    size_t fixture_length,
    const char* fixture_name
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    CreateFileFromFixture(fixture_bytes, fixture_length, fixture_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(fixture_stream, fixture_name, file, document);

    std::string original_body;
    GetStreamBody(file, 3, original_body);
    ASSERT_EQ(original_body, "q Q");

    const std::string new_body = "0 0 m";
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream_object;
    HandleGuard<BufferHandle, Buffer_Release> new_body_buffer;
    GetStreamObject(file, 3, stream_object);
    ASSERT_EQ(Buffer_CreateFromData(new_body.data(), new_body.size(), new_body_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_SetBody(stream_object, new_body_buffer), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    std::string reopened_body;
    GetStreamBody(reopened_file, 3, reopened_body);
    EXPECT_EQ(reopened_body, new_body);
}

// /Filter 4 0 R, object 4 is the name /ASCIIHexDecode
TEST(IncrementalSave, ChangedStreamKeepsIndirectFilter) {
    ExpectChangedStreamIsReadBack(INDIRECT_STREAM_FILTER_PDF, INDIRECT_STREAM_FILTER_PDF_SIZE, "indirect-stream-filter.pdf");
}

// /Filter [4 0 R] /DecodeParms [5 0 R], object 4 is the name /ASCIIHexDecode
// and object 5 an empty dictionary
TEST(IncrementalSave, ChangedStreamKeepsIndirectFilterArrayEntries) {
    ExpectChangedStreamIsReadBack(INDIRECT_STREAM_FILTER_ARRAY_PDF, INDIRECT_STREAM_FILTER_ARRAY_PDF_SIZE, "indirect-stream-filter-array.pdf");
}

// Only the header of the stream changes, and its body is never read before
// the save. The update carries the new header and keeps the body.
TEST(IncrementalSave, ChangedHeaderOfUnreadStreamKeepsBody) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    CreateFileFromFixture(INDIRECT_STREAM_FILTER_PDF, INDIRECT_STREAM_FILTER_PDF_SIZE, fixture_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(fixture_stream, "indirect-stream-filter.pdf", file, document);

    HandleGuard<StreamObjectHandle, StreamObject_Release> stream_object;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
    GetStreamObject(file, 3, stream_object);
    ASSERT_EQ(StreamObject_GetHeader(stream_object, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    HandleGuard<ObjectHandle, Object_Release> integer_object;
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(42, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(stream_header, key, integer_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    std::string reopened_body;
    GetStreamBody(reopened_file, 3, reopened_body);
    EXPECT_EQ(reopened_body, "q Q");

    // The update carries the changed header, not only the original object
    HandleGuard<StreamObjectHandle, StreamObject_Release> reopened_stream_object;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> reopened_stream_header;
    HandleGuard<ObjectHandle, Object_Release> marker;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> marker_integer;
    GetStreamObject(reopened_file, 3, reopened_stream_object);
    ASSERT_EQ(StreamObject_GetHeader(reopened_stream_object, reopened_stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(reopened_stream_header, key, marker.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_FromObject(marker, marker_integer.out()), VANILLAPDF_ERROR_SUCCESS);

    bigint_type marker_value = 0;
    ASSERT_EQ(IntegerObject_GetIntegerValue(marker_integer, &marker_value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(marker_value, 42);
}

// Object 3 of the fixture is the page, which only an object stream holds.
// The update cannot refer into an object stream, so it writes the changed
// page as a regular object.
static void ExpectChangedPageIsReadBack(
    const unsigned char* fixture_bytes,
    size_t fixture_length,
    const char* fixture_name,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& output_stream
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    CreateFileFromFixture(fixture_bytes, fixture_length, fixture_stream);
    auto original_bytes = ReadAll(fixture_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(fixture_stream, fixture_name, file, document);
    SetPageMarker(document, 42);

    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadAll(output_stream);
    ASSERT_LT(original_bytes.size(), output_bytes.size());
    EXPECT_EQ(output_bytes.compare(0, original_bytes.size(), original_bytes), 0);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    bigint_type marker = 0;
    GetPageMarker(reopened, &marker);
    EXPECT_EQ(marker, 42);
}

// The original bytes end in a cross-reference stream, and the page tree and
// the page are in object stream 4. Reading the page through the page tree
// loads object stream 4 before the page, which must not replace the page
// of the update with its old version.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/775
TEST(IncrementalSave, ChangedObjectOfObjectStreamIsReadBack) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ExpectChangedPageIsReadBack(XREF_STREAM_OBJSTM_PDF, XREF_STREAM_OBJSTM_PDF_SIZE, "xref-stream-objstm.pdf", output_stream);
}

// Only the cross-reference stream of the hybrid file places the page (7.5.8.4).
// The /XRefStm of the original trailer describes the original section, the
// update does not copy it.
TEST(IncrementalSave, ChangedObjectOfHybridFileIsReadBack) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ExpectChangedPageIsReadBack(HYBRID_XREF_PDF, HYBRID_XREF_PDF_SIZE, "hybrid-xref.pdf", output_stream);

    boolean_type contains_xref_stream = VANILLAPDF_RV_TRUE;
    NewestTrailerContains(output_stream, "incremental.pdf", "XRefStm", &contains_xref_stream);
    EXPECT_EQ(contains_xref_stream, VANILLAPDF_RV_FALSE);
}

// Settings with the owner password "owner" and the given user password
static void CreateEncryptionSettings(
    const std::string& user_password,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length,
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release>& encryption_settings
) {
    const std::string owner_password = "owner";
    HandleGuard<BufferHandle, Buffer_Release> owner_password_buffer;
    HandleGuard<BufferHandle, Buffer_Release> user_password_buffer;
    ASSERT_EQ(Buffer_CreateFromData(owner_password.data(), owner_password.size(), owner_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(user_password.data(), user_password.size(), user_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, encryption_algorithm), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, encryption_key_length), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, owner_password_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, user_password_buffer), VANILLAPDF_ERROR_SUCCESS);
}

// Saves a new one page document encrypted with the given user password
static void CreateEncryptedDocument(
    const std::string& user_password,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_stream
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
    CreateEncryptionSettings(user_password, encryption_algorithm, encryption_key_length, encryption_settings);
    ASSERT_EQ(Document_AddEncryption(source_document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> saved_file;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_stream, "saved.pdf", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(source_document, saved_file), VANILLAPDF_ERROR_SUCCESS);
}

// A private string entry on the first page. Strings are encrypted, integers are not.
static void SetPageStringMarker(DocumentHandle* document, const char* value) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetFirstPage(document, page_dictionary);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string;
    HandleGuard<StringObjectHandle, StringObject_Release> string;
    HandleGuard<ObjectHandle, Object_Release> string_object;
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaStringMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_CreateFromDecodedString(value, literal_string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(literal_string, string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_ToObject(string, string_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, key, string_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

static void GetPageStringMarker(DocumentHandle* document, std::string& value) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetFirstPage(document, page_dictionary);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<ObjectHandle, Object_Release> marker;
    HandleGuard<StringObjectHandle, StringObject_Release> string;
    HandleGuard<BufferHandle, Buffer_Release> value_buffer;
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaStringMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(page_dictionary, key, marker.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_FromObject(marker, string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_GetValue(string, value_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(value_buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    value.assign(data, size);
}

// The document is opened without a password and nothing in it is decrypted
// before the save, so the source has not derived its key yet. The update is
// still encrypted with the key of the document.
static void ExpectEncryptedUpdateIsReadBack(
    const std::string& user_password,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateEncryptedDocument(user_password, encryption_algorithm, encryption_key_length, saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);

    if (!user_password.empty()) {
        ASSERT_EQ(File_SetEncryptionPassword(file, user_password.c_str()), VANILLAPDF_ERROR_SUCCESS);
    }

    SetPageStringMarker(document, "incremental");

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    if (!user_password.empty()) {
        ASSERT_EQ(File_SetEncryptionPassword(reopened_file, user_password.c_str()), VANILLAPDF_ERROR_SUCCESS);
    }

    std::string marker;
    GetPageStringMarker(reopened, marker);
    EXPECT_EQ(marker, "incremental");
}

TEST(IncrementalSave, EncryptedUpdateWithEmptyPassword_RC4) {
    ExpectEncryptedUpdateIsReadBack("", EncryptionAlgorithmType_RC4, 128);
}

TEST(IncrementalSave, EncryptedUpdateWithEmptyPassword_AES) {
    ExpectEncryptedUpdateIsReadBack("", EncryptionAlgorithmType_AES, 256);
}

TEST(IncrementalSave, EncryptedUpdateWithUserPassword_RC4) {
    ExpectEncryptedUpdateIsReadBack("user", EncryptionAlgorithmType_RC4, 128);
}

TEST(IncrementalSave, EncryptedUpdateWithUserPassword_AES) {
    ExpectEncryptedUpdateIsReadBack("user", EncryptionAlgorithmType_AES, 256);
}

// The original bytes keep the encryption they were written with, and the
// update cannot change it (7.6.1)
TEST(IncrementalSave, AddedEncryptionIsRefused) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);

    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
    CreateEncryptionSettings("user", EncryptionAlgorithmType_AES, 256, encryption_settings);
    ASSERT_EQ(Document_AddEncryption(document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    EXPECT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_NOT_SUPPORTED);
}

TEST(IncrementalSave, RemovedEncryptionIsRefused) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateEncryptedDocument("", EncryptionAlgorithmType_AES, 256, saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    ASSERT_EQ(Document_RemoveEncryption(document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    EXPECT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_NOT_SUPPORTED);
}

TEST(IncrementalSave, SavedFileIsNotRecovered) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateSavedDocument(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);

    boolean_type is_recovered = VANILLAPDF_RV_TRUE;
    ASSERT_EQ(File_IsRecovered(file, &is_recovered), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(is_recovered, VANILLAPDF_RV_FALSE);
}

// Writes the file of the stream into a new memory file with FileWriter_Write,
// and opens a document on the written file, as a caller that saves or signs
// an in-memory copy does
static void WriteToMemoryAndOpen(
    InputOutputStreamHandle* source_stream,
    const std::string& source_password,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& written_stream,
    HandleGuard<FileHandle, File_Release>& written_file,
    HandleGuard<DocumentHandle, Document_Release>& written_document
) {
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(source_stream, "source.pdf", source_file, source_document);

    if (!source_password.empty()) {
        ASSERT_EQ(File_SetEncryptionPassword(source_file, source_password.c_str()), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<FileWriterHandle, FileWriter_Release> writer;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(written_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(written_stream, "written.pdf", written_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, source_file, written_file), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_OpenFile(written_file, written_document.out()), VANILLAPDF_ERROR_SUCCESS);
}

static void ExpectUnchangedSaveOfWrittenFileKeepsWrittenBytes(InputOutputStreamHandle* source_stream) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> written_stream;
    HandleGuard<FileHandle, File_Release> written_file;
    HandleGuard<DocumentHandle, Document_Release> written_document;
    ASSERT_NO_FATAL_FAILURE(WriteToMemoryAndOpen(source_stream, "", written_stream, written_file, written_document));
    auto written_bytes = ReadAll(written_stream);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(written_document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadAll(output_stream);
    EXPECT_EQ(output_bytes.size(), written_bytes.size());
    EXPECT_EQ(output_bytes, written_bytes);
}

// Issue #840: the writer recorded the offset of every written entry as a
// change, so an incremental save of the written file repeated every object
TEST(IncrementalSave, UnchangedSaveOfWrittenFileKeepsWrittenBytes) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(saved_stream));
    ExpectUnchangedSaveOfWrittenFileKeepsWrittenBytes(saved_stream);
}

// The same for a file with a cross-reference stream and an object stream
TEST(IncrementalSave, UnchangedSaveOfWrittenObjectStreamFileKeepsWrittenBytes) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    ASSERT_NO_FATAL_FAILURE(CreateFileFromFixture(XREF_STREAM_OBJSTM_PDF, XREF_STREAM_OBJSTM_PDF_SIZE, fixture_stream));
    ExpectUnchangedSaveOfWrittenFileKeepsWrittenBytes(fixture_stream);
}

// Writes the file into memory, saves the written document without a change,
// then changes its page and saves it again. The unchanged save keeps the
// written bytes, and the update of the change holds only the page.
static void ExpectChangedSaveOfWrittenFileAppendsOnlyTheChange(
    InputOutputStreamHandle* source_stream,
    const std::string& password
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> written_stream;
    HandleGuard<FileHandle, File_Release> written_file;
    HandleGuard<DocumentHandle, Document_Release> written_document;
    ASSERT_NO_FATAL_FAILURE(WriteToMemoryAndOpen(source_stream, password, written_stream, written_file, written_document));
    auto written_bytes = ReadAll(written_stream);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> unchanged_stream;
    ASSERT_EQ(SaveIncremental(written_document, "unchanged.pdf", unchanged_stream), VANILLAPDF_ERROR_SUCCESS);

    auto unchanged_bytes = ReadAll(unchanged_stream);
    EXPECT_EQ(unchanged_bytes, written_bytes);

    SetPageStringMarker(written_document, "changed");

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(written_document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadAll(output_stream);
    ASSERT_LT(written_bytes.size(), output_bytes.size());
    EXPECT_EQ(output_bytes.compare(0, written_bytes.size(), written_bytes), 0);

    // The update holds one object, the page
    auto update = output_bytes.substr(written_bytes.size());
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 1u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    if (!password.empty()) {
        ASSERT_EQ(File_SetEncryptionPassword(reopened_file, password.c_str()), VANILLAPDF_ERROR_SUCCESS);
    }

    std::string marker;
    GetPageStringMarker(reopened, marker);
    EXPECT_EQ(marker, "changed");
}

// After a change of the written file, the update holds only the changed page
TEST(IncrementalSave, ChangedSaveOfWrittenFileAppendsOnlyTheChange) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(saved_stream));
    ExpectChangedSaveOfWrittenFileAppendsOnlyTheChange(saved_stream, "");
}

// The written file has a cross-reference stream and an object stream, which
// the writer rebuilds
TEST(IncrementalSave, ChangedSaveOfWrittenObjectStreamFileAppendsOnlyTheChange) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    ASSERT_NO_FATAL_FAILURE(CreateFileFromFixture(XREF_STREAM_OBJSTM_PDF, XREF_STREAM_OBJSTM_PDF_SIZE, fixture_stream));
    ExpectChangedSaveOfWrittenFileAppendsOnlyTheChange(fixture_stream, "");
}

// The written file is hybrid, a cross-reference table with /XRefStm, and the
// writer recalculates the cross-reference stream of the hybrid section
TEST(IncrementalSave, ChangedSaveOfWrittenHybridFileAppendsOnlyTheChange) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    ASSERT_NO_FATAL_FAILURE(CreateFileFromFixture(HYBRID_XREF_PDF, HYBRID_XREF_PDF_SIZE, fixture_stream));
    ExpectChangedSaveOfWrittenFileAppendsOnlyTheChange(fixture_stream, "");
}

// The written file is encrypted, and the update of the change is encrypted
// with the key of the written file
TEST(IncrementalSave, ChangedSaveOfWrittenEncryptedFileAppendsOnlyTheChange) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateEncryptedDocument("user", EncryptionAlgorithmType_AES, 256, saved_stream));
    ExpectChangedSaveOfWrittenFileAppendsOnlyTheChange(saved_stream, "user");
}

// A change of the source before the write is in the written file, and the
// written file has no change of its own. The source still records its change.
TEST(IncrementalSave, WrittenFileOfChangedSourceHoldsTheChange) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(saved_stream));
    auto saved_bytes = ReadAll(saved_stream);

    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(saved_stream, "source.pdf", source_file, source_document);
    SetPageMarker(source_document, 7);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> written_stream;
    HandleGuard<FileHandle, File_Release> written_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(written_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(written_stream, "written.pdf", written_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, source_file, written_file), VANILLAPDF_ERROR_SUCCESS);
    auto written_bytes = ReadAll(written_stream);

    HandleGuard<DocumentHandle, Document_Release> written_document;
    ASSERT_EQ(Document_OpenFile(written_file, written_document.out()), VANILLAPDF_ERROR_SUCCESS);

    bigint_type written_marker = 0;
    GetPageMarker(written_document, &written_marker);
    EXPECT_EQ(written_marker, 7);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> unchanged_stream;
    ASSERT_EQ(SaveIncremental(written_document, "unchanged.pdf", unchanged_stream), VANILLAPDF_ERROR_SUCCESS);

    auto unchanged_bytes = ReadAll(unchanged_stream);
    EXPECT_EQ(unchanged_bytes, written_bytes);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(written_stream, "written.pdf", reopened_file, reopened);

    bigint_type reopened_marker = 0;
    GetPageMarker(reopened, &reopened_marker);
    EXPECT_EQ(reopened_marker, 7);

    // The source still records its change
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_output_stream;
    ASSERT_EQ(SaveIncremental(source_document, "source-incremental.pdf", source_output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto source_output_bytes = ReadAll(source_output_stream);
    EXPECT_LT(saved_bytes.size(), source_output_bytes.size());
}

// The pages appended from another document are written, and the written file
// has no change of its own
TEST(IncrementalSave, WrittenFileOfAppendedDocumentIsUnchanged) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> target_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> appended_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(target_stream));
    ASSERT_NO_FATAL_FAILURE(CreateFileFromFixture(XREF_STREAM_OBJSTM_PDF, XREF_STREAM_OBJSTM_PDF_SIZE, appended_stream));

    HandleGuard<FileHandle, File_Release> target_file;
    HandleGuard<DocumentHandle, Document_Release> target_document;
    HandleGuard<FileHandle, File_Release> appended_file;
    HandleGuard<DocumentHandle, Document_Release> appended_document;
    OpenDocument(target_stream, "target.pdf", target_file, target_document);
    OpenDocument(appended_stream, "appended.pdf", appended_file, appended_document);
    ASSERT_EQ(Document_AppendDocument(target_document, appended_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> written_stream;
    HandleGuard<FileHandle, File_Release> written_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(written_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(written_stream, "written.pdf", written_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, target_file, written_file), VANILLAPDF_ERROR_SUCCESS);
    auto written_bytes = ReadAll(written_stream);

    HandleGuard<DocumentHandle, Document_Release> written_document;
    ASSERT_EQ(Document_OpenFile(written_file, written_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> unchanged_stream;
    ASSERT_EQ(SaveIncremental(written_document, "unchanged.pdf", unchanged_stream), VANILLAPDF_ERROR_SUCCESS);

    auto unchanged_bytes = ReadAll(unchanged_stream);
    EXPECT_EQ(unchanged_bytes, written_bytes);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(written_stream, "written.pdf", reopened_file, reopened);

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    ASSERT_EQ(Document_GetCatalog(reopened, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type page_count = 0;
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_count, 2u);
}

// A saved document whose first page carries the marker object, read from the file
static void CreateMarkedDocument(ObjectHandle* marker, HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& marked_stream) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(saved_stream));

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    ASSERT_NO_FATAL_FAILURE(OpenDocument(saved_stream, "saved.pdf", file, document));

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_NO_FATAL_FAILURE(GetFirstPage(document, page_dictionary));
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, key, marker, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SaveIncremental(document, "marked.pdf", marked_stream), VANILLAPDF_ERROR_SUCCESS);
}

static void FindPageMarker(DocumentHandle* document, HandleGuard<ObjectHandle, Object_Release>& marker) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> key;
    ASSERT_NO_FATAL_FAILURE(GetFirstPage(document, page_dictionary));
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(page_dictionary, key, marker.out()), VANILLAPDF_ERROR_SUCCESS);
}

// An integer read from the file and changed in place, without a new object
// in its place, is part of the update.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/842
TEST(IncrementalSave, IntegerChangedInPlaceIsSaved) {
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    HandleGuard<ObjectHandle, Object_Release> integer_object;
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(41, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> marked_stream;
    ASSERT_NO_FATAL_FAILURE(CreateMarkedDocument(integer_object, marked_stream));
    auto marked_bytes = ReadAll(marked_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<ObjectHandle, Object_Release> marker;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> marker_integer;
    ASSERT_NO_FATAL_FAILURE(OpenDocument(marked_stream, "marked.pdf", file, document));
    ASSERT_NO_FATAL_FAILURE(FindPageMarker(document, marker));
    ASSERT_EQ(IntegerObject_FromObject(marker, marker_integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_SetIntegerValue(marker_integer, 42), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadAll(output_stream);
    auto update = GetUpdate(marked_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 1u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    ASSERT_NO_FATAL_FAILURE(OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened));

    bigint_type value = 0;
    ASSERT_NO_FATAL_FAILURE(GetPageMarker(reopened, &value));
    EXPECT_EQ(value, 42);
}

// The same for a real number.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/842
TEST(IncrementalSave, RealChangedInPlaceIsSaved) {
    HandleGuard<RealObjectHandle, RealObject_Release> real;
    HandleGuard<ObjectHandle, Object_Release> real_object;
    ASSERT_EQ(RealObject_CreateFromData(1.5, 1, real.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_ToObject(real, real_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> marked_stream;
    ASSERT_NO_FATAL_FAILURE(CreateMarkedDocument(real_object, marked_stream));
    auto marked_bytes = ReadAll(marked_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<ObjectHandle, Object_Release> marker;
    HandleGuard<RealObjectHandle, RealObject_Release> marker_real;
    ASSERT_NO_FATAL_FAILURE(OpenDocument(marked_stream, "marked.pdf", file, document));
    ASSERT_NO_FATAL_FAILURE(FindPageMarker(document, marker));
    ASSERT_EQ(RealObject_FromObject(marker, marker_real.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_SetValue(marker_real, 2.5), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadAll(output_stream);
    auto update = GetUpdate(marked_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 1u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    HandleGuard<ObjectHandle, Object_Release> reopened_marker;
    HandleGuard<RealObjectHandle, RealObject_Release> reopened_real;
    ASSERT_NO_FATAL_FAILURE(OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened));
    ASSERT_NO_FATAL_FAILURE(FindPageMarker(reopened, reopened_marker));
    ASSERT_EQ(RealObject_FromObject(reopened_marker, reopened_real.out()), VANILLAPDF_ERROR_SUCCESS);

    real_type value = 0;
    ASSERT_EQ(RealObject_GetValue(reopened_real, &value), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(value, 2.5);
}

// A real read as an integer is a new integer object that shares the value
// with the real in the page. A change through the integer changes the real,
// and the update holds the page.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/842
TEST(IncrementalSave, RealChangedAsIntegerIsSaved) {
    HandleGuard<RealObjectHandle, RealObject_Release> real;
    HandleGuard<ObjectHandle, Object_Release> real_object;
    ASSERT_EQ(RealObject_CreateFromData(1.5, 1, real.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(RealObject_ToObject(real, real_object.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> marked_stream;
    ASSERT_NO_FATAL_FAILURE(CreateMarkedDocument(real_object, marked_stream));
    auto marked_bytes = ReadAll(marked_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<ObjectHandle, Object_Release> marker;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> marker_integer;
    ASSERT_NO_FATAL_FAILURE(OpenDocument(marked_stream, "marked.pdf", file, document));
    ASSERT_NO_FATAL_FAILURE(FindPageMarker(document, marker));
    ASSERT_EQ(IntegerObject_FromObject(marker, marker_integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_SetIntegerValue(marker_integer, 7), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadAll(output_stream);
    auto update = GetUpdate(marked_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 1u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    ASSERT_NO_FATAL_FAILURE(OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened));

    bigint_type value = 0;
    ASSERT_NO_FATAL_FAILURE(GetPageMarker(reopened, &value));
    EXPECT_EQ(value, 7);
}

} // namespace incremental_save
