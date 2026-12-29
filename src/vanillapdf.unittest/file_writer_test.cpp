#include "unittest.h"
#include "handle_guard.h"
#include "test_document.h"
#include "test_fixtures.h"

#include <set>
#include <string>
#include <utility>

namespace file_writer {

using namespace test_document;

// Name of the page dictionary entry that references the placeholder object
static const char* PLACEHOLDER_KEY = "Placeholder";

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

using ObjectId = std::pair<biguint_type, ushort_type>;

// The writer calls the observer for every object it writes as a top-level
// object. The objects of an object stream are written inside the stream,
// without a call.
static error_type RecordWrittenObject(void* user_data, ObjectHandle* object) {
    auto written_objects = static_cast<std::set<ObjectId>*>(user_data);

    biguint_type object_number = 0;
    ushort_type generation_number = 0;

    // The handle is borrowed from the writer, it is not released here
    error_type object_number_result = Object_GetObjectNumber(object, &object_number);
    if (object_number_result != VANILLAPDF_ERROR_SUCCESS) {
        return object_number_result;
    }

    error_type generation_number_result = Object_GetGenerationNumber(object, &generation_number);
    if (generation_number_result != VANILLAPDF_ERROR_SUCCESS) {
        return generation_number_result;
    }

    written_objects->insert(ObjectId(object_number, generation_number));
    return VANILLAPDF_ERROR_SUCCESS;
}

// The entries of a file that point into an object stream
static void CollectCompressedEntries(FileHandle* file, std::set<ObjectId>& compressed_entries) {
    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> chain_iterator;

    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, chain_iterator.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type chain_valid = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(XrefChainIterator_IsValid(chain_iterator, &chain_valid), VANILLAPDF_ERROR_SUCCESS);

    while (chain_valid == VANILLAPDF_RV_TRUE) {
        HandleGuard<XrefHandle, Xref_Release> xref;
        HandleGuard<XrefIteratorHandle, XrefIterator_Release> xref_iterator;

        ASSERT_EQ(XrefChainIterator_GetValue(chain_iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Xref_GetIterator(xref, xref_iterator.out()), VANILLAPDF_ERROR_SUCCESS);

        boolean_type xref_valid = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(XrefIterator_IsValid(xref_iterator, &xref_valid), VANILLAPDF_ERROR_SUCCESS);

        while (xref_valid == VANILLAPDF_RV_TRUE) {
            HandleGuard<XrefEntryHandle, XrefEntry_Release> entry;
            XrefEntryType type = XrefEntryType_Null;
            biguint_type object_number = 0;
            ushort_type generation_number = 0;

            ASSERT_EQ(XrefIterator_GetValue(xref_iterator, entry.out()), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(XrefEntry_GetType(entry, &type), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(XrefEntry_GetObjectNumber(entry, &object_number), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(XrefEntry_GetGenerationNumber(entry, &generation_number), VANILLAPDF_ERROR_SUCCESS);

            if (type == XrefEntryType_Compressed) {
                compressed_entries.insert(ObjectId(object_number, generation_number));
            }

            ASSERT_EQ(XrefIterator_Next(xref_iterator), VANILLAPDF_ERROR_SUCCESS);
            ASSERT_EQ(XrefIterator_IsValid(xref_iterator, &xref_valid), VANILLAPDF_ERROR_SUCCESS);
        }

        ASSERT_EQ(XrefChainIterator_Next(chain_iterator), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(XrefChainIterator_IsValid(chain_iterator, &chain_valid), VANILLAPDF_ERROR_SUCCESS);
    }
}

// Issue #828: a full write wrote every object of an object stream twice, inside
// its object stream and again as a top-level object that no entry points to.
// The page tree and the page of the fixture are in an object stream.
TEST(FileWriter, WritesObjectsOfObjectStreamsOnce) {
    auto fixture_data = reinterpret_cast<string_type>(XREF_STREAM_OBJSTM_PDF);
    auto fixture_size = static_cast<size_type>(XREF_STREAM_OBJSTM_PDF_SIZE);

    HandleGuard<BufferHandle, Buffer_Release> fixture_buffer;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;

    ASSERT_EQ(Buffer_CreateFromData(fixture_data, fixture_size, fixture_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_WriteBuffer(source_stream, fixture_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_OpenStream(source_stream, "xref-stream-objstm.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(source_file), VANILLAPDF_ERROR_SUCCESS);

    // The same full write as Document_Save, with an observer
    std::set<ObjectId> written_objects;

    HandleGuard<FileWriterObserverHandle, FileWriterObserver_Release> observer;
    HandleGuard<FileWriterHandle, FileWriter_Release> file_writer;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_stream;
    HandleGuard<FileHandle, File_Release> destination_file;

    ASSERT_EQ(FileWriterObserver_CreateCustom(nullptr, nullptr, RecordWrittenObject, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &written_objects, observer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(file_writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Subscribe(file_writer, observer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_stream, "destination.pdf", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(file_writer, source_file, destination_file), VANILLAPDF_ERROR_SUCCESS);

    // The cross-reference sections as they were written, read from the new file
    HandleGuard<FileHandle, File_Release> written_file;
    ASSERT_EQ(File_OpenStream(destination_stream, "written.pdf", written_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(written_file), VANILLAPDF_ERROR_SUCCESS);

    std::set<ObjectId> compressed_entries;
    ASSERT_NO_FATAL_FAILURE(CollectCompressedEntries(written_file, compressed_entries));

    // The write keeps the object stream of the source
    ASSERT_FALSE(compressed_entries.empty());

    for (auto& compressed_entry : compressed_entries) {
        EXPECT_EQ(written_objects.count(compressed_entry), 0u)
            << "Object " << compressed_entry.first << " " << compressed_entry.second
            << " is in an object stream and was also written as a top-level object";
    }

    // The page is read from its object stream
    HandleGuard<DocumentHandle, Document_Release> written_document;
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    size_type page_count = 0;

    ASSERT_EQ(Document_OpenFile(written_file, written_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(written_document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(page_count, 1u);
}

} // namespace file_writer
