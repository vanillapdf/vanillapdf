#include "unittest.h"
#include "handle_guard.h"

#include <string>

namespace file_writer {

// Name of the page dictionary entry that references the test stream
static const char* TEST_STREAM_KEY = "TestStream";

// Creates a one page document with a FlateDecode stream referenced
// from the page dictionary, and saves it into the given memory stream.
// The stream body is written compressed, so that the saved file holds
// raw data that differs from the decoded contents.
static void SaveDocumentWithStream(
    const std::string& contents,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "source", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> pages;
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;

    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, pages.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(document, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(pages, page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    // Create the stream with a compression filter
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
    HandleGuard<BufferHandle, Buffer_Release> body;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_key;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_value;
    HandleGuard<ObjectHandle, Object_Release> filter_value_object;

    ASSERT_EQ(StreamObject_Create(stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(contents.data(), contents.size(), body.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_SetBody(stream, body), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(StreamObject_GetHeader(stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("Filter", filter_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("FlateDecode", filter_value.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(filter_value, filter_value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(stream_header, filter_key, filter_value_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    // Streams are always indirect objects
    HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> stream_entry;
    HandleGuard<ObjectHandle, Object_Release> stream_object;

    ASSERT_EQ(File_AllocateNewEntry(file, stream_entry.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_ToObject(stream, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefUsedEntry_SetReference(stream_entry, stream_object), VANILLAPDF_ERROR_SUCCESS);

    // Reference the stream from the page, so that it is reachable
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> stream_reference;
    HandleGuard<ObjectHandle, Object_Release> stream_reference_object;
    HandleGuard<NameObjectHandle, NameObject_Release> stream_key;

    ASSERT_EQ(IndirectReferenceObject_Create(stream_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(stream_reference, stream_object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_ToObject(stream_reference, stream_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString(TEST_STREAM_KEY, stream_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, stream_key, stream_reference_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    // Save the document
    HandleGuard<FileHandle, File_Release> saved_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_io_stream, "saved", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(document, saved_file), VANILLAPDF_ERROR_SUCCESS);
}

// Opens the document in the memory stream and verifies that the stream
// referenced from its last page decodes to the expected contents.
static void ExpectLastPageStream(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    const std::string& expected
) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;

    ASSERT_EQ(File_OpenStream(io_stream, "verify", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> pages;
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;

    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, pages.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type page_count = 0;
    ASSERT_EQ(PageTree_GetPageCount(pages, &page_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_GE(page_count, 1u);

    ASSERT_EQ(PageTree_GetPage(pages, page_count, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> stream_key;
    HandleGuard<ObjectHandle, Object_Release> stream_reference_object;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> stream_reference;
    HandleGuard<ObjectHandle, Object_Release> stream_object;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    HandleGuard<BufferHandle, Buffer_Release> body;

    ASSERT_EQ(NameObject_CreateFromEncodedString(TEST_STREAM_KEY, stream_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(page_dictionary, stream_key, stream_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(stream_reference_object, stream_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(stream_reference, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_FromObject(stream_object, stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_GetBody(stream, body.out()), VANILLAPDF_ERROR_SUCCESS);

    // Buffer data carries no null terminator
    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(body, &data, &size), VANILLAPDF_ERROR_SUCCESS);

    std::string actual(data, size);
    EXPECT_EQ(actual, expected);
}

// Issue #662: a stream that was not read before the write lost its body,
// because the clone loaded it lazily from the destination file.
TEST(FileWriter, WritesStreamsThatWereNotRead) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Stream that was never read) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocumentWithStream(contents, saved_io_stream);

    // Reopen the saved document and do not touch the stream
    HandleGuard<FileHandle, File_Release> source_file;
    ASSERT_EQ(File_OpenStream(saved_io_stream, "source", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(source_file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    HandleGuard<FileHandle, File_Release> destination_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_io_stream, "destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, source_file, destination_file), VANILLAPDF_ERROR_SUCCESS);

    ExpectLastPageStream(destination_io_stream, contents);
}

// Appending a document clones its objects into the target file, the same
// pattern as in issue #662. A stream that was not read must keep its own body,
// and not read bytes of the target file at the offset of the source file.
TEST(FileWriter, AppendDocumentCopiesStreamsThatWereNotRead) {
    const std::string target_contents = "BT /F1 12 Tf 72 712 Td (Target document stream with some length) Tj ET";
    const std::string appended_contents = "BT /F1 12 Tf 72 712 Td (Appended stream that was never read) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> target_io_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> appended_io_stream;

    SaveDocumentWithStream(target_contents, target_io_stream);
    SaveDocumentWithStream(appended_contents, appended_io_stream);

    // Reopen both documents and do not touch their streams
    HandleGuard<FileHandle, File_Release> target_file;
    HandleGuard<DocumentHandle, Document_Release> target_document;
    HandleGuard<FileHandle, File_Release> appended_file;
    HandleGuard<DocumentHandle, Document_Release> appended_document;

    ASSERT_EQ(File_OpenStream(target_io_stream, "target", target_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(target_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(target_file, target_document.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(File_OpenStream(appended_io_stream, "appended", appended_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(appended_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(appended_file, appended_document.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_AppendDocument(target_document, appended_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    HandleGuard<FileHandle, File_Release> destination_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_io_stream, "destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(target_document, destination_file), VANILLAPDF_ERROR_SUCCESS);

    ExpectLastPageStream(destination_io_stream, appended_contents);
}

} // namespace file_writer
