#include "unittest.h"
#include "handle_guard.h"
#include "test_document.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <string>
#include <thread>
#include <vector>

namespace stream_body {

using namespace test_document;

// Data with the markers of a JPEG file, but no image.
// The tests never decode it, they only check that it is stored byte for byte.
static const char FIRST_DCT_BYTES[] = "\xFF\xD8\xFF\xE0\x00\x10JFIF\x00\x01 first encoded data \x00\xFF\xD9";
static const char SECOND_DCT_BYTES[] = "\xFF\xD8\xFF\xE0\x00\x10JFIF\x00\x01 second encoded data, longer than the first \x00\xFF\xD9";

static const std::string FIRST_DCT_DATA(FIRST_DCT_BYTES, sizeof(FIRST_DCT_BYTES) - 1);
static const std::string SECOND_DCT_DATA(SECOND_DCT_BYTES, sizeof(SECOND_DCT_BYTES) - 1);

static const std::string FIRST_CONTENTS = "BT /F1 12 Tf 72 712 Td (First contents of the stream) Tj ET";
static const std::string SECOND_CONTENTS = "BT /F1 12 Tf 72 712 Td (Second contents of the stream) Tj ET";

static void CreateBuffer(const std::string& data, HandleGuard<BufferHandle, Buffer_Release>& buffer) {
    ASSERT_EQ(Buffer_CreateFromData(data.data(), data.size(), buffer.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Buffer data carries no null terminator
static void ExpectBufferData(BufferHandle* buffer, const std::string& expected) {
    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);

    std::string actual(data, size);
    EXPECT_EQ(actual, expected);
}

static void ExpectBufferDataNotEqual(BufferHandle* buffer, const std::string& unexpected) {
    string_type data = nullptr;
    size_type size = 0;
    ASSERT_EQ(Buffer_GetData(buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);

    std::string actual(data, size);
    EXPECT_NE(actual, unexpected);
}

// Compresses the data with FlateDecode, as a caller does before StreamObject_SetBodyEncoded
static void EncodeFlate(const std::string& data, HandleGuard<BufferHandle, Buffer_Release>& encoded) {
    HandleGuard<FlateDecodeFilterHandle, FlateDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> decoded;

    CreateBuffer(data, decoded);
    ASSERT_EQ(FlateDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FlateDecodeFilter_Encode(filter, decoded, encoded.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Sets the /Filter entry of the stream header to a new name object
static void SetFilter(StreamObjectHandle* stream, const char* filter_name) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_key;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_value;
    HandleGuard<ObjectHandle, Object_Release> filter_value_object;

    ASSERT_EQ(StreamObject_GetHeader(stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("Filter", filter_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString(filter_name, filter_value.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(filter_value, filter_value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(stream_header, filter_key, filter_value_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

// Creates a stream with the given filter in its header
static void CreateStream(const char* filter_name, HandleGuard<StreamObjectHandle, StreamObject_Release>& stream) {
    ASSERT_EQ(StreamObject_Create(stream.out()), VANILLAPDF_ERROR_SUCCESS);
    SetFilter(stream, filter_name);
}

// Creates a one page document in memory. The page references a stream
// with the given filter, and the stream body is set with StreamObject_SetBodyEncoded.
static void CreateDocumentWithStream(
    const char* filter_name,
    BufferHandle* encoded_body,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream,
    HandleGuard<FileHandle, File_Release>& file,
    HandleGuard<DocumentHandle, Document_Release>& document,
    HandleGuard<StreamObjectHandle, StreamObject_Release>& stream
) {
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

    CreateStream(filter_name, stream);
    ASSERT_EQ(StreamObject_SetBodyEncoded(stream, encoded_body), VANILLAPDF_ERROR_SUCCESS);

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
}

// Encrypts the document with USER_PASSWORD as the user and the owner password
static void AddEncryption(DocumentHandle* document, EncryptionAlgorithmType encryption_algorithm, integer_type encryption_key_length) {
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
    HandleGuard<BufferHandle, Buffer_Release> password;

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, encryption_algorithm), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, encryption_key_length), VANILLAPDF_ERROR_SUCCESS);
    CreateBuffer(USER_PASSWORD, password);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, password), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, password), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_AddEncryption(document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);
}

// Saves the document into a new memory stream with a full write
static void SaveDocument(DocumentHandle* document, HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream) {
    HandleGuard<FileHandle, File_Release> saved_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_io_stream, "saved", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(document, saved_file), VANILLAPDF_ERROR_SUCCESS);
}

// Opens the document in the memory stream and checks the stored body of the test stream
static void ExpectStoredBody(HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream, const std::string& expected) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    HandleGuard<BufferHandle, Buffer_Release> body;

    OpenDocument(io_stream, "verify", file, document);
    GetLastPageStream(document, stream);
    ASSERT_EQ(StreamObject_GetBodyRaw(stream, body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferData(body, expected);
}

// The encoded data is not encoded again. With DCTDecode, encoding the data
// as image samples would need the Width, Height and ColorSpace parameters.
TEST(StreamBody, SetBodyEncodedIsWrittenAsGiven) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    CreateBuffer(FIRST_DCT_DATA, encoded_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("DCTDecode", encoded_body, io_stream, file, document, stream);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocument(document, saved_io_stream);

    ExpectStoredBody(saved_io_stream, FIRST_DCT_DATA);
}

TEST(StreamBody, SetBodyEncodedIsWrittenAsGivenByIncrementalSave) {
    HandleGuard<BufferHandle, Buffer_Release> first_body;
    CreateBuffer(FIRST_DCT_DATA, first_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("DCTDecode", first_body, io_stream, file, document, stream);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocument(document, saved_io_stream);

    // Reopen the saved document and replace the body of its stream
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    HandleGuard<BufferHandle, Buffer_Release> second_body;

    OpenDocument(saved_io_stream, "saved", saved_file, saved_document);
    GetLastPageStream(saved_document, saved_stream);
    CreateBuffer(SECOND_DCT_DATA, second_body);
    ASSERT_EQ(StreamObject_SetBodyEncoded(saved_stream, second_body), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> incremental_io_stream;
    HandleGuard<FileHandle, File_Release> incremental_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(incremental_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(incremental_io_stream, "incremental", incremental_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveIncrementalFile(saved_document, incremental_file), VANILLAPDF_ERROR_SUCCESS);

    ExpectStoredBody(incremental_io_stream, SECOND_DCT_DATA);
}

// Before the stream is written, GetBody decodes the encoded data and GetBodyRaw returns it
TEST(StreamBody, SetBodyEncodedIsDecodedByGetBody) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    EncodeFlate(FIRST_CONTENTS, encoded_body);

    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateStream("FlateDecode", stream);
    ASSERT_EQ(StreamObject_SetBodyEncoded(stream, encoded_body), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> decoded_body;
    ASSERT_EQ(StreamObject_GetBody(stream, decoded_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferData(decoded_body, FIRST_CONTENTS);

    string_type encoded_data = nullptr;
    size_type encoded_size = 0;
    ASSERT_EQ(Buffer_GetData(encoded_body, &encoded_data, &encoded_size), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> raw_body;
    ASSERT_EQ(StreamObject_GetBodyRaw(stream, raw_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferData(raw_body, std::string(encoded_data, encoded_size));
}

// The encoded data is encrypted on write, with the object number of the written stream
static void ExpectEncryptedBodyEncoded(EncryptionAlgorithmType encryption_algorithm, integer_type encryption_key_length) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    EncodeFlate(FIRST_CONTENTS, encoded_body);

    string_type encoded_data = nullptr;
    size_type encoded_size = 0;
    ASSERT_EQ(Buffer_GetData(encoded_body, &encoded_data, &encoded_size), VANILLAPDF_ERROR_SUCCESS);
    std::string encoded_contents(encoded_data, encoded_size);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("FlateDecode", encoded_body, io_stream, file, document, stream);

    AddEncryption(document, encryption_algorithm, encryption_key_length);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocument(document, saved_io_stream);

    // The stored bytes are encrypted, so they differ from the encoded data
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    HandleGuard<BufferHandle, Buffer_Release> raw_body;

    OpenDocument(saved_io_stream, "saved", saved_file, saved_document);
    GetLastPageStream(saved_document, saved_stream);
    ASSERT_EQ(StreamObject_GetBodyRaw(saved_stream, raw_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferDataNotEqual(raw_body, encoded_contents);

    ExpectLastPageStream(saved_io_stream, FIRST_CONTENTS);
}

TEST(StreamBody, SetBodyEncodedIsEncryptedOnWrite_RC4) {
    ExpectEncryptedBodyEncoded(EncryptionAlgorithmType_RC4, 128);
}

TEST(StreamBody, SetBodyEncodedIsEncryptedOnWrite_AES) {
    ExpectEncryptedBodyEncoded(EncryptionAlgorithmType_AES, 128);
}

// SetBody after SetBodyEncoded replaces the encoded data, and the new body is encoded on write
TEST(StreamBody, SetBodyReplacesBodyEncoded) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    EncodeFlate(FIRST_CONTENTS, encoded_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("FlateDecode", encoded_body, io_stream, file, document, stream);

    HandleGuard<BufferHandle, Buffer_Release> decoded_body;
    CreateBuffer(SECOND_CONTENTS, decoded_body);
    ASSERT_EQ(StreamObject_SetBody(stream, decoded_body), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocument(document, saved_io_stream);

    ExpectLastPageStream(saved_io_stream, SECOND_CONTENTS);
}

// A change of the buffer from GetBody in place is encoded on write, also after SetBodyEncoded
TEST(StreamBody, DecodedBodyChangedInPlaceIsEncodedAgain) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    EncodeFlate(FIRST_CONTENTS, encoded_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("FlateDecode", encoded_body, io_stream, file, document, stream);

    HandleGuard<BufferHandle, Buffer_Release> decoded_body;
    ASSERT_EQ(StreamObject_GetBody(stream, decoded_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_SetData(decoded_body, SECOND_CONTENTS.data(), SECOND_CONTENTS.size()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocument(document, saved_io_stream);

    ExpectLastPageStream(saved_io_stream, SECOND_CONTENTS);
}

// Encodes the data with ASCIIHexDecode, in lowercase.
// The encoder of the library writes uppercase, so the tests can tell
// whether the stored bytes were kept or encoded again.
static std::string EncodeHexLowercase(const std::string& data) {
    HandleGuard<ASCIIHexDecodeFilterHandle, ASCIIHexDecodeFilter_Release> filter;
    HandleGuard<BufferHandle, Buffer_Release> decoded;
    HandleGuard<BufferHandle, Buffer_Release> encoded;

    CreateBuffer(data, decoded);
    EXPECT_EQ(ASCIIHexDecodeFilter_Create(filter.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(ASCIIHexDecodeFilter_Encode(filter, decoded, encoded.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type encoded_data = nullptr;
    size_type encoded_size = 0;
    EXPECT_EQ(Buffer_GetData(encoded, &encoded_data, &encoded_size), VANILLAPDF_ERROR_SUCCESS);

    std::string result(encoded_data, encoded_size);
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char value) {
        return static_cast<char>(std::tolower(value));
    });

    return result;
}

// Creates a document with a stream that holds the encoded body, saves it, and opens the saved document.
// The stream of the opened document is loaded from the file and was not changed.
// With an encryption algorithm other than EncryptionAlgorithmType_None,
// the document is encrypted with USER_PASSWORD.
static void OpenSavedDocumentWithStream(
    const char* filter_name,
    const std::string& encoded_contents,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream,
    HandleGuard<FileHandle, File_Release>& saved_file,
    HandleGuard<DocumentHandle, Document_Release>& saved_document,
    HandleGuard<StreamObjectHandle, StreamObject_Release>& saved_stream,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length
) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    CreateBuffer(encoded_contents, encoded_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream(filter_name, encoded_body, io_stream, file, document, stream);

    if (encryption_algorithm != EncryptionAlgorithmType_None) {
        AddEncryption(document, encryption_algorithm, encryption_key_length);
    }

    SaveDocument(document, saved_io_stream);

    OpenDocument(saved_io_stream, "saved", saved_file, saved_document);
    GetLastPageStream(saved_document, saved_stream);
}

// The filters of an untouched stream changed, and the body was never read.
// The stored bytes are decoded with the old filter and encoded with the new filter.
TEST(StreamBody, FileStreamWithReplacedFilterIsEncodedAgain) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(FIRST_CONTENTS), saved_io_stream, saved_file, saved_document, saved_stream, EncryptionAlgorithmType_None, 0);

    SetFilter(saved_stream, "FlateDecode");

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_io_stream;
    SaveDocument(saved_document, second_io_stream);

    ExpectLastPageStream(second_io_stream, FIRST_CONTENTS);
}

// The same, with the name object of the filter changed in place
TEST(StreamBody, FileStreamWithFilterChangedInPlaceIsEncodedAgain) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(FIRST_CONTENTS), saved_io_stream, saved_file, saved_document, saved_stream, EncryptionAlgorithmType_None, 0);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_key;
    HandleGuard<ObjectHandle, Object_Release> filter_object;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_name;
    HandleGuard<BufferHandle, Buffer_Release> new_filter_value;

    ASSERT_EQ(StreamObject_GetHeader(saved_stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("Filter", filter_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(stream_header, filter_key, filter_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_FromObject(filter_object, filter_name.out()), VANILLAPDF_ERROR_SUCCESS);
    CreateBuffer("FlateDecode", new_filter_value);
    ASSERT_EQ(NameObject_SetValue(filter_name, new_filter_value), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_io_stream;
    SaveDocument(saved_document, second_io_stream);

    ExpectLastPageStream(second_io_stream, FIRST_CONTENTS);
}

// The filter of an untouched stream was removed. The stored bytes are written decoded.
TEST(StreamBody, FileStreamWithRemovedFilterIsWrittenDecoded) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(FIRST_CONTENTS), saved_io_stream, saved_file, saved_document, saved_stream, EncryptionAlgorithmType_None, 0);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_key;
    boolean_type removed = VANILLAPDF_RV_FALSE;

    ASSERT_EQ(StreamObject_GetHeader(saved_stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("Filter", filter_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Remove(stream_header, filter_key, &removed), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(removed, VANILLAPDF_RV_TRUE);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_io_stream;
    SaveDocument(saved_document, second_io_stream);

    ExpectStoredBody(second_io_stream, FIRST_CONTENTS);
}

// The body of an untouched stream was read, and another header entry changed.
// The stored bytes are written as they are, they are not decoded and encoded again.
TEST(StreamBody, FileStreamWithOtherHeaderChangeKeepsStoredBytes) {
    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", encoded_contents, saved_io_stream, saved_file, saved_document, saved_stream, EncryptionAlgorithmType_None, 0);

    HandleGuard<BufferHandle, Buffer_Release> decoded_body;
    ASSERT_EQ(StreamObject_GetBody(saved_stream, decoded_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferData(decoded_body, FIRST_CONTENTS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
    HandleGuard<NameObjectHandle, NameObject_Release> entry_key;
    HandleGuard<NameObjectHandle, NameObject_Release> entry_value;
    HandleGuard<ObjectHandle, Object_Release> entry_value_object;

    ASSERT_EQ(StreamObject_GetHeader(saved_stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("TestEntry", entry_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("TestValue", entry_value.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(entry_value, entry_value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(stream_header, entry_key, entry_value_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_io_stream;
    SaveDocument(saved_document, second_io_stream);

    ExpectStoredBody(second_io_stream, encoded_contents);
}

// Creates a document with a stream whose /DecodeParms is an indirect reference, saves it, and opens the saved document:
//   /Filter /ASCIIHexDecode
//   /DecodeParms <reference to an empty dictionary>
// The parse keeps a copy of both entries, and the serialization compares the copy with the header.
static void OpenSavedDocumentWithIndirectDecodeParameters(
    const std::string& encoded_contents,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream,
    HandleGuard<FileHandle, File_Release>& saved_file,
    HandleGuard<DocumentHandle, Document_Release>& saved_document,
    HandleGuard<StreamObjectHandle, StreamObject_Release>& saved_stream
) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    CreateBuffer(encoded_contents, encoded_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("ASCIIHexDecode", encoded_body, io_stream, file, document, stream);

    // /DecodeParms <reference to an empty dictionary>
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> decode_parameters;
    HandleGuard<ObjectHandle, Object_Release> decode_parameters_object;
    HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> decode_parameters_entry;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> decode_parameters_reference;
    HandleGuard<ObjectHandle, Object_Release> decode_parameters_reference_object;
    HandleGuard<NameObjectHandle, NameObject_Release> decode_parameters_key;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;

    ASSERT_EQ(DictionaryObject_Create(decode_parameters.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_ToObject(decode_parameters, decode_parameters_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_AllocateNewEntry(file, decode_parameters_entry.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefUsedEntry_SetReference(decode_parameters_entry, decode_parameters_object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_Create(decode_parameters_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(decode_parameters_reference, decode_parameters_object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_ToObject(decode_parameters_reference, decode_parameters_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("DecodeParms", decode_parameters_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_GetHeader(stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(stream_header, decode_parameters_key, decode_parameters_reference_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    SaveDocument(document, saved_io_stream);

    OpenDocument(saved_io_stream, "saved", saved_file, saved_document);
    GetLastPageStream(saved_document, saved_stream);
}

// The /DecodeParms of an untouched stream is an indirect reference.
// The copy of the entry is made with the lock of the header reference held:
//   lock of the header reference -> lock of the copy
// The comparison used to hold the lock of the copy while it took the lock of the header reference:
//   lock of the copy -> lock of the header reference
// The TSan build reported the lock order inversion.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/250
TEST(StreamBody, FileStreamWithIndirectDecodeParametersKeepsStoredBytes) {
    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithIndirectDecodeParameters(encoded_contents, saved_io_stream, saved_file, saved_document, saved_stream);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_io_stream;
    SaveDocument(saved_document, second_io_stream);

    ExpectStoredBody(second_io_stream, encoded_contents);
}

// Some threads serialize the stream, which compares the copy of /DecodeParms with the header.
// Other threads point the reference in the header to the same dictionary again,
// which writes its object and generation number.
// The filters never change, so every serialization holds the stored bytes.
// A comparison that mixed the numbers of the reference would encode the body again.
// The TSan build checks the lock order and the data races.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/250
TEST(StreamBodyThreadSafety, ConcurrentIndirectDecodeParametersComparisonAndChange) {
    constexpr int NUM_READER_THREADS = 4;
    constexpr int NUM_WRITER_THREADS = 4;
    constexpr int ITERATIONS_PER_THREAD = 200;

    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithIndirectDecodeParameters(encoded_contents, saved_io_stream, saved_file, saved_document, saved_stream);

    // The reference in /DecodeParms and the dictionary it points to
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
    HandleGuard<NameObjectHandle, NameObject_Release> decode_parameters_key;
    HandleGuard<ObjectHandle, Object_Release> decode_parameters_reference_object;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> decode_parameters_reference;
    HandleGuard<ObjectHandle, Object_Release> decode_parameters_dictionary;

    ASSERT_EQ(StreamObject_GetHeader(saved_stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("DecodeParms", decode_parameters_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(stream_header, decode_parameters_key, decode_parameters_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(decode_parameters_reference_object, decode_parameters_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(decode_parameters_reference, decode_parameters_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    // The serialization before any change is the expected result
    HandleGuard<ObjectHandle, Object_Release> stream_object;
    HandleGuard<BufferHandle, Buffer_Release> expected_pdf;
    ASSERT_EQ(StreamObject_ToObject(saved_stream, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_ToPdf(stream_object, expected_pdf.out()), VANILLAPDF_ERROR_SUCCESS);

    std::atomic<int> ready = 0;
    std::atomic<bool> go = false;
    std::atomic<int> error_count = 0;
    std::atomic<int> mismatch_count = 0;

    std::vector<std::thread> threads;

    for (int t = 0; t < NUM_READER_THREADS; ++t) {
        threads.emplace_back([&]() {
            ready.fetch_add(1);
            while (!go.load()) { std::this_thread::yield(); }

            for (int i = 0; i < ITERATIONS_PER_THREAD; ++i) {
                HandleGuard<BufferHandle, Buffer_Release> pdf;
                if (Object_ToPdf(stream_object, pdf.out()) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count.fetch_add(1);
                    continue;
                }

                boolean_type equal = VANILLAPDF_RV_FALSE;
                if (Buffer_Equals(pdf, expected_pdf, &equal) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count.fetch_add(1);
                    continue;
                }

                if (equal != VANILLAPDF_RV_TRUE) {
                    mismatch_count.fetch_add(1);
                }
            }
        });
    }

    for (int t = 0; t < NUM_WRITER_THREADS; ++t) {
        threads.emplace_back([&]() {
            ready.fetch_add(1);
            while (!go.load()) { std::this_thread::yield(); }

            for (int i = 0; i < ITERATIONS_PER_THREAD; ++i) {

                // The same target, which sets the same object and generation number again
                if (IndirectReferenceObject_SetReferencedObject(decode_parameters_reference, decode_parameters_dictionary) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count.fetch_add(1);
                }
            }
        });
    }

    while (ready.load() < NUM_READER_THREADS + NUM_WRITER_THREADS) { std::this_thread::yield(); }
    go.store(true);

    for (auto& thread : threads) {
        thread.join();
    }

    EXPECT_EQ(error_count.load(), 0);
    EXPECT_EQ(mismatch_count.load(), 0);
}

// Creates a document with a stream whose /Filter is an array, saves it, and opens the saved document:
//   /Filter [/ASCIIHexDecode]
// The parse keeps a copy of the entry, and the serialization compares the copy with the header.
static void OpenSavedDocumentWithFilterArray(
    const std::string& encoded_contents,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_io_stream,
    HandleGuard<FileHandle, File_Release>& saved_file,
    HandleGuard<DocumentHandle, Document_Release>& saved_document,
    HandleGuard<StreamObjectHandle, StreamObject_Release>& saved_stream
) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    CreateBuffer(encoded_contents, encoded_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("ASCIIHexDecode", encoded_body, io_stream, file, document, stream);

    HandleGuard<ArrayObjectHandle, ArrayObject_Release> filters;
    HandleGuard<ObjectHandle, Object_Release> filters_object;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_value;
    HandleGuard<ObjectHandle, Object_Release> filter_value_object;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_key;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;

    ASSERT_EQ(ArrayObject_Create(filters.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("ASCIIHexDecode", filter_value.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_ToObject(filter_value, filter_value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_Append(filters, filter_value_object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_ToObject(filters, filters_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("Filter", filter_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_GetHeader(stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(stream_header, filter_key, filters_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    SaveDocument(document, saved_io_stream);

    OpenDocument(saved_io_stream, "saved", saved_file, saved_document);
    GetLastPageStream(saved_document, saved_stream);
}

// The /Filter of an untouched stream is an array.
// The copy of the entry is made with the lock of the header array held:
//   lock of the header array -> lock of the copy
// The comparison used to hold the lock of the copy while it took the lock of the header array:
//   lock of the copy -> lock of the header array
// The TSan build reported the lock order inversion.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/250
TEST(StreamBody, FileStreamWithFilterArrayKeepsStoredBytes) {
    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithFilterArray(encoded_contents, saved_io_stream, saved_file, saved_document, saved_stream);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_io_stream;
    SaveDocument(saved_document, second_io_stream);

    ExpectStoredBody(second_io_stream, encoded_contents);
}

// Some threads serialize the stream, which compares the copy of /Filter with the header.
// Other threads replace the item of the header array with an equal name.
// The filters never change, so every serialization holds the stored bytes.
// A comparison that failed on an array changed during it would encode the body again.
// The TSan build checks the lock order and the data races.
//
// In a normal build this test cannot deadlock, even with the old comparison: every reader
// compares the copy with the header array, always in that direction. The opposite lock order
// comes only from the copy made by the parse, which runs before the threads start. A return
// of the inversion is therefore caught only by the lock order check of the TSan build.
// A normal build checks that the serialization stays the same.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/250
TEST(StreamBodyThreadSafety, ConcurrentFilterArrayComparisonAndChange) {
    constexpr int NUM_READER_THREADS = 4;
    constexpr int NUM_WRITER_THREADS = 4;
    constexpr int ITERATIONS_PER_THREAD = 200;

    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithFilterArray(encoded_contents, saved_io_stream, saved_file, saved_document, saved_stream);

    // The /Filter array of the header
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;
    HandleGuard<NameObjectHandle, NameObject_Release> filter_key;
    HandleGuard<ObjectHandle, Object_Release> filters_object;
    HandleGuard<ArrayObjectHandle, ArrayObject_Release> filters;

    ASSERT_EQ(StreamObject_GetHeader(saved_stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("Filter", filter_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(stream_header, filter_key, filters_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(ArrayObject_FromObject(filters_object, filters.out()), VANILLAPDF_ERROR_SUCCESS);

    // The serialization before any change is the expected result
    HandleGuard<ObjectHandle, Object_Release> stream_object;
    HandleGuard<BufferHandle, Buffer_Release> expected_pdf;
    ASSERT_EQ(StreamObject_ToObject(saved_stream, stream_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Object_ToPdf(stream_object, expected_pdf.out()), VANILLAPDF_ERROR_SUCCESS);

    std::atomic<int> ready = 0;
    std::atomic<bool> go = false;
    std::atomic<int> error_count = 0;
    std::atomic<int> mismatch_count = 0;

    std::vector<std::thread> threads;

    for (int t = 0; t < NUM_READER_THREADS; ++t) {
        threads.emplace_back([&]() {
            ready.fetch_add(1);
            while (!go.load()) { std::this_thread::yield(); }

            for (int i = 0; i < ITERATIONS_PER_THREAD; ++i) {
                HandleGuard<BufferHandle, Buffer_Release> pdf;
                if (Object_ToPdf(stream_object, pdf.out()) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count.fetch_add(1);
                    continue;
                }

                boolean_type equal = VANILLAPDF_RV_FALSE;
                if (Buffer_Equals(pdf, expected_pdf, &equal) != VANILLAPDF_ERROR_SUCCESS) {
                    error_count.fetch_add(1);
                    continue;
                }

                if (equal != VANILLAPDF_RV_TRUE) {
                    mismatch_count.fetch_add(1);
                }
            }
        });
    }

    for (int t = 0; t < NUM_WRITER_THREADS; ++t) {
        threads.emplace_back([&]() {
            ready.fetch_add(1);
            while (!go.load()) { std::this_thread::yield(); }

            for (int i = 0; i < ITERATIONS_PER_THREAD; ++i) {

                // A new name object, equal to the current filter
                HandleGuard<NameObjectHandle, NameObject_Release> filter_value;
                HandleGuard<ObjectHandle, Object_Release> filter_value_object;

                bool replaced = (NameObject_CreateFromEncodedString("ASCIIHexDecode", filter_value.out()) == VANILLAPDF_ERROR_SUCCESS)
                    && (NameObject_ToObject(filter_value, filter_value_object.out()) == VANILLAPDF_ERROR_SUCCESS)
                    && (ArrayObject_SetValue(filters, 0, filter_value_object) == VANILLAPDF_ERROR_SUCCESS);

                if (!replaced) {
                    error_count.fetch_add(1);
                }
            }
        });
    }

    while (ready.load() < NUM_READER_THREADS + NUM_WRITER_THREADS) { std::this_thread::yield(); }
    go.store(true);

    for (auto& thread : threads) {
        thread.join();
    }

    EXPECT_EQ(error_count.load(), 0);
    EXPECT_EQ(mismatch_count.load(), 0);
}

// The caller keeps the header in sync with the encoded body.
// A later change of the filter does not encode the body again.
TEST(StreamBody, SetBodyEncodedWithChangedFilterIsWrittenAsGiven) {
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    CreateBuffer(FIRST_DCT_DATA, encoded_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("DCTDecode", encoded_body, io_stream, file, document, stream);

    SetFilter(stream, "FlateDecode");

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    SaveDocument(document, saved_io_stream);

    ExpectStoredBody(saved_io_stream, FIRST_DCT_DATA);
}

// Appends a document with an untouched stream to a document with a different encryption,
// and saves the target document. The stored bytes of the appended stream are encrypted
// with the key of its own file. The copy decrypts them with that key,
// and the write encrypts them with the key of the target file, or not at all.
static void ExpectAppendedStream(EncryptionAlgorithmType target_encryption_algorithm, EncryptionAlgorithmType appended_encryption_algorithm) {
    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> target_io_stream;
    HandleGuard<FileHandle, File_Release> target_file;
    HandleGuard<DocumentHandle, Document_Release> target_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> target_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(SECOND_CONTENTS), target_io_stream, target_file, target_document, target_stream, target_encryption_algorithm, 128);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> appended_io_stream;
    HandleGuard<FileHandle, File_Release> appended_file;
    HandleGuard<DocumentHandle, Document_Release> appended_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> appended_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", encoded_contents, appended_io_stream, appended_file, appended_document, appended_stream, appended_encryption_algorithm, 128);

    ASSERT_EQ(Document_AppendDocument(target_document, appended_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    SaveDocument(target_document, destination_io_stream);

    ExpectLastPageStream(destination_io_stream, FIRST_CONTENTS);

    // Without encryption the stored bytes are written as they are, not encoded again
    if (target_encryption_algorithm == EncryptionAlgorithmType_None) {
        ExpectStoredBody(destination_io_stream, encoded_contents);
    }
}

TEST(StreamBody, AppendedEncryptedStreamIsDecrypted_RC4) {
    ExpectAppendedStream(EncryptionAlgorithmType_None, EncryptionAlgorithmType_RC4);
}

TEST(StreamBody, AppendedEncryptedStreamIsDecrypted_AES) {
    ExpectAppendedStream(EncryptionAlgorithmType_None, EncryptionAlgorithmType_AES);
}

TEST(StreamBody, AppendedPlainStreamIsEncrypted_RC4) {
    ExpectAppendedStream(EncryptionAlgorithmType_RC4, EncryptionAlgorithmType_None);
}

TEST(StreamBody, AppendedPlainStreamIsEncrypted_AES) {
    ExpectAppendedStream(EncryptionAlgorithmType_AES, EncryptionAlgorithmType_None);
}

// The /DecodeParms of an untouched stream is an indirect reference. The appended document
// gets new object numbers in the target document, also for the referenced dictionary.
// The renumbered reference is not a change of the filters, and the stored bytes are kept.
TEST(StreamBody, AppendedStreamWithIndirectDecodeParametersKeepsStoredBytes) {
    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> target_io_stream;
    HandleGuard<FileHandle, File_Release> target_file;
    HandleGuard<DocumentHandle, Document_Release> target_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> target_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(SECOND_CONTENTS), target_io_stream, target_file, target_document, target_stream, EncryptionAlgorithmType_None, 0);

    // The appended document references an empty dictionary from the /DecodeParms of its stream
    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    CreateBuffer(encoded_contents, encoded_body);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    CreateDocumentWithStream("ASCIIHexDecode", encoded_body, io_stream, file, document, stream);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> decode_parameters;
    HandleGuard<ObjectHandle, Object_Release> decode_parameters_object;
    HandleGuard<XrefUsedEntryHandle, XrefUsedEntry_Release> decode_parameters_entry;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> decode_parameters_reference;
    HandleGuard<ObjectHandle, Object_Release> decode_parameters_reference_object;
    HandleGuard<NameObjectHandle, NameObject_Release> decode_parameters_key;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> stream_header;

    ASSERT_EQ(DictionaryObject_Create(decode_parameters.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_ToObject(decode_parameters, decode_parameters_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_AllocateNewEntry(file, decode_parameters_entry.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefUsedEntry_SetReference(decode_parameters_entry, decode_parameters_object), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(IndirectReferenceObject_Create(decode_parameters_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_SetReferencedObject(decode_parameters_reference, decode_parameters_object), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_ToObject(decode_parameters_reference, decode_parameters_reference_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromEncodedString("DecodeParms", decode_parameters_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StreamObject_GetHeader(stream, stream_header.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(stream_header, decode_parameters_key, decode_parameters_reference_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> appended_io_stream;
    SaveDocument(document, appended_io_stream);

    HandleGuard<FileHandle, File_Release> appended_file;
    HandleGuard<DocumentHandle, Document_Release> appended_document;
    OpenDocument(appended_io_stream, "appended", appended_file, appended_document);

    ASSERT_EQ(Document_AppendDocument(target_document, appended_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    SaveDocument(target_document, destination_io_stream);

    ExpectStoredBody(destination_io_stream, encoded_contents);
}

// The filter of an untouched stream changed before the append.
// The copy gets the decoded body, and the write encodes it with the new filter.
TEST(StreamBody, AppendedStreamWithChangedFilterIsEncodedAgain) {
    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> target_io_stream;
    HandleGuard<FileHandle, File_Release> target_file;
    HandleGuard<DocumentHandle, Document_Release> target_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> target_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(SECOND_CONTENTS), target_io_stream, target_file, target_document, target_stream, EncryptionAlgorithmType_None, 0);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> appended_io_stream;
    HandleGuard<FileHandle, File_Release> appended_file;
    HandleGuard<DocumentHandle, Document_Release> appended_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> appended_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", encoded_contents, appended_io_stream, appended_file, appended_document, appended_stream, EncryptionAlgorithmType_None, 0);

    SetFilter(appended_stream, "FlateDecode");

    ASSERT_EQ(Document_AppendDocument(target_document, appended_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    SaveDocument(target_document, destination_io_stream);

    ExpectLastPageStream(destination_io_stream, FIRST_CONTENTS);
}

// The body of a stream from the file was replaced with SetBodyEncoded before the append.
// The copy keeps the encoded body, and the write stores it byte for byte.
TEST(StreamBody, AppendedStreamWithBodyEncodedIsWrittenAsGiven) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> target_io_stream;
    HandleGuard<FileHandle, File_Release> target_file;
    HandleGuard<DocumentHandle, Document_Release> target_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> target_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(SECOND_CONTENTS), target_io_stream, target_file, target_document, target_stream, EncryptionAlgorithmType_None, 0);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> appended_io_stream;
    HandleGuard<FileHandle, File_Release> appended_file;
    HandleGuard<DocumentHandle, Document_Release> appended_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> appended_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(FIRST_CONTENTS), appended_io_stream, appended_file, appended_document, appended_stream, EncryptionAlgorithmType_None, 0);

    // The append decodes every stream of the appended document, so the data must be decodable
    const std::string encoded_contents = EncodeHexLowercase(SECOND_CONTENTS);

    HandleGuard<BufferHandle, Buffer_Release> second_body;
    CreateBuffer(encoded_contents, second_body);
    ASSERT_EQ(StreamObject_SetBodyEncoded(appended_stream, second_body), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_AppendDocument(target_document, appended_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    SaveDocument(target_document, destination_io_stream);

    ExpectStoredBody(destination_io_stream, encoded_contents);
}

// The encoded body of a stream from an encrypted file is not encrypted.
// The stored bytes are encrypted, so they differ from it.
static void ExpectBodyEncodedOfEncryptedFile(EncryptionAlgorithmType encryption_algorithm) {
    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", encoded_contents, saved_io_stream, saved_file, saved_document, saved_stream, encryption_algorithm, 128);

    HandleGuard<BufferHandle, Buffer_Release> encoded_body;
    ASSERT_EQ(StreamObject_GetBodyEncoded(saved_stream, encoded_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferData(encoded_body, encoded_contents);

    HandleGuard<BufferHandle, Buffer_Release> raw_body;
    ASSERT_EQ(StreamObject_GetBodyRaw(saved_stream, raw_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferDataNotEqual(raw_body, encoded_contents);
}

TEST(StreamBody, GetBodyEncodedIsNotEncrypted_RC4) {
    ExpectBodyEncodedOfEncryptedFile(EncryptionAlgorithmType_RC4);
}

TEST(StreamBody, GetBodyEncodedIsNotEncrypted_AES) {
    ExpectBodyEncodedOfEncryptedFile(EncryptionAlgorithmType_AES);
}

// The library cannot decode a stream with this filter
static const char* UNKNOWN_FILTER = "UnknownFilter";

// Opens the document in the memory stream and checks the encoded body of the test stream.
// Unlike the stored bytes, the encoded body is not encrypted.
static void ExpectEncodedBody(HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream, const std::string& expected) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> stream;
    HandleGuard<BufferHandle, Buffer_Release> body;

    OpenDocument(io_stream, "verify", file, document);
    GetLastPageStream(document, stream);
    ASSERT_EQ(StreamObject_GetBodyEncoded(stream, body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferData(body, expected);
}

// The append does not decode the streams of the appended document.
// A stream that the library cannot decode is copied with its stored bytes.
TEST(StreamBody, AppendedUndecodableStreamKeepsStoredBytes) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> target_io_stream;
    HandleGuard<FileHandle, File_Release> target_file;
    HandleGuard<DocumentHandle, Document_Release> target_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> target_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", EncodeHexLowercase(SECOND_CONTENTS), target_io_stream, target_file, target_document, target_stream, EncryptionAlgorithmType_None, 0);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> appended_io_stream;
    HandleGuard<FileHandle, File_Release> appended_file;
    HandleGuard<DocumentHandle, Document_Release> appended_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> appended_stream;
    OpenSavedDocumentWithStream(UNKNOWN_FILTER, FIRST_CONTENTS, appended_io_stream, appended_file, appended_document, appended_stream, EncryptionAlgorithmType_None, 0);

    ASSERT_EQ(Document_AppendDocument(target_document, appended_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    SaveDocument(target_document, destination_io_stream);

    ExpectStoredBody(destination_io_stream, FIRST_CONTENTS);
}

// Adding the encryption does not decode the streams.
// A stream that the library cannot decode is encrypted with its encoded body.
TEST(StreamBody, UndecodableStreamIsEncrypted) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithStream(UNKNOWN_FILTER, FIRST_CONTENTS, saved_io_stream, saved_file, saved_document, saved_stream, EncryptionAlgorithmType_None, 0);

    AddEncryption(saved_document, EncryptionAlgorithmType_AES, 128);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> encrypted_io_stream;
    SaveDocument(saved_document, encrypted_io_stream);

    ExpectEncodedBody(encrypted_io_stream, FIRST_CONTENTS);
}

// The stored bytes of an untouched stream are decrypted before the encryption is removed.
// The write of the document stores them decrypted.
TEST(StreamBody, RemovedEncryptionWritesStreamDecrypted) {
    const std::string encoded_contents = EncodeHexLowercase(FIRST_CONTENTS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithStream("ASCIIHexDecode", encoded_contents, saved_io_stream, saved_file, saved_document, saved_stream, EncryptionAlgorithmType_AES, 128);

    ASSERT_EQ(Document_RemoveEncryption(saved_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> decrypted_io_stream;
    SaveDocument(saved_document, decrypted_io_stream);

    ExpectStoredBody(decrypted_io_stream, encoded_contents);
}

// Removing the encryption does not decode the streams.
// A stream that the library cannot decode is written with its decrypted encoded body.
TEST(StreamBody, UndecodableStreamIsDecrypted) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_io_stream;
    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    HandleGuard<StreamObjectHandle, StreamObject_Release> saved_stream;
    OpenSavedDocumentWithStream(UNKNOWN_FILTER, FIRST_CONTENTS, saved_io_stream, saved_file, saved_document, saved_stream, EncryptionAlgorithmType_AES, 128);

    ASSERT_EQ(Document_RemoveEncryption(saved_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> decrypted_io_stream;
    SaveDocument(saved_document, decrypted_io_stream);

    ExpectStoredBody(decrypted_io_stream, FIRST_CONTENTS);
}

// GetBodyEncoded returns the data from SetBodyEncoded, and SetBody encoded with the filter of the header
TEST(StreamBody, GetBodyEncodedOfBodySetByCaller) {
    HandleGuard<BufferHandle, Buffer_Release> dct_body;
    CreateBuffer(FIRST_DCT_DATA, dct_body);

    HandleGuard<StreamObjectHandle, StreamObject_Release> dct_stream;
    CreateStream("DCTDecode", dct_stream);
    ASSERT_EQ(StreamObject_SetBodyEncoded(dct_stream, dct_body), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> dct_encoded_body;
    ASSERT_EQ(StreamObject_GetBodyEncoded(dct_stream, dct_encoded_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferData(dct_encoded_body, FIRST_DCT_DATA);

    HandleGuard<BufferHandle, Buffer_Release> decoded_body;
    CreateBuffer(FIRST_CONTENTS, decoded_body);

    HandleGuard<StreamObjectHandle, StreamObject_Release> hex_stream;
    CreateStream("ASCIIHexDecode", hex_stream);
    ASSERT_EQ(StreamObject_SetBody(hex_stream, decoded_body), VANILLAPDF_ERROR_SUCCESS);

    // The encoder of the library writes uppercase
    std::string expected_hex = EncodeHexLowercase(FIRST_CONTENTS);
    std::transform(expected_hex.begin(), expected_hex.end(), expected_hex.begin(), [](unsigned char value) {
        return static_cast<char>(std::toupper(value));
    });

    HandleGuard<BufferHandle, Buffer_Release> hex_encoded_body;
    ASSERT_EQ(StreamObject_GetBodyEncoded(hex_stream, hex_encoded_body.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectBufferData(hex_encoded_body, expected_hex);
}

} // stream_body
