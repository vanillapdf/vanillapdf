#include "unittest.h"
#include "handle_guard.h"
#include "incremental_update.h"
#include "test_data.h"
#include "test_fixtures.h"

#include "vanillapdf/c_vanillapdf_api.h"

#include <string>
#include <vector>

namespace incremental_page_edit {

// Pages added, inserted and removed, then saved as an incremental update.
// The update holds only the objects that the edit changed: the new pages and
// the page tree nodes on the way to them. The earlier bytes stay unchanged,
// so an earlier signature still verifies.

using incremental_update::CountObjects;
using incremental_update::GetUpdate;
using incremental_update::ReadWholeStream;

// Name of the private page entry that tells the pages apart
static const char* PAGE_MARKER_KEY = "VanillaPageMarker";

// Name of the private string entry, which an encrypted file encrypts
static const char* PAGE_STRING_MARKER_KEY = "VanillaPageStringMarker";

static const std::string USER_PASSWORD = "user";

static void OpenDocument(
    InputOutputStreamHandle* stream,
    const char* name,
    HandleGuard<FileHandle, File_Release>& file,
    HandleGuard<DocumentHandle, Document_Release>& document,
    const std::string& password = ""
) {
    ASSERT_EQ(File_OpenStream(stream, name, file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

    if (!password.empty()) {
        ASSERT_EQ(File_SetEncryptionPassword(file, password.c_str()), VANILLAPDF_ERROR_SUCCESS);
    }

    ASSERT_EQ(Document_OpenFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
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

static void GetPageTree(DocumentHandle* document, HandleGuard<PageTreeHandle, PageTree_Release>& page_tree) {
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
}

static size_type GetPageCount(DocumentHandle* document) {
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    GetPageTree(document, page_tree);

    size_type page_count = 0;
    EXPECT_EQ(PageTree_GetPageCount(page_tree, &page_count), VANILLAPDF_ERROR_SUCCESS);
    return page_count;
}

static void GetPageDictionary(
    DocumentHandle* document,
    size_type page_number,
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& page_dictionary
) {
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    GetPageTree(document, page_tree);
    ASSERT_EQ(PageTree_GetPage(page_tree, page_number, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Adds a private integer entry to the page dictionary
static void InsertPageMarker(DictionaryObjectHandle* page_dictionary, bigint_type value) {
    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    HandleGuard<ObjectHandle, Object_Release> integer_object;
    ASSERT_EQ(NameObject_CreateFromEncodedString(PAGE_MARKER_KEY, key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(value, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, key, integer_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

static void SetPageMarker(DocumentHandle* document, size_type page_number, bigint_type value) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetPageDictionary(document, page_number, page_dictionary);
    InsertPageMarker(page_dictionary, value);
}

// Zero when the page carries no marker
static bigint_type GetPageMarker(DocumentHandle* document, size_type page_number) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    GetPageDictionary(document, page_number, page_dictionary);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    EXPECT_EQ(NameObject_CreateFromEncodedString(PAGE_MARKER_KEY, key.out()), VANILLAPDF_ERROR_SUCCESS);

    boolean_type found = VANILLAPDF_RV_FALSE;
    HandleGuard<ObjectHandle, Object_Release> marker;
    EXPECT_EQ(DictionaryObject_TryFind(page_dictionary, key, &found, marker.out()), VANILLAPDF_ERROR_SUCCESS);
    if (found != VANILLAPDF_RV_TRUE) {
        return 0;
    }

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    bigint_type value = 0;
    EXPECT_EQ(IntegerObject_FromObject(marker, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(IntegerObject_GetIntegerValue(integer, &value), VANILLAPDF_ERROR_SUCCESS);
    return value;
}

// The markers of all pages, in page order
static std::vector<bigint_type> GetPageMarkers(DocumentHandle* document) {
    std::vector<bigint_type> markers;

    auto page_count = GetPageCount(document);
    for (size_type page_number = 1; page_number <= page_count; page_number++) {
        auto marker = GetPageMarker(document, page_number);
        markers.push_back(marker);
    }

    return markers;
}

// A new letter sized page with a marker, not yet in the page tree
static void CreatePage(
    DocumentHandle* document,
    bigint_type marker,
    HandleGuard<PageObjectHandle, PageObject_Release>& page
) {
    ASSERT_EQ(PageObject_CreateFromDocument(document, page.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<RectangleHandle, Rectangle_Release> media_box;
    ASSERT_EQ(Rectangle_Create(media_box.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftXReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetLowerLeftYReal(media_box, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightXReal(media_box, 612), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Rectangle_SetUpperRightYReal(media_box, 792), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_SetMediaBox(page, media_box), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);
    InsertPageMarker(page_dictionary, marker);
}

static void AppendNewPage(DocumentHandle* document, bigint_type marker) {
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    CreatePage(document, marker, page);

    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    GetPageTree(document, page_tree);
    ASSERT_EQ(PageTree_AppendPage(page_tree, page), VANILLAPDF_ERROR_SUCCESS);
}

static void InsertNewPage(DocumentHandle* document, size_type page_number, bigint_type marker) {
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    CreatePage(document, marker, page);

    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    GetPageTree(document, page_tree);
    ASSERT_EQ(PageTree_InsertPage(page_tree, page_number, page), VANILLAPDF_ERROR_SUCCESS);
}

static void RemovePage(DocumentHandle* document, size_type page_number) {
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    GetPageTree(document, page_tree);
    ASSERT_EQ(PageTree_RemovePage(page_tree, page_number), VANILLAPDF_ERROR_SUCCESS);
}

// Settings with the owner password "owner" and the user password USER_PASSWORD
static void CreateEncryptionSettings(HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release>& encryption_settings) {
    const std::string owner_password = "owner";
    HandleGuard<BufferHandle, Buffer_Release> owner_password_buffer;
    HandleGuard<BufferHandle, Buffer_Release> user_password_buffer;
    ASSERT_EQ(Buffer_CreateFromData(owner_password.data(), owner_password.size(), owner_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(USER_PASSWORD.data(), USER_PASSWORD.size(), user_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, EncryptionAlgorithmType_AES), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, 256), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, owner_password_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, user_password_buffer), VANILLAPDF_ERROR_SUCCESS);
}

// Saves a new document of the given number of pages, marked 1, 2, 3 and so on.
// With encrypted set, the document is encrypted with USER_PASSWORD.
static void CreateSavedDocument(
    size_type page_count,
    bool encrypted,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& saved_stream
) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    // A new document has one page
    ASSERT_NO_FATAL_FAILURE(SetPageMarker(source_document, 1, 1));
    for (size_type page_number = 2; page_number <= page_count; page_number++) {
        ASSERT_NO_FATAL_FAILURE(AppendNewPage(source_document, page_number));
    }

    if (encrypted) {
        HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
        ASSERT_NO_FATAL_FAILURE(CreateEncryptionSettings(encryption_settings));
        ASSERT_EQ(Document_AddEncryption(source_document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<FileHandle, File_Release> saved_file;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_stream, "saved.pdf", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(source_document, saved_file), VANILLAPDF_ERROR_SUCCESS);
}

// The test certificate is self-signed, so the first pass extracts it and the
// second trusts it
static void ExpectSignatureIsValid(DigitalSignatureHandle* signature, DocumentHandle* document) {
    HandleGuard<TrustedCertificateStoreHandle, TrustedCertificateStore_Release> trust_store;
    ASSERT_EQ(TrustedCertificateStore_Create(trust_store.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> result;
    ASSERT_EQ(DigitalSignatureExtensions_Verify(signature, document, trust_store, nullptr, result.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> signer_certificate;
    ASSERT_EQ(SignatureVerificationResult_GetSignerCertificate(result, signer_certificate.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(TrustedCertificateStore_AddCertificateFromDER(trust_store, signer_certificate), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<SignatureVerificationResultHandle, SignatureVerificationResult_Release> trusted_result;
    ASSERT_EQ(DigitalSignatureExtensions_Verify(signature, document, trust_store, nullptr, trusted_result.out()), VANILLAPDF_ERROR_SUCCESS);

    SignatureVerificationStatusType status = SignatureStatus_Undefined;
    ASSERT_EQ(SignatureVerificationResult_GetStatus(trusted_result, &status), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(status, SignatureStatus_Valid);
}

// Verifies the only signature field of the document
static void ExpectOnlySignatureIsValid(DocumentHandle* document) {
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<InteractiveFormHandle, InteractiveForm_Release> form;
    HandleGuard<FieldTreeHandle, FieldTree_Release> field_tree;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetAcroForm(catalog, form.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InteractiveForm_GetFieldTree(form, field_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type field_count = 0;
    ASSERT_EQ(FieldTree_GetFieldCount(field_tree, &field_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(field_count, 1u);

    HandleGuard<FieldHandle, Field_Release> field;
    HandleGuard<SignatureFieldHandle, SignatureField_Release> signature_field;
    HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> signature;
    ASSERT_EQ(FieldTree_GetField(field_tree, 0, field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureField_FromField(field, signature_field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(SignatureField_GetValue(signature_field, signature.out()), VANILLAPDF_ERROR_SUCCESS);
    ExpectSignatureIsValid(signature, document);
}

// The new page and the root of the page tree, which lists it
TEST(IncrementalPageEdit, AddedPageIsReadBack) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(2, false, saved_stream));
    auto saved_bytes = ReadWholeStream(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    ASSERT_NO_FATAL_FAILURE(AppendNewPage(document, 3));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadWholeStream(output_stream);
    auto update = GetUpdate(saved_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 2u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    auto markers = GetPageMarkers(reopened);
    EXPECT_EQ(markers, std::vector<bigint_type>({ 1, 2, 3 }));
}

// Only the root of the page tree, which no longer lists the page
TEST(IncrementalPageEdit, RemovedPageIsGone) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(3, false, saved_stream));
    auto saved_bytes = ReadWholeStream(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    ASSERT_NO_FATAL_FAILURE(RemovePage(document, 2));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadWholeStream(output_stream);
    auto update = GetUpdate(saved_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 1u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    auto markers = GetPageMarkers(reopened);
    EXPECT_EQ(markers, std::vector<bigint_type>({ 1, 3 }));
}

// A page is added and saved, then removed and saved again. The second update
// extends the first, and holds only the root of the page tree.
TEST(IncrementalPageEdit, AddedThenRemovedPageStacksTwoUpdates) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(2, false, saved_stream));
    auto saved_bytes = ReadWholeStream(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    ASSERT_NO_FATAL_FAILURE(AppendNewPage(document, 3));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> added_stream;
    ASSERT_EQ(SaveIncremental(document, "added.pdf", added_stream), VANILLAPDF_ERROR_SUCCESS);

    auto added_bytes = ReadWholeStream(added_stream);
    auto added_update = GetUpdate(saved_bytes, added_bytes);
    auto added_object_count = CountObjects(added_update);
    EXPECT_EQ(added_object_count, 2u);

    HandleGuard<FileHandle, File_Release> added_file;
    HandleGuard<DocumentHandle, Document_Release> added_document;
    OpenDocument(added_stream, "added.pdf", added_file, added_document);
    ASSERT_NO_FATAL_FAILURE(RemovePage(added_document, 3));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> removed_stream;
    ASSERT_EQ(SaveIncremental(added_document, "removed.pdf", removed_stream), VANILLAPDF_ERROR_SUCCESS);

    auto removed_bytes = ReadWholeStream(removed_stream);
    auto removed_update = GetUpdate(added_bytes, removed_bytes);
    auto removed_object_count = CountObjects(removed_update);
    EXPECT_EQ(removed_object_count, 1u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(removed_stream, "removed.pdf", reopened_file, reopened);

    auto markers = GetPageMarkers(reopened);
    EXPECT_EQ(markers, std::vector<bigint_type>({ 1, 2 }));
}

// Pages are added and removed, then the document is written whole. The
// written file has no change of its own, and a later change saves alone.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/840
TEST(IncrementalPageEdit, WrittenFileOfEditedPagesSavesOnlyLaterChange) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(3, false, saved_stream));

    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(saved_stream, "saved.pdf", source_file, source_document);
    ASSERT_NO_FATAL_FAILURE(AppendNewPage(source_document, 4));
    ASSERT_NO_FATAL_FAILURE(RemovePage(source_document, 1));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> written_stream;
    HandleGuard<FileHandle, File_Release> written_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(written_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(written_stream, "written.pdf", written_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, source_file, written_file), VANILLAPDF_ERROR_SUCCESS);
    auto written_bytes = ReadWholeStream(written_stream);

    // The written document, as the caller holds it after the write
    HandleGuard<DocumentHandle, Document_Release> written_document;
    ASSERT_EQ(Document_OpenFile(written_file, written_document.out()), VANILLAPDF_ERROR_SUCCESS);

    auto written_markers = GetPageMarkers(written_document);
    EXPECT_EQ(written_markers, std::vector<bigint_type>({ 2, 3, 4 }));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> unchanged_stream;
    ASSERT_EQ(SaveIncremental(written_document, "unchanged.pdf", unchanged_stream), VANILLAPDF_ERROR_SUCCESS);

    auto unchanged_bytes = ReadWholeStream(unchanged_stream);
    EXPECT_EQ(unchanged_bytes, written_bytes);

    ASSERT_NO_FATAL_FAILURE(SetPageMarker(written_document, 1, 20));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(written_document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadWholeStream(output_stream);
    auto update = GetUpdate(written_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 1u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    auto markers = GetPageMarkers(reopened);
    EXPECT_EQ(markers, std::vector<bigint_type>({ 20, 3, 4 }));
}

// The page tree and the only page are in an object stream. The new page goes
// before it, and the update holds the new page and the root, as plain objects.
TEST(IncrementalPageEdit, PageInsertedIntoObjectStreamFileIsReadBack) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    ASSERT_NO_FATAL_FAILURE(CreateFileFromFixture(XREF_STREAM_OBJSTM_PDF, XREF_STREAM_OBJSTM_PDF_SIZE, fixture_stream));
    auto fixture_bytes = ReadWholeStream(fixture_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(fixture_stream, "xref-stream-objstm.pdf", file, document);
    ASSERT_NO_FATAL_FAILURE(InsertNewPage(document, 1, 7));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadWholeStream(output_stream);
    auto update = GetUpdate(fixture_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 2u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    // The page of the fixture carries no marker
    auto markers = GetPageMarkers(reopened);
    EXPECT_EQ(markers, std::vector<bigint_type>({ 7, 0 }));
}

// A page is added to a signed document. The update holds the page and the
// root of the page tree, and the signature still verifies.
TEST(IncrementalPageEdit, PageAddedToSignedDocumentKeepsTheSignature) {
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
        SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningKey(settings, signing_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetDigest(settings, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(2, false, saved_stream));

    HandleGuard<FileHandle, File_Release> saved_file;
    HandleGuard<DocumentHandle, Document_Release> saved_document;
    OpenDocument(saved_stream, "saved.pdf", saved_file, saved_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_output_file;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(signed_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(signed_stream, "signed.pdf", signed_output_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Sign(saved_document, signed_output_file, settings), VANILLAPDF_ERROR_SUCCESS);
    auto signed_bytes = ReadWholeStream(signed_stream);

    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    OpenDocument(signed_stream, "signed.pdf", signed_file, signed_document);
    ASSERT_NO_FATAL_FAILURE(AppendNewPage(signed_document, 3));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(signed_document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadWholeStream(output_stream);
    auto update = GetUpdate(signed_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 2u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    auto markers = GetPageMarkers(reopened);
    EXPECT_EQ(markers, std::vector<bigint_type>({ 1, 2, 3 }));
    ExpectOnlySignatureIsValid(reopened);
}

// A page with a string entry is added to an encrypted document. The update
// encrypts the string with the key of the document.
TEST(IncrementalPageEdit, PageAddedToEncryptedDocumentIsEncrypted) {
    const std::string string_marker = "VanillaPlainTextMarker";

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(1, true, saved_stream));
    auto saved_bytes = ReadWholeStream(saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document, USER_PASSWORD);
    ASSERT_NO_FATAL_FAILURE(AppendNewPage(document, 2));

    {
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
        ASSERT_NO_FATAL_FAILURE(GetPageDictionary(document, 2, page_dictionary));

        HandleGuard<NameObjectHandle, NameObject_Release> key;
        HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string;
        HandleGuard<StringObjectHandle, StringObject_Release> string;
        HandleGuard<ObjectHandle, Object_Release> string_object;
        ASSERT_EQ(NameObject_CreateFromEncodedString(PAGE_STRING_MARKER_KEY, key.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(LiteralStringObject_CreateFromDecodedString(string_marker.c_str(), literal_string.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(LiteralStringObject_ToStringObject(literal_string, string.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(StringObject_ToObject(string, string_object.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(DictionaryObject_Insert(page_dictionary, key, string_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadWholeStream(output_stream);
    auto update = GetUpdate(saved_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 2u);

    // The string is not in the update as plain text
    EXPECT_EQ(update.find(string_marker), std::string::npos);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened, USER_PASSWORD);

    auto markers = GetPageMarkers(reopened);
    EXPECT_EQ(markers, std::vector<bigint_type>({ 1, 2 }));

    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    ASSERT_NO_FATAL_FAILURE(GetPageDictionary(reopened, 2, page_dictionary));

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<ObjectHandle, Object_Release> marker_object;
    HandleGuard<StringObjectHandle, StringObject_Release> marker_string;
    HandleGuard<BufferHandle, Buffer_Release> marker_buffer;
    ASSERT_EQ(NameObject_CreateFromEncodedString(PAGE_STRING_MARKER_KEY, key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(page_dictionary, key, marker_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_FromObject(marker_object, marker_string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_GetValue(marker_string, marker_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type marker_data = nullptr;
    size_type marker_size = 0;
    ASSERT_EQ(Buffer_GetData(marker_buffer, &marker_data, &marker_size), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(std::string(marker_data, marker_size), string_marker);
}

// The pages of another document are appended. The update holds the copied
// objects and the root of the page tree, never an object of the target again.
TEST(IncrementalPageEdit, AppendedDocumentIsReadBack) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> target_stream;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> appended_stream;
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(2, false, target_stream));
    ASSERT_NO_FATAL_FAILURE(CreateSavedDocument(3, false, appended_stream));
    auto target_bytes = ReadWholeStream(target_stream);

    HandleGuard<FileHandle, File_Release> target_file;
    HandleGuard<DocumentHandle, Document_Release> target_document;
    HandleGuard<FileHandle, File_Release> appended_file;
    HandleGuard<DocumentHandle, Document_Release> appended_document;
    OpenDocument(target_stream, "target.pdf", target_file, target_document);
    OpenDocument(appended_stream, "appended.pdf", appended_file, appended_document);
    ASSERT_EQ(Document_AppendDocument(target_document, appended_document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(target_document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadWholeStream(output_stream);
    auto update = GetUpdate(target_bytes, output_bytes);

    // The three copied pages and the root of the page tree
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 4u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    auto markers = GetPageMarkers(reopened);
    EXPECT_EQ(markers, std::vector<bigint_type>({ 1, 2, 1, 2, 3 }));
}

// The object numbers of all pages, in page order
static std::vector<biguint_type> GetPageObjectNumbers(DocumentHandle* document) {
    std::vector<biguint_type> object_numbers;

    auto page_count = GetPageCount(document);
    for (size_type page_number = 1; page_number <= page_count; page_number++) {
        HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
        HandleGuard<ObjectHandle, Object_Release> page_object;
        GetPageDictionary(document, page_number, page_dictionary);
        EXPECT_EQ(DictionaryObject_ToObject(page_dictionary, page_object.out()), VANILLAPDF_ERROR_SUCCESS);

        biguint_type object_number = 0;
        EXPECT_EQ(Object_GetObjectNumber(page_object, &object_number), VANILLAPDF_ERROR_SUCCESS);
        object_numbers.push_back(object_number);
    }

    return object_numbers;
}

// A page of a nested page tree is removed: the update holds the root and the
// intermediate node that listed the page, both with a lower /Count. The pages
// of the fixture are objects 5 to 9, and page 4 (object 8) is the first page
// of the second intermediate node.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/842
TEST(IncrementalPageEdit, RemovedPageOfNestedTreeIsGone) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    ASSERT_NO_FATAL_FAILURE(CreateFileFromFixture(NESTED_PAGES_PDF, NESTED_PAGES_PDF_SIZE, fixture_stream));
    auto fixture_bytes = ReadWholeStream(fixture_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(fixture_stream, "nested-pages.pdf", file, document);

    auto fixture_object_numbers = GetPageObjectNumbers(document);
    ASSERT_EQ(fixture_object_numbers, std::vector<biguint_type>({ 5, 6, 7, 8, 9 }));
    ASSERT_NO_FATAL_FAILURE(RemovePage(document, 4));

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> output_stream;
    ASSERT_EQ(SaveIncremental(document, "incremental.pdf", output_stream), VANILLAPDF_ERROR_SUCCESS);

    auto output_bytes = ReadWholeStream(output_stream);
    auto update = GetUpdate(fixture_bytes, output_bytes);
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 2u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened;
    OpenDocument(output_stream, "incremental.pdf", reopened_file, reopened);

    auto object_numbers = GetPageObjectNumbers(reopened);
    EXPECT_EQ(object_numbers, std::vector<biguint_type>({ 5, 6, 7, 9 }));
}

} // namespace incremental_page_edit
