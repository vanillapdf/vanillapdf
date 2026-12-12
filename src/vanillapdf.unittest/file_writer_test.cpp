#include "unittest.h"
#include "handle_guard.h"

#include <iterator>
#include <string>
#include <vector>

namespace file_writer {

// Name of the page dictionary entry that references the test stream
static const char* TEST_STREAM_KEY = "TestStream";

// Name of the page dictionary entry that references the second test stream
static const char* SECOND_STREAM_KEY = "SecondStream";

// Name of the page dictionary entry that references the placeholder object
static const char* PLACEHOLDER_KEY = "Placeholder";

// User password of the encrypted test documents
static const std::string USER_PASSWORD = "user";

// Creates a FlateDecode stream with the given contents in the file,
// and references it from the page dictionary under the given key
static void InsertStream(
    FileHandle* file,
    DictionaryObjectHandle* page_dictionary,
    const char* key,
    const std::string& contents
) {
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
    ASSERT_EQ(NameObject_CreateFromEncodedString(key, stream_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, stream_key, stream_reference_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

// Creates a one page document with FlateDecode streams referenced
// from the page dictionary, and saves it into the given memory stream.
// The stream bodies are written compressed, so that the saved file holds
// raw data that differs from the decoded contents.
//
// The page also references a placeholder object, created before the streams.
// Removing the placeholder lets a later save give the streams lower object numbers.
//
// With an encryption algorithm other than EncryptionAlgorithmType_None,
// the document is encrypted with USER_PASSWORD.
//
// The page references one stream for each item of the contents:
// the first under TEST_STREAM_KEY, the second under SECOND_STREAM_KEY.
static void SaveDocumentWithStreams(
    const std::vector<std::string>& stream_contents,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length
) {
    const char* stream_keys[] = { TEST_STREAM_KEY, SECOND_STREAM_KEY };
    ASSERT_LE(stream_contents.size(), std::size(stream_keys));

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

    for (size_t index = 0; index < stream_contents.size(); index += 1) {
        InsertStream(file, page_dictionary, stream_keys[index], stream_contents[index]);
    }

    if (encryption_algorithm != EncryptionAlgorithmType_None) {
        HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
        HandleGuard<BufferHandle, Buffer_Release> password;

        ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, encryption_algorithm), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, encryption_key_length), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Buffer_CreateFromData(USER_PASSWORD.data(), USER_PASSWORD.size(), password.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, password), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, password), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_AddEncryption(document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);
    }

    // Save the document. Equal streams stay apart,
    // so that the tests of the duplicate removal start from a file that has duplicates.
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_io_stream, "saved", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_SetRemoveDuplicateObjectsFlag(writer, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, file, saved_file), VANILLAPDF_ERROR_SUCCESS);
}

// Saves a document whose page references one stream with the contents under TEST_STREAM_KEY
static void SaveDocumentWithStream(
    const std::string& contents,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream,
    EncryptionAlgorithmType encryption_algorithm = EncryptionAlgorithmType_None,
    integer_type encryption_key_length = 0
) {
    std::vector<std::string> stream_contents;
    stream_contents.push_back(contents);

    SaveDocumentWithStreams(stream_contents, saved_io_stream, encryption_algorithm, encryption_key_length);
}

// Saves a document whose page references two streams,
// the first under TEST_STREAM_KEY and the second under SECOND_STREAM_KEY
static void SaveDocumentWithTwoStreams(
    const std::string& first_contents,
    const std::string& second_contents,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream
) {
    std::vector<std::string> stream_contents;
    stream_contents.push_back(first_contents);
    stream_contents.push_back(second_contents);

    SaveDocumentWithStreams(stream_contents, saved_io_stream, EncryptionAlgorithmType_None, 0);
}

