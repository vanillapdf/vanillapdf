#include "unittest.h"
#include "handle_guard.h"

#include <string>

namespace file_writer {

// Name of the page dictionary entry that references the test stream
static const char* TEST_STREAM_KEY = "TestStream";

// Name of the page dictionary entry that references the placeholder object
static const char* PLACEHOLDER_KEY = "Placeholder";

// User password of the encrypted test documents
static const std::string USER_PASSWORD = "user";

// Creates a one page document with a FlateDecode stream referenced
// from the page dictionary, and saves it into the given memory stream.
// The stream body is written compressed, so that the saved file holds
// raw data that differs from the decoded contents.
//
// The page also references a placeholder object, created before the stream.
// Removing the placeholder lets a later save give the stream a lower object number.
//
// With an encryption algorithm other than EncryptionAlgorithmType_None,
// the document is encrypted with the given user password.
static void SaveDocumentWithStream(
    const std::string& contents,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream,
    EncryptionAlgorithmType encryption_algorithm = EncryptionAlgorithmType_None,
    integer_type encryption_key_length = 0,
    const std::string& user_password = USER_PASSWORD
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

    // Create the placeholder object before the stream, so that it gets a lower object number
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> placeholder;
    HandleGuard<ObjectHandle, Object_Release> placeholder_object;
    HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> placeholder_entry;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> placeholder_reference;
    HandleGuard<ObjectHandle, Object_Release> placeholder_reference_object;
    HandleGuard<NameObjectHandle, NameObject_Release> placeholder_key;

    ASSERT_EQ(DictionaryObject_Create(placeholder.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_ToObject(placeholder, placeholder_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_AllocateNewEntry(file, placeholder_entry.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefUsedEntry_SetReference(placeholder_entry, placeholder_object), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(IndirectReferenceObject_Create(placeholder_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(placeholder_reference, placeholder_object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_ToObject(placeholder_reference, placeholder_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString(PLACEHOLDER_KEY, placeholder_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, placeholder_key, placeholder_reference_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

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

    if (encryption_algorithm != EncryptionAlgorithmType_None) {
        HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
        HandleGuard<BufferHandle, Buffer_Release> user_password_buffer;
        HandleGuard<BufferHandle, Buffer_Release> owner_password_buffer;

        ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, encryption_algorithm), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, encryption_key_length), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Buffer_CreateFromData(user_password.data(), user_password.size(), user_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Buffer_CreateFromData(USER_PASSWORD.data(), USER_PASSWORD.size(), owner_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, user_password_buffer), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, owner_password_buffer), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_AddEncryption(document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);
    }

    // Save the document
    HandleGuard<FileHandle, File_Release> saved_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_io_stream, "saved", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(document, saved_file), VANILLAPDF_ERROR_SUCCESS);
}

// Opens the document in the memory stream. An encrypted document is opened with
// the given user password, and with the default empty password when it is empty.
static void OpenDocument(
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
static void GetLastPageDictionary(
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

// Opens the document in the memory stream and verifies that the stream
// referenced from its last page decodes to the expected contents.
static void ExpectLastPageStream(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    const std::string& expected,
    const std::string& user_password = USER_PASSWORD
) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;

    OpenDocument(io_stream, "verify", file, document, user_password);
    GetLastPageDictionary(document, page_dictionary);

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

// Issue #714: an encrypted stream can be decrypted only with the key of its own
// object number. A stream that was not read before the save kept its original
// encrypted bytes under a new object number, so it could not be decrypted.
static void ExpectRenumberedEncryptedStream(EncryptionAlgorithmType encryption_algorithm, integer_type encryption_key_length) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Encrypted stream that was never read) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_io_stream;
    SaveDocumentWithStream(contents, source_io_stream, encryption_algorithm, encryption_key_length);

    // Reopen the encrypted document and do not touch the stream
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(source_io_stream, "source", source_file, source_document);

    // The save removes the unreferenced placeholder and gives the stream its object number
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> placeholder_key;
    boolean_type removed = VANILLAPDF_RV_FALSE;

    GetLastPageDictionary(source_document, page_dictionary);
    ASSERT_EQ(NameObject_CreateFromEncodedString(PLACEHOLDER_KEY, placeholder_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Remove(page_dictionary, placeholder_key, &removed), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(removed, VANILLAPDF_RV_TRUE);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    HandleGuard<FileHandle, File_Release> destination_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_io_stream, "destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(source_document, destination_file), VANILLAPDF_ERROR_SUCCESS);

    ExpectLastPageStream(destination_io_stream, contents);
}

TEST(FileWriter, WritesRenumberedEncryptedStreamsThatWereNotRead_RC4) {
    ExpectRenumberedEncryptedStream(EncryptionAlgorithmType_RC4, 128);
}

TEST(FileWriter, WritesRenumberedEncryptedStreamsThatWereNotRead_AES) {
    ExpectRenumberedEncryptedStream(EncryptionAlgorithmType_AES, 128);
}

// A document opened with the default empty password derives its key only when
// it decrypts something for the first time. The source is saved before that,
// and the destination still has to be encrypted with the key of the source.
static void ExpectEncryptedSaveWithEmptyPassword(EncryptionAlgorithmType encryption_algorithm, integer_type encryption_key_length) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Encrypted stream that was never read) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_io_stream;
    SaveDocumentWithStream(contents, source_io_stream, encryption_algorithm, encryption_key_length, "");

    // Reopen the encrypted document without a password and do not read anything
    HandleGuard<FileHandle, File_Release> source_file;
    ASSERT_EQ(File_OpenStream(source_io_stream, "source", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(source_file), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    HandleGuard<FileHandle, File_Release> destination_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_io_stream, "destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, source_file, destination_file), VANILLAPDF_ERROR_SUCCESS);

    ExpectLastPageStream(destination_io_stream, contents, "");
}

TEST(FileWriter, WritesEncryptedDocumentOpenedWithEmptyPassword_RC4) {
    ExpectEncryptedSaveWithEmptyPassword(EncryptionAlgorithmType_RC4, 128);
}

TEST(FileWriter, WritesEncryptedDocumentOpenedWithEmptyPassword_AES) {
    ExpectEncryptedSaveWithEmptyPassword(EncryptionAlgorithmType_AES, 256);
}

// Issue #724: an object that failed to clone during a save stayed in memory,
// together with every object it held. The save clones a stream that was not read
// and loads its body. A negative length makes the load fail inside the clone.
TEST(FileWriter, FailedSaveReleasesAllObjects) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Stream that fails to load) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocumentWithStream(contents, saved_io_stream);

    bigint_type baseline = 0;
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&baseline), VANILLAPDF_ERROR_SUCCESS);

    {
        HandleGuard<FileHandle, File_Release> source_file;
        HandleGuard<DocumentHandle, Document_Release> source_document;
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;

        OpenDocument(saved_io_stream, "source", source_file, source_document);
        GetLastPageDictionary(source_document, page_dictionary);

        // Get the stream, but do not read its body
        HandleGuard<NameObjectHandle, NameObject_Release> stream_key;
        HandleGuard<ObjectHandle, Object_Release> stream_reference_object;
        HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> stream_reference;
        HandleGuard<ObjectHandle, Object_Release> stream_object;
        HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;

        ASSERT_EQ(NameObject_CreateFromEncodedString(TEST_STREAM_KEY, stream_key.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_Find(page_dictionary, stream_key, stream_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_FromObject(stream_reference_object, stream_reference.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(stream_reference, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StreamObject_FromObject(stream_object, stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StreamObject_GetHeader(stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);

        // A negative length cannot be converted to a size, so loading the body throws
        HandleGuard<IntegerObjectHandle, IntegerObject_Release> invalid_length;
        HandleGuard<ObjectHandle, Object_Release> invalid_length_object;

        ASSERT_EQ(IntegerObject_CreateFromIntegerValue(-1, invalid_length.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IntegerObject_ToObject(invalid_length, invalid_length_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_InsertConst(stream_header, NameConstant_Length, invalid_length_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

        HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
        HandleGuard<FileHandle, File_Release> destination_file;

        ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(destination_io_stream, "destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_NE(Document_SaveFile(source_document, destination_file), VANILLAPDF_ERROR_SUCCESS);
    }

    bigint_type after_release = 0;
    ASSERT_EQ(ObjectDiagnostics_GetActiveObjectCount(&after_release), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(after_release, baseline);
}

} // namespace file_writer
