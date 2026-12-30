#include "unittest.h"
#include "handle_guard.h"
#include "test_data.h"
#include "test_fixtures.h"

#include "vanillapdf/c_vanillapdf_api.h"

#include <string>

namespace incremental_signing {

// A document opened from a file is signed as an incremental update (12.8.1):
// the earlier bytes stay unchanged, so an earlier signature still verifies.
// A new document has no earlier revision and is written whole.

// The whole stream. The signer moves the output position back to write the
// signature, so the output position is not the size of the stream.
static std::string ReadAll(InputOutputStreamHandle* stream) {
    EXPECT_EQ(InputOutputStream_SetInputPosition(stream, 0), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputStreamHandle, InputStream_Release> input_stream;
    HandleGuard<BufferHandle, Buffer_Release> stream_buffer;
    EXPECT_EQ(InputOutputStream_ToInputStream(stream, input_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(InputStream_ToBuffer(input_stream, stream_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type data = nullptr;
    size_type size = 0;
    EXPECT_EQ(Buffer_GetData(stream_buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);
    std::string result(data, size);

    EXPECT_EQ(InputOutputStream_SetInputPosition(stream, 0), VANILLAPDF_ERROR_SUCCESS);
    return result;
}

static void CreateSettings(HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release>& settings) {
    HandleGuard<BufferHandle, Buffer_Release> pkcs12_buffer;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> pkcs12_key;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE),
        SIGNING_CERTIFICATE_SIZE, pkcs12_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_CreateFromBuffer(pkcs12_buffer, nullptr, pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PKCS12Key_ToSigningKey(pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DocumentSignatureSettings_Create(settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningKey(settings, signing_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetDigest(settings, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
}

static error_type SignInto(
    DocumentHandle* document,
    const char* name,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& signed_stream
) {
    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    CreateSettings(settings);

    HandleGuard<FileHandle, File_Release> signed_file;
    EXPECT_EQ(InputOutputStream_CreateFromMemory(signed_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(File_CreateStream(signed_stream, name, signed_file.out()), VANILLAPDF_ERROR_SUCCESS);

    return Document_Sign(document, signed_file, settings);
}

// Signs a new one page document
static void CreateSignedDocument(HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& signed_stream) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(SignInto(source_document, "signed.pdf", signed_stream), VANILLAPDF_ERROR_SUCCESS);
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

// Verifies every signature field of the document, and counts them
static void ExpectSignaturesAreValid(DocumentHandle* document, size_type expected_signature_count) {
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<InteractiveFormHandle, InteractiveForm_Release> form;
    HandleGuard<FieldTreeHandle, FieldTree_Release> field_tree;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetAcroForm(catalog, form.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InteractiveForm_GetFieldTree(form, field_tree.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type field_count = 0;
    ASSERT_EQ(FieldTree_GetFieldCount(field_tree, &field_count), VANILLAPDF_ERROR_SUCCESS);

    size_type signature_count = 0;
    for (size_type index = 0; index < field_count; ++index) {
        HandleGuard<FieldHandle, Field_Release> field;
        ASSERT_EQ(FieldTree_GetField(field_tree, index, field.out()), VANILLAPDF_ERROR_SUCCESS);

        FieldType field_type = FieldType_Undefined;
        ASSERT_EQ(Field_GetType(field, &field_type), VANILLAPDF_ERROR_SUCCESS);
        if (field_type != FieldType_Signature) {
            continue;
        }

        HandleGuard<SignatureFieldHandle, SignatureField_Release> signature_field;
        HandleGuard<DigitalSignatureHandle, DigitalSignature_Release> signature;
        ASSERT_EQ(SignatureField_FromField(field, signature_field.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(SignatureField_GetValue(signature_field, signature.out()), VANILLAPDF_ERROR_SUCCESS);

        ExpectSignatureIsValid(signature, document);
        signature_count += 1;
    }

    EXPECT_EQ(signature_count, expected_signature_count);
}

TEST(IncrementalSigning, SecondSignatureKeepsTheFirst) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> first_stream;
    CreateSignedDocument(first_stream);
    auto first_bytes = ReadAll(first_stream);

    HandleGuard<FileHandle, File_Release> first_file;
    HandleGuard<DocumentHandle, Document_Release> first_document;
    OpenDocument(first_stream, "signed.pdf", first_file, first_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> second_stream;
    ASSERT_EQ(SignInto(first_document, "resigned.pdf", second_stream), VANILLAPDF_ERROR_SUCCESS);

    // The second signature is appended, the first revision stays unchanged
    auto second_bytes = ReadAll(second_stream);
    ASSERT_GT(second_bytes.size(), first_bytes.size());
    EXPECT_EQ(second_bytes.compare(0, first_bytes.size(), first_bytes), 0);

    HandleGuard<FileHandle, File_Release> second_file;
    HandleGuard<DocumentHandle, Document_Release> second_document;
    OpenDocument(second_stream, "resigned.pdf", second_file, second_document);
    ExpectSignaturesAreValid(second_document, 2);
}

// Writes the bytes of a signed document with a startxref that points nowhere,
// so the parser recovers the structure by scanning the objects
static void CreateRecoveredDocument(
    InputOutputStreamHandle* signed_stream,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& recovered_stream,
    HandleGuard<FileHandle, File_Release>& recovered_file,
    HandleGuard<DocumentHandle, Document_Release>& recovered_document
) {
    auto signed_bytes = ReadAll(signed_stream);

    const std::string startxref_keyword = "startxref";
    auto startxref_position = signed_bytes.rfind(startxref_keyword);
    ASSERT_NE(startxref_position, std::string::npos);

    auto offset_begin = signed_bytes.find_first_of("0123456789", startxref_position + startxref_keyword.size());
    auto offset_end = signed_bytes.find_first_not_of("0123456789", offset_begin);
    ASSERT_NE(offset_begin, std::string::npos);
    ASSERT_NE(offset_end, std::string::npos);

    // Offset 1 is inside the file header, there is no cross-reference section
    auto offset_length = offset_end - offset_begin;
    std::string wrong_offset(offset_length, '0');
    wrong_offset.back() = '1';
    signed_bytes.replace(offset_begin, offset_length, wrong_offset);

    HandleGuard<BufferHandle, Buffer_Release> recovered_buffer;
    ASSERT_EQ(Buffer_CreateFromData(signed_bytes.data(), static_cast<size_type>(signed_bytes.size()), recovered_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_CreateFromMemory(recovered_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputOutputStream_WriteBuffer(recovered_stream, recovered_buffer), VANILLAPDF_ERROR_SUCCESS);

    OpenDocument(recovered_stream, "recovered.pdf", recovered_file, recovered_document);

    boolean_type is_recovered = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(File_IsRecovered(recovered_file, &is_recovered), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(is_recovered, VANILLAPDF_RV_TRUE);
}

// A recovered file has no section an update could refer to with /Prev, so it is
// written whole, which would break the signature it already carries
TEST(IncrementalSigning, RecoveredSignedDocumentIsRefused) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    CreateSignedDocument(signed_stream);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> recovered_stream;
    HandleGuard<FileHandle, File_Release> recovered_file;
    HandleGuard<DocumentHandle, Document_Release> recovered_document;
    CreateRecoveredDocument(signed_stream, recovered_stream, recovered_file, recovered_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> resigned_stream;
    EXPECT_EQ(SignInto(recovered_document, "resigned.pdf", resigned_stream), VANILLAPDF_ERROR_NOT_SUPPORTED);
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

// The update is encrypted with the key of the document, and the signature
// still verifies over the encrypted bytes
static void ExpectEncryptedDocumentIsSigned(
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

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    ASSERT_EQ(SignInto(document, "signed.pdf", signed_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    OpenDocument(signed_stream, "signed.pdf", signed_file, signed_document);

    if (!user_password.empty()) {
        ASSERT_EQ(File_SetEncryptionPassword(signed_file, user_password.c_str()), VANILLAPDF_ERROR_SUCCESS);
    }

    ExpectSignaturesAreValid(signed_document, 1);
}

TEST(IncrementalSigning, EncryptedDocumentWithEmptyPassword_RC4) {
    ExpectEncryptedDocumentIsSigned("", EncryptionAlgorithmType_RC4, 128);
}

TEST(IncrementalSigning, EncryptedDocumentWithEmptyPassword_AES) {
    ExpectEncryptedDocumentIsSigned("", EncryptionAlgorithmType_AES, 256);
}

TEST(IncrementalSigning, EncryptedDocumentWithUserPassword_RC4) {
    ExpectEncryptedDocumentIsSigned("user", EncryptionAlgorithmType_RC4, 128);
}

TEST(IncrementalSigning, EncryptedDocumentWithUserPassword_AES) {
    ExpectEncryptedDocumentIsSigned("user", EncryptionAlgorithmType_AES, 256);
}

// A new document has no earlier revision, so it is written whole as before
TEST(IncrementalSigning, NewDocumentIsSigned) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    CreateSignedDocument(signed_stream);

    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    OpenDocument(signed_stream, "signed.pdf", signed_file, signed_document);
    ExpectSignaturesAreValid(signed_document, 1);
}

// The original bytes keep their encryption, so a document whose encryption
// was changed is written whole, the same way as a new document
TEST(IncrementalSigning, UnsignedDocumentWithChangedEncryptionIsSigned) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    CreateEncryptedDocument("", EncryptionAlgorithmType_AES, 256, saved_stream);

    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<DocumentHandle, Document_Release> document;
    OpenDocument(saved_stream, "saved.pdf", file, document);
    ASSERT_EQ(Document_RemoveEncryption(document), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    ASSERT_EQ(SignInto(document, "signed.pdf", signed_stream), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    OpenDocument(signed_stream, "signed.pdf", signed_file, signed_document);
    ExpectSignaturesAreValid(signed_document, 1);
}

// Writing the signed document whole with a new encryption would break the
// signature it already carries
TEST(IncrementalSigning, SignedDocumentWithChangedEncryptionIsRefused) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    CreateSignedDocument(signed_stream);

    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    OpenDocument(signed_stream, "signed.pdf", signed_file, signed_document);

    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
    CreateEncryptionSettings("user", EncryptionAlgorithmType_AES, 256, encryption_settings);
    ASSERT_EQ(Document_AddEncryption(signed_document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> resigned_stream;
    EXPECT_EQ(SignInto(signed_document, "resigned.pdf", resigned_stream), VANILLAPDF_ERROR_NOT_SUPPORTED);
}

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

// A certification signature with /P 1 permits no changes at all (12.8.2.2),
// an incremental update would break it too
TEST(IncrementalSigning, CertifiedDocumentWithoutChangesIsRefused) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> certified_stream;
    CreateFileFromFixture(CERTIFIED_NO_CHANGES_PDF, CERTIFIED_NO_CHANGES_PDF_SIZE, certified_stream);

    HandleGuard<FileHandle, File_Release> certified_file;
    HandleGuard<DocumentHandle, Document_Release> certified_document;
    OpenDocument(certified_stream, "certified-no-changes.pdf", certified_file, certified_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    EXPECT_EQ(SignInto(certified_document, "signed.pdf", signed_stream), VANILLAPDF_ERROR_NOT_SUPPORTED);
}

// A certification signature with /P 2 permits signing, the certification
// stays valid next to the new signature
TEST(IncrementalSigning, CertifiedDocumentWithFormFillingIsSigned) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> certified_stream;
    CreateFileFromFixture(CERTIFIED_FORM_FILLING_PDF, CERTIFIED_FORM_FILLING_PDF_SIZE, certified_stream);
    auto certified_bytes = ReadAll(certified_stream);

    HandleGuard<FileHandle, File_Release> certified_file;
    HandleGuard<DocumentHandle, Document_Release> certified_document;
    OpenDocument(certified_stream, "certified-form-filling.pdf", certified_file, certified_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    ASSERT_EQ(SignInto(certified_document, "signed.pdf", signed_stream), VANILLAPDF_ERROR_SUCCESS);

    auto signed_bytes = ReadAll(signed_stream);
    ASSERT_GT(signed_bytes.size(), certified_bytes.size());
    EXPECT_EQ(signed_bytes.compare(0, certified_bytes.size(), certified_bytes), 0);

    HandleGuard<FileHandle, File_Release> signed_file;
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    OpenDocument(signed_stream, "signed.pdf", signed_file, signed_document);
    ExpectSignaturesAreValid(signed_document, 2);
}

// The number of indirect objects in the bytes
static size_t CountObjects(const std::string& bytes) {
    size_t object_count = 0;
    for (auto position = bytes.find(" obj"); std::string::npos != position; position = bytes.find(" obj", position + 1)) {
        object_count += 1;
    }

    return object_count;
}

// A private integer entry on the first page
static void SetPageMarker(DocumentHandle* document, bigint_type value) {
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> page_tree;
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, page_tree.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_GetPage(page_tree, 1, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> integer;
    HandleGuard<ObjectHandle, Object_Release> integer_object;
    ASSERT_EQ(NameObject_CreateFromEncodedString("VanillaMarker", key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(value, integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(integer, integer_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, key, integer_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

// A signature of a file written by FileWriter_Write appends only the signature,
// the same as a signature of the written bytes opened again. The writer
// recorded every written object as a change, and the signature repeated them.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/840
TEST(IncrementalSigning, SignatureOfWrittenFileAppendsOnlyTheSignature) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> fixture_stream;
    CreateFileFromFixture(XREF_STREAM_OBJSTM_PDF, XREF_STREAM_OBJSTM_PDF_SIZE, fixture_stream);

    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    OpenDocument(fixture_stream, "xref-stream-objstm.pdf", source_file, source_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> written_stream;
    HandleGuard<FileHandle, File_Release> written_file;
    HandleGuard<FileWriterHandle, FileWriter_Release> writer;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(written_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(written_stream, "written.pdf", written_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Create(writer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(FileWriter_Write(writer, source_file, written_file), VANILLAPDF_ERROR_SUCCESS);
    auto written_bytes = ReadAll(written_stream);

    // The written document, as the caller holds it after the write
    HandleGuard<DocumentHandle, Document_Release> written_document;
    ASSERT_EQ(Document_OpenFile(written_file, written_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    ASSERT_EQ(SignInto(written_document, "signed.pdf", signed_stream), VANILLAPDF_ERROR_SUCCESS);

    auto signed_bytes = ReadAll(signed_stream);
    ASSERT_GT(signed_bytes.size(), written_bytes.size());
    EXPECT_EQ(signed_bytes.compare(0, written_bytes.size(), written_bytes), 0);

    // The written bytes, opened again
    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened_document;
    OpenDocument(written_stream, "written.pdf", reopened_file, reopened_document);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> reopened_signed_stream;
    ASSERT_EQ(SignInto(reopened_document, "reopened-signed.pdf", reopened_signed_stream), VANILLAPDF_ERROR_SUCCESS);

    auto reopened_signed_bytes = ReadAll(reopened_signed_stream);
    ASSERT_GT(reopened_signed_bytes.size(), written_bytes.size());

    auto signed_update = signed_bytes.substr(written_bytes.size());
    auto reopened_signed_update = reopened_signed_bytes.substr(written_bytes.size());
    auto signed_object_count = CountObjects(signed_update);
    auto reopened_signed_object_count = CountObjects(reopened_signed_update);
    EXPECT_EQ(signed_object_count, reopened_signed_object_count);

    HandleGuard<FileHandle, File_Release> check_file;
    HandleGuard<DocumentHandle, Document_Release> check_document;
    OpenDocument(signed_stream, "signed.pdf", check_file, check_document);
    ExpectSignaturesAreValid(check_document, 1);
}

// A new document is signed by a full write. A change of the signed document
// afterwards appends only the changed page. The signature dictionary keeps
// its placeholders in memory, because the signer fills /ByteRange and
// /Contents in the written bytes only, and the update repeated it.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/840
TEST(IncrementalSigning, ChangeOfSignedNewDocumentKeepsTheSignature) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "source.pdf", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> settings;
    CreateSettings(settings);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> signed_stream;
    HandleGuard<FileHandle, File_Release> signed_file;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(signed_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(signed_stream, "signed.pdf", signed_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Sign(source_document, signed_file, settings), VANILLAPDF_ERROR_SUCCESS);
    auto signed_bytes = ReadAll(signed_stream);

    // The signed document, as the caller holds it after the signature
    HandleGuard<DocumentHandle, Document_Release> signed_document;
    ASSERT_EQ(Document_OpenFile(signed_file, signed_document.out()), VANILLAPDF_ERROR_SUCCESS);
    SetPageMarker(signed_document, 42);

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> changed_stream;
    HandleGuard<FileHandle, File_Release> changed_file;
    ASSERT_EQ(InputOutputStream_CreateFromMemory(changed_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(changed_stream, "changed.pdf", changed_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveIncrementalFile(signed_document, changed_file), VANILLAPDF_ERROR_SUCCESS);

    auto changed_bytes = ReadAll(changed_stream);
    ASSERT_GT(changed_bytes.size(), signed_bytes.size());
    EXPECT_EQ(changed_bytes.compare(0, signed_bytes.size(), signed_bytes), 0);

    // The update holds one object, the page
    auto update = changed_bytes.substr(signed_bytes.size());
    auto object_count = CountObjects(update);
    EXPECT_EQ(object_count, 1u);

    HandleGuard<FileHandle, File_Release> reopened_file;
    HandleGuard<DocumentHandle, Document_Release> reopened_document;
    OpenDocument(changed_stream, "changed.pdf", reopened_file, reopened_document);
    ExpectSignaturesAreValid(reopened_document, 1);
}

} // namespace incremental_signing