// Opens the document in the memory stream. An encrypted document is opened with USER_PASSWORD.
static void OpenDocument(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    const char* name,
    HandleGuard<FileHandle, File_Release>& file,
    HandleGuard<DocumentHandle, Document_Release>& document
) {
    ASSERT_EQ(File_OpenStream(io_stream, name, file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(File_IsEncrypted(file, &is_encrypted), VANILLAPDF_ERROR_SUCCESS);

    if (is_encrypted == VANILLAPDF_RV_TRUE) {
        ASSERT_EQ(File_SetEncryptionPassword(file, USER_PASSWORD.c_str()), VANILLAPDF_ERROR_SUCCESS);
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
    const std::string& expected
) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;

    OpenDocument(io_stream, "verify", file, document);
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

// Sets one flag of the writer
typedef error_type (CALLING_CONVENTION *FileWriterFlagSetter)(FileWriterHandle* handle, boolean_type value);

// Writes the source file into a new memory stream with FileWriter_Write,
// after the setter sets its flag to the given value. The other flags keep their defaults.
static void WriteWithFlag(
    FileHandle* source_file,
    FileWriterFlagSetter setter,
    boolean_type value,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& destination_io_stream
) {
    HandleGuard<FileHandle, File_Release> destination_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_io_stream, "destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(setter(writer, value), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, source_file, destination_file), VANILLAPDF_ERROR_SUCCESS);
}

// Gets the object number that the entry of the page dictionary references
static void GetReferencedObjectNumber(
    DictionaryObjectHandle* page_dictionary,
    const char* key,
    biguint_type& object_number
) {
    HandleGuard<NameObjectHandle, NameObject_Release> name;
    HandleGuard<ObjectHandle, Object_Release> reference_object;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> reference;

    ASSERT_EQ(NameObject_CreateFromEncodedString(key, name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(page_dictionary, name, reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(reference_object, reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObjectNumber(reference, &object_number), VANILLAPDF_ERROR_SUCCESS);
}

// Opens the document in the memory stream and gets the object number
// that the entry of its last page references
static void GetSavedObjectNumber(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    const char* key,
    biguint_type& object_number
) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;

    OpenDocument(io_stream, "verify", file, document);
    GetLastPageDictionary(document, page_dictionary);
    GetReferencedObjectNumber(page_dictionary, key, object_number);
}

// Counts the cross-reference sections of the file in the memory stream,
// and their entries that are in use and that are free.
// The head of the free list (object 0) is not counted.
static void CountXrefEntries(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    size_type& section_count,
    size_type& used_entry_count,
    size_type& free_entry_count
) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> chain_iterator;

    ASSERT_EQ(File_OpenStream(io_stream, "count", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, chain_iterator.out()), VANILLAPDF_ERROR_SUCCESS);

    section_count = 0;
    used_entry_count = 0;
    free_entry_count = 0;

    for (;;) {
        boolean_type chain_valid = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(XrefChainIterator_IsValid(chain_iterator, &chain_valid), VANILLAPDF_ERROR_SUCCESS);
        if (chain_valid != VANILLAPDF_RV_TRUE) {
            break;
        }

        HandleGuard<XrefHandle, Xref_Release> xref;
        HandleGuard<XrefIteratorHandle, XrefIterator_Release> xref_iterator;

        ASSERT_EQ(XrefChainIterator_GetValue(chain_iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Xref_GetIterator(xref, xref_iterator.out()), VANILLAPDF_ERROR_SUCCESS);
        section_count += 1;

        for (;;) {
            boolean_type xref_valid = VANILLAPDF_RV_FALSE;
            ASSERT_EQ(XrefIterator_IsValid(xref_iterator, &xref_valid), VANILLAPDF_ERROR_SUCCESS);
            if (xref_valid != VANILLAPDF_RV_TRUE) {
                break;
            }

            HandleGuard<XrefEntryHandle, XrefEntry_Release> entry;
            biguint_type object_number = 0;
            boolean_type in_use = VANILLAPDF_RV_FALSE;

            ASSERT_EQ(XrefIterator_GetValue(xref_iterator, entry.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(XrefEntry_GetObjectNumber(entry, &object_number), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(XrefEntry_InUse(entry, &in_use), VANILLAPDF_ERROR_SUCCESS);

            if (in_use == VANILLAPDF_RV_TRUE) {
                used_entry_count += 1;
            }

            if (in_use != VANILLAPDF_RV_TRUE && object_number != 0) {
                free_entry_count += 1;
            }

            ASSERT_EQ(XrefIterator_Next(xref_iterator), VANILLAPDF_ERROR_SUCCESS);
        }

        ASSERT_EQ(XrefChainIterator_Next(chain_iterator), VANILLAPDF_ERROR_SUCCESS);
    }
}

// Opens the document in the memory stream and removes the placeholder from its last page,
// so that nothing references the placeholder object anymore
static void OpenWithoutPlaceholder(
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    HandleGuard<FileHandle, File_Release>& file,
    HandleGuard<DocumentHandle, Document_Release>& document
) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> placeholder_key;
    boolean_type removed = VANILLAPDF_RV_FALSE;

    OpenDocument(io_stream, "source", file, document);
    GetLastPageDictionary(document, page_dictionary);
    ASSERT_EQ(NameObject_CreateFromEncodedString(PLACEHOLDER_KEY, placeholder_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Remove(page_dictionary, placeholder_key, &removed), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(removed, VANILLAPDF_RV_TRUE);
}

TEST(FileWriter, CleanUpFlagsAreOnByDefault) {
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type merge_xrefs = VANILLAPDF_RV_FALSE;
    boolean_type remove_unreferenced = VANILLAPDF_RV_FALSE;
    boolean_type remove_duplicate = VANILLAPDF_RV_FALSE;
    boolean_type remove_freed = VANILLAPDF_RV_FALSE;
    boolean_type squash_table_space = VANILLAPDF_RV_FALSE;

    ASSERT_EQ(FileWriter_GetMergeXrefsFlag(writer, &merge_xrefs), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_GetRemoveUnreferencedObjectsFlag(writer, &remove_unreferenced), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_GetRemoveDuplicateObjectsFlag(writer, &remove_duplicate), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_GetRemoveFreedObjectsFlag(writer, &remove_freed), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_GetSquashTableSpaceFlag(writer, &squash_table_space), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(merge_xrefs, VANILLAPDF_RV_TRUE);
    EXPECT_EQ(remove_unreferenced, VANILLAPDF_RV_TRUE);
    EXPECT_EQ(remove_duplicate, VANILLAPDF_RV_TRUE);
    EXPECT_EQ(remove_freed, VANILLAPDF_RV_TRUE);
    EXPECT_EQ(squash_table_space, VANILLAPDF_RV_TRUE);
}

TEST(FileWriter, CleanUpFlagsCanBeTurnedOff) {
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(FileWriter_SetMergeXrefsFlag(writer, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_SetRemoveUnreferencedObjectsFlag(writer, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_SetRemoveDuplicateObjectsFlag(writer, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_SetRemoveFreedObjectsFlag(writer, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_SetSquashTableSpaceFlag(writer, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);

    boolean_type merge_xrefs = VANILLAPDF_RV_TRUE;
    boolean_type remove_unreferenced = VANILLAPDF_RV_TRUE;
    boolean_type remove_duplicate = VANILLAPDF_RV_TRUE;
    boolean_type remove_freed = VANILLAPDF_RV_TRUE;
    boolean_type squash_table_space = VANILLAPDF_RV_TRUE;

    ASSERT_EQ(FileWriter_GetMergeXrefsFlag(writer, &merge_xrefs), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_GetRemoveUnreferencedObjectsFlag(writer, &remove_unreferenced), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_GetRemoveDuplicateObjectsFlag(writer, &remove_duplicate), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_GetRemoveFreedObjectsFlag(writer, &remove_freed), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_GetSquashTableSpaceFlag(writer, &squash_table_space), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(merge_xrefs, VANILLAPDF_RV_FALSE);
    EXPECT_EQ(remove_unreferenced, VANILLAPDF_RV_FALSE);
    EXPECT_EQ(remove_duplicate, VANILLAPDF_RV_FALSE);
    EXPECT_EQ(remove_freed, VANILLAPDF_RV_FALSE);
    EXPECT_EQ(squash_table_space, VANILLAPDF_RV_FALSE);
}

TEST(FileWriter, RemoveUnreferencedObjectsFlag) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Stream next to an unreferenced object) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_io_stream;
    SaveDocumentWithStream(contents, source_io_stream);

    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenWithoutPlaceholder(source_io_stream, source_file, source_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> removed_io_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> kept_io_stream;

    WriteWithFlag(source_file, FileWriter_SetRemoveUnreferencedObjectsFlag, VANILLAPDF_RV_TRUE, removed_io_stream);
    WriteWithFlag(source_file, FileWriter_SetRemoveUnreferencedObjectsFlag, VANILLAPDF_RV_FALSE, kept_io_stream);

    size_type removed_section_count = 0;
    size_type removed_used_count = 0;
    size_type removed_free_count = 0;
    size_type kept_section_count = 0;
    size_type kept_used_count = 0;
    size_type kept_free_count = 0;

    CountXrefEntries(removed_io_stream, removed_section_count, removed_used_count, removed_free_count);
    CountXrefEntries(kept_io_stream, kept_section_count, kept_used_count, kept_free_count);

    // The placeholder object is the only difference
    EXPECT_EQ(kept_used_count, removed_used_count + 1);

    ExpectLastPageStream(removed_io_stream, contents);
    ExpectLastPageStream(kept_io_stream, contents);
}

TEST(FileWriter, SquashTableSpaceFlag) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Stream after a removed object) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_io_stream;
    SaveDocumentWithStream(contents, source_io_stream);

    biguint_type source_object_number = 0;
    GetSavedObjectNumber(source_io_stream, TEST_STREAM_KEY, source_object_number);

    // The placeholder has a lower object number than the stream, its removal leaves a gap
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenWithoutPlaceholder(source_io_stream, source_file, source_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> squashed_io_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> kept_io_stream;

    WriteWithFlag(source_file, FileWriter_SetSquashTableSpaceFlag, VANILLAPDF_RV_TRUE, squashed_io_stream);
    WriteWithFlag(source_file, FileWriter_SetSquashTableSpaceFlag, VANILLAPDF_RV_FALSE, kept_io_stream);

    biguint_type squashed_object_number = 0;
    biguint_type kept_object_number = 0;

    GetSavedObjectNumber(squashed_io_stream, TEST_STREAM_KEY, squashed_object_number);
    GetSavedObjectNumber(kept_io_stream, TEST_STREAM_KEY, kept_object_number);

    EXPECT_LT(squashed_object_number, source_object_number);
    EXPECT_EQ(kept_object_number, source_object_number);

    ExpectLastPageStream(squashed_io_stream, contents);
    ExpectLastPageStream(kept_io_stream, contents);
}

TEST(FileWriter, RemoveFreedObjectsFlag) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Stream that frees its duplicate) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_io_stream;
    SaveDocumentWithTwoStreams(contents, contents, source_io_stream);

    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(source_io_stream, "source", source_file, source_document);

    // The removal of the duplicate stream frees its entry.
    // Keep the object numbers, so that the free entry is not numbered away.
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> removed_io_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> kept_io_stream;

    for (int pass = 0; pass < 2; pass += 1) {
        boolean_type remove_freed = (pass == 0) ? VANILLAPDF_RV_TRUE : VANILLAPDF_RV_FALSE;
        auto& destination_io_stream = (pass == 0) ? removed_io_stream : kept_io_stream;

        HandleGuard<FileHandle, File_Release> destination_file;
        HandleGuard<FileWriterHandle, FileWriter_Release> writer;

        ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(File_CreateStream(destination_io_stream, "destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FileWriter_SetSquashTableSpaceFlag(writer, VANILLAPDF_RV_FALSE), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FileWriter_SetRemoveFreedObjectsFlag(writer, remove_freed), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(FileWriter_Write(writer, source_file, destination_file), VANILLAPDF_ERROR_SUCCESS);
    }

    size_type removed_section_count = 0;
    size_type removed_used_count = 0;
    size_type removed_free_count = 0;
    size_type kept_section_count = 0;
    size_type kept_used_count = 0;
    size_type kept_free_count = 0;

    CountXrefEntries(removed_io_stream, removed_section_count, removed_used_count, removed_free_count);
    CountXrefEntries(kept_io_stream, kept_section_count, kept_used_count, kept_free_count);

    EXPECT_EQ(removed_free_count, 0u);
    EXPECT_GT(kept_free_count, 0u);
    EXPECT_EQ(kept_used_count, removed_used_count);

    ExpectLastPageStream(removed_io_stream, contents);
    ExpectLastPageStream(kept_io_stream, contents);
}

TEST(FileWriter, RemoveDuplicateObjectsFlag) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Stream stored twice) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_io_stream;
    SaveDocumentWithTwoStreams(contents, contents, source_io_stream);

    biguint_type source_first_number = 0;
    biguint_type source_second_number = 0;
    GetSavedObjectNumber(source_io_stream, TEST_STREAM_KEY, source_first_number);
    GetSavedObjectNumber(source_io_stream, SECOND_STREAM_KEY, source_second_number);
    ASSERT_NE(source_first_number, source_second_number);

    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(source_io_stream, "source", source_file, source_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> merged_io_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> kept_io_stream;

    WriteWithFlag(source_file, FileWriter_SetRemoveDuplicateObjectsFlag, VANILLAPDF_RV_TRUE, merged_io_stream);
    WriteWithFlag(source_file, FileWriter_SetRemoveDuplicateObjectsFlag, VANILLAPDF_RV_FALSE, kept_io_stream);

    biguint_type merged_first_number = 0;
    biguint_type merged_second_number = 0;
    biguint_type kept_first_number = 0;
    biguint_type kept_second_number = 0;

    GetSavedObjectNumber(merged_io_stream, TEST_STREAM_KEY, merged_first_number);
    GetSavedObjectNumber(merged_io_stream, SECOND_STREAM_KEY, merged_second_number);
    GetSavedObjectNumber(kept_io_stream, TEST_STREAM_KEY, kept_first_number);
    GetSavedObjectNumber(kept_io_stream, SECOND_STREAM_KEY, kept_second_number);

    EXPECT_EQ(merged_first_number, merged_second_number);
    EXPECT_NE(kept_first_number, kept_second_number);

    ExpectLastPageStream(merged_io_stream, contents);
    ExpectLastPageStream(kept_io_stream, contents);
}

// Two streams with equal dictionaries, including the length, but different data are not merged
TEST(FileWriter, RemoveDuplicateObjectsComparesStreamData) {
    const std::string first_contents = "BT /F1 12 Tf 72 712 Td (Stream with the letter A) Tj ET";
    const std::string second_contents = "BT /F1 12 Tf 72 712 Td (Stream with the letter B) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_io_stream;
    SaveDocumentWithTwoStreams(first_contents, second_contents, source_io_stream);

    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(source_io_stream, "source", source_file, source_document);

    // The test needs encoded data of the same length, so that the dictionaries are equal
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetLastPageDictionary(source_document, page_dictionary);

    size_type encoded_sizes[2] = { 0, 0 };
    const char* keys[2] = { TEST_STREAM_KEY, SECOND_STREAM_KEY };

    for (int index = 0; index < 2; index += 1) {
        HandleGuard<NameObjectHandle, NameObject_Release> name;
        HandleGuard<ObjectHandle, Object_Release> reference_object;
        HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> reference;
        HandleGuard<ObjectHandle, Object_Release> stream_object;
        HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
        HandleGuard<BufferHandle, Buffer_Release> body_raw;

        ASSERT_EQ(NameObject_CreateFromEncodedString(keys[index], name.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_Find(page_dictionary, name, reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_FromObject(reference_object, reference.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(reference, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StreamObject_FromObject(stream_object, stream.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StreamObject_GetBodyRaw(stream, body_raw.out()), VANILLAPDF_ERROR_SUCCESS);

        string_type data = nullptr;
        ASSERT_EQ(Buffer_GetData(body_raw, &data, &encoded_sizes[index]), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(encoded_sizes[0], encoded_sizes[1]);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    WriteWithFlag(source_file, FileWriter_SetRemoveDuplicateObjectsFlag, VANILLAPDF_RV_TRUE, destination_io_stream);

    biguint_type first_number = 0;
    biguint_type second_number = 0;

    GetSavedObjectNumber(destination_io_stream, TEST_STREAM_KEY, first_number);
    GetSavedObjectNumber(destination_io_stream, SECOND_STREAM_KEY, second_number);

    EXPECT_NE(first_number, second_number);
    ExpectLastPageStream(destination_io_stream, first_contents);
}

TEST(FileWriter, MergeXrefsFlag) {
    const std::string contents = "BT /F1 12 Tf 72 712 Td (Stream in a file with an update) Tj ET";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> original_io_stream;
    SaveDocumentWithStream(contents, original_io_stream);

    // Change the page and append the change as an incremental update
    HandleGuard<FileHandle, File_Release> original_file;
    HandleGuard<DocumentHandle, Document_Release> original_document;
    OpenWithoutPlaceholder(original_io_stream, original_file, original_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> updated_io_stream;
    HandleGuard<FileHandle, File_Release> updated_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> incremental_writer;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(updated_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(updated_io_stream, "updated", updated_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(incremental_writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_WriteIncremental(incremental_writer, original_file, updated_file), VANILLAPDF_ERROR_SUCCESS);

    size_type updated_section_count = 0;
    size_type updated_used_count = 0;
    size_type updated_free_count = 0;
    CountXrefEntries(updated_io_stream, updated_section_count, updated_used_count, updated_free_count);
    ASSERT_EQ(updated_section_count, 2u);

    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(updated_io_stream, "source", source_file, source_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> merged_io_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> kept_io_stream;

    WriteWithFlag(source_file, FileWriter_SetMergeXrefsFlag, VANILLAPDF_RV_TRUE, merged_io_stream);
    WriteWithFlag(source_file, FileWriter_SetMergeXrefsFlag, VANILLAPDF_RV_FALSE, kept_io_stream);

    size_type merged_section_count = 0;
    size_type merged_used_count = 0;
    size_type merged_free_count = 0;
    size_type kept_section_count = 0;
    size_type kept_used_count = 0;
    size_type kept_free_count = 0;

    CountXrefEntries(merged_io_stream, merged_section_count, merged_used_count, merged_free_count);
    CountXrefEntries(kept_io_stream, kept_section_count, kept_used_count, kept_free_count);

    EXPECT_EQ(merged_section_count, 1u);
    EXPECT_EQ(kept_section_count, 2u);

    ExpectLastPageStream(merged_io_stream, contents);
    ExpectLastPageStream(kept_io_stream, contents);
}

} // namespace file_writer
