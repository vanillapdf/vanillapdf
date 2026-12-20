#ifndef _VANILLAPDF_UNITTEST_TEST_DOCUMENT_H
#define _VANILLAPDF_UNITTEST_TEST_DOCUMENT_H

#include "unittest.h"
#include "handle_guard.h"

#include <string>

// Helpers for the tests that save a document with a test stream and open it again
namespace test_document {

// Name of the page dictionary entry that references the test stream
static const char* TEST_STREAM_KEY = "TestStream";

// User and owner password of the encrypted test documents
static const std::string USER_PASSWORD = "user";

// Opens the document in the memory stream. An encrypted document is opened with
// the given user password, and with the default empty password when it is empty.
inline void OpenDocument(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    const char* name,
    HandleGuard<FileHandle, File_Release>& file,
    HandleGuard<DocumentHandle, Document_Release>& document,
    const std::string& user_password = USER_PASSWORD
) {
    ASSERT_EQ(File_OpenStream(io_stream, name, file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(File_IsEncrypted(file, &is_encrypted), VANILLAPDF_ERROR_SUCCESS);

    if (is_encrypted == VANILLAPDF_RV_TRUE && !user_password.empty()) {
        ASSERT_EQ(File_SetEncryptionPassword(file, user_password.c_str()), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(Document_OpenFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Gets the dictionary of the last page of the document
inline void GetLastPageDictionary(
    DocumentHandle* document,
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& page_dictionary
) {
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> pages;
    HandleGuard<PageObjectHandle, PageObject_Release> page;

    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, pages.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type page_count = 0;
    ASSERT_EQ(PageTree_GetPageCount(pages, &page_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_GE(page_count, 1u);

    ASSERT_EQ(PageTree_GetPage(pages, page_count, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Gets the stream that the last page references with TEST_STREAM_KEY
inline void GetLastPageStream(
    DocumentHandle* document,
    HandleGuard<StreamObjectHandle, StreamObject_Release>& stream
) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetLastPageDictionary(document, page_dictionary);

    HandleGuard<NameObjectHandle, NameObject_Release> stream_key;
    HandleGuard<ObjectHandle, Object_Release> stream_reference_object;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> stream_reference;
    HandleGuard<ObjectHandle, Object_Release> stream_object;

    ASSERT_EQ(NameObject_CreateFromEncodedString(TEST_STREAM_KEY, stream_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(page_dictionary, stream_key, stream_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(stream_reference_object, stream_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(stream_reference, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_FromObject(stream_object, stream.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Opens the document in the memory stream and verifies that the stream
// referenced from its last page decodes to the expected contents.
inline void ExpectLastPageStream(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    const std::string& expected,
    const std::string& user_password = USER_PASSWORD
) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    HandleGuard<BufferHandle, Buffer_Release> body;

    OpenDocument(io_stream, "verify", file, document, user_password);
    GetLastPageStream(document, stream);
    ASSERT_EQ(StreamObject_GetBody(stream, body.out()), VANILLAPDF_ERROR_SUCCESS);

    // Buffer data carries no null terminator
    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(body, &data, &size), VANILLAPDF_ERROR_SUCCESS);

    std::string actual(data, size);
    EXPECT_EQ(actual, expected);
}

} // test_document

#endif /* _VANILLAPDF_UNITTEST_TEST_DOCUMENT_H */
