#include "unittest.h"
#include "handle_guard.h"
#include "test_data.h"

namespace documents {

TEST(DocumentEncryptionSettings, CreateRelease) {
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(encryption_settings.get(), nullptr);
}

TEST(DocumentEncryptionSettings, PermissionsFlagMaxValue) {
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;

    UserAccessPermissionFlags permissions_flags = static_cast<UserAccessPermissionFlags>(
        UserAccessPermissionFlag_PrintDegraded | UserAccessPermissionFlag_ModifyContents |
        UserAccessPermissionFlag_CopyAndExtract | UserAccessPermissionFlag_AddAnnotations |
        UserAccessPermissionFlag_FillForms | UserAccessPermissionFlag_ExtractText |
        UserAccessPermissionFlag_AssembleDocument | UserAccessPermissionFlag_PrintFaithful);
    UserAccessPermissionFlags permissions_flags_check = UserAccessPermissionFlag_None;

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(encryption_settings.get(), nullptr);

    ASSERT_EQ(DocumentEncryptionSettings_SetUserAccessPermissions(encryption_settings, permissions_flags), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_GetUserAccessPermissions(encryption_settings, &permissions_flags_check), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(permissions_flags, permissions_flags_check);
}

void EncryptDocument(
    std::string owner_password,
    std::string user_password,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length,
    UserAccessPermissionFlags user_permissions,
    EncryptionAccessType expected_user_password_access) {

    HandleGuard<FileHandle, File_Release> memory_file;
    HandleGuard<DocumentHandle, Document_Release> memory_document;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;

    HandleGuard<FileHandle, File_Release> destination_save_file;
    HandleGuard<FileHandle, File_Release> destination_load_file;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;

    boolean_type destination_is_encrypted = VANILLAPDF_RV_FALSE;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(io_stream.get(), nullptr);

    ASSERT_EQ(File_CreateStream(io_stream, "temp", memory_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(memory_file.get(), nullptr);

    ASSERT_EQ(Document_CreateFile(memory_file, memory_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(memory_document.get(), nullptr);

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(encryption_settings.get(), nullptr);

    ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, encryption_algorithm), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, encryption_key_length), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserAccessPermissions(encryption_settings, user_permissions), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> owner_password_buffer;
    HandleGuard<BufferHandle, Buffer_Release> user_password_buffer;

    ASSERT_EQ(Buffer_CreateFromData(owner_password.data(), owner_password.length(), owner_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(user_password.data(), user_password.length(), user_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_NE(owner_password_buffer.get(), nullptr);
    ASSERT_NE(user_password_buffer.get(), nullptr);

    ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, owner_password_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, user_password_buffer), VANILLAPDF_ERROR_SUCCESS);

    // Not encrypted yet
    EncryptionAccessType source_access = EncryptionAccess_Owner;
    ASSERT_EQ(File_GetEncryptionAccess(memory_file, &source_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(source_access, EncryptionAccess_None);

    integer_type source_permissions = 0;
    EXPECT_EQ(File_GetUserAccessPermissions(memory_file, &source_permissions), VANILLAPDF_ERROR_INVALID_OPERATION);

    // Add encryption dictionary and initialize keys
    ASSERT_EQ(Document_AddEncryption(memory_document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);

    // Whoever added the encryption has owner access
    ASSERT_EQ(File_GetEncryptionAccess(memory_file, &source_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(source_access, EncryptionAccess_Owner);

    // Create the destination stream file for output
    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(destination_io_stream.get(), nullptr);

    ASSERT_EQ(File_CreateStream(destination_io_stream, "temp_destination", destination_save_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(destination_save_file.get(), nullptr);

    // Save the file into destination memory stream
    ASSERT_EQ(Document_SaveFile(memory_document, destination_save_file), VANILLAPDF_ERROR_SUCCESS);

    // The written file takes over the key and the access of the source
    EncryptionAccessType saved_access = EncryptionAccess_None;
    ASSERT_EQ(File_GetEncryptionAccess(destination_save_file, &saved_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(saved_access, EncryptionAccess_Owner);

    // Check the destination file for consistency
    ASSERT_EQ(File_OpenStream(destination_io_stream, "temp_destination", destination_load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(destination_load_file.get(), nullptr);

    ASSERT_EQ(File_Initialize(destination_load_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_IsEncrypted(destination_load_file, &destination_is_encrypted), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(destination_is_encrypted, VANILLAPDF_RV_TRUE);

    // Nothing has been decrypted yet
    EncryptionAccessType destination_access = EncryptionAccess_Owner;
    ASSERT_EQ(File_GetEncryptionAccess(destination_load_file, &destination_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(destination_access, EncryptionAccess_None);

    // The permissions do not require the file to be unlocked.
    // ISO 32000 Table 22: bits 1 and 2 are reserved and shall be 0.
    integer_type destination_permissions = 0;
    ASSERT_EQ(File_GetUserAccessPermissions(destination_load_file, &destination_permissions), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(destination_permissions & 0x3, 0);

    ASSERT_EQ(File_SetEncryptionPassword(destination_load_file, user_password.data()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_GetEncryptionAccess(destination_load_file, &destination_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(destination_access, expected_user_password_access);

    ASSERT_EQ(File_SetEncryptionPassword(destination_load_file, owner_password.data()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_GetEncryptionAccess(destination_load_file, &destination_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(destination_access, EncryptionAccess_Owner);

    // A wrong password keeps the previous access
    ASSERT_EQ(File_SetEncryptionPassword(destination_load_file, "wrong"), VANILLAPDF_ERROR_INVALID_PASSWORD);
    ASSERT_EQ(File_GetEncryptionAccess(destination_load_file, &destination_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(destination_access, EncryptionAccess_Owner);
}

void EncryptDocumentExpectingError(
    std::string owner_password,
    std::string user_password,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length,
    UserAccessPermissionFlags user_permissions,
    error_type expected_encryption_result) {

    HandleGuard<FileHandle, File_Release> memory_file;
    HandleGuard<DocumentHandle, Document_Release> memory_document;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(io_stream.get(), nullptr);

    ASSERT_EQ(File_CreateStream(io_stream, "temp", memory_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(memory_file.get(), nullptr);

    ASSERT_EQ(Document_CreateFile(memory_file, memory_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(memory_document.get(), nullptr);

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(encryption_settings.get(), nullptr);

    ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, encryption_algorithm), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, encryption_key_length), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserAccessPermissions(encryption_settings, user_permissions), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> owner_password_buffer;
    HandleGuard<BufferHandle, Buffer_Release> user_password_buffer;

    ASSERT_EQ(Buffer_CreateFromData(owner_password.data(), owner_password.length(), owner_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(user_password.data(), user_password.length(), user_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_NE(owner_password_buffer.get(), nullptr);
    ASSERT_NE(user_password_buffer.get(), nullptr);

    ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, owner_password_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, user_password_buffer), VANILLAPDF_ERROR_SUCCESS);

    // The requested configuration cannot be expressed by the standard security handler.
    // Encryption must be refused rather than silently substituting another algorithm.
    ASSERT_EQ(Document_AddEncryption(memory_document, encryption_settings), expected_encryption_result);
}

TEST(Document, Encrypt_RC4_40) {
    EncryptDocument("owner", "user", EncryptionAlgorithmType_RC4, 40, UserAccessPermissionFlag_None, EncryptionAccess_User);
}

TEST(Document, Encrypt_RC4_128) {
    EncryptDocument("owner", "user", EncryptionAlgorithmType_RC4, 128, UserAccessPermissionFlag_None, EncryptionAccess_User);
}

TEST(Document, Encrypt_AES_128) {
    EncryptDocument("owner", "user", EncryptionAlgorithmType_AES, 128, UserAccessPermissionFlag_None, EncryptionAccess_User);
}

TEST(Document, Encrypt_AES_256) {
    EncryptDocument("owner", "user", EncryptionAlgorithmType_AES, 256, UserAccessPermissionFlag_None, EncryptionAccess_User);
}

// The owner password is checked first, so a password that is both grants owner access
TEST(Document, Encrypt_RC4_128_SamePasswords) {
    EncryptDocument("secret", "secret", EncryptionAlgorithmType_RC4, 128, UserAccessPermissionFlag_None, EncryptionAccess_Owner);
}

TEST(Document, Encrypt_AES_256_SamePasswords) {
    EncryptDocument("secret", "secret", EncryptionAlgorithmType_AES, 256, UserAccessPermissionFlag_None, EncryptionAccess_Owner);
}

const std::string ENCRYPTED_TEST_DATA = "Encrypted test data";

// Encrypt a new document with one page, which holds ENCRYPTED_TEST_DATA under the /TestData key,
// and save it into destination_io_stream
void SaveEncryptedDocument(
    std::string owner_password,
    std::string user_password,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& destination_io_stream) {

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_io_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_io_stream, "source", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> owner_password_buffer;
    HandleGuard<BufferHandle, Buffer_Release> user_password_buffer;

    ASSERT_EQ(Buffer_CreateFromData(owner_password.data(), owner_password.length(), owner_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(user_password.data(), user_password.length(), user_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, encryption_algorithm), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, encryption_key_length), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, owner_password_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, user_password_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_AddEncryption(source_document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);

    EncryptionAccessType source_access = EncryptionAccess_None;
    ASSERT_EQ(File_GetEncryptionAccess(source_file, &source_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(source_access, EncryptionAccess_Owner);

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> pages;
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> page_dictionary;

    ASSERT_EQ(Document_GetCatalog(source_document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, pages.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(source_document, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(pages, page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(page, page_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key_name;
    HandleGuard<BufferHandle, Buffer_Release> data_buffer;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> literal_string;
    HandleGuard<StringObjectHandle, StringObject_Release> string_object;
    HandleGuard<ObjectHandle, Object_Release> string_as_object;

    ASSERT_EQ(NameObject_CreateFromEncodedString("TestData", key_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(ENCRYPTED_TEST_DATA.data(), ENCRYPTED_TEST_DATA.size(), data_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedBuffer(data_buffer, literal_string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(literal_string, string_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_ToObject(string_object, string_as_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(page_dictionary, key_name, string_as_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<FileHandle, File_Release> destination_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_io_stream, "destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(source_document, destination_file), VANILLAPDF_ERROR_SUCCESS);
}

// Read ENCRYPTED_TEST_DATA from the last page of the document, which decrypts it
void VerifyEncryptedTestData(DocumentHandle* document) {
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

    HandleGuard<NameObjectHandle, NameObject_Release> key_name;
    HandleGuard<ObjectHandle, Object_Release> found_object;
    HandleGuard<StringObjectHandle, StringObject_Release> found_string;
    HandleGuard<BufferHandle, Buffer_Release> found_buffer;

    ASSERT_EQ(NameObject_CreateFromEncodedString("TestData", key_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(page_dictionary, key_name, found_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_FromObject(found_object, found_string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_GetValue(found_string, found_buffer.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type found_data = nullptr;
    size_type found_length = 0;
    ASSERT_EQ(Buffer_GetData(found_buffer, &found_data, &found_length), VANILLAPDF_ERROR_SUCCESS);

    std::string found_value(found_data, found_length);
    EXPECT_EQ(found_value, ENCRYPTED_TEST_DATA);
}

// ISO 32000 Algorithm 3, step (a): without an owner password the user password is the owner password.
// An empty owner password must not unlock the document without the user password.
void EncryptDocumentWithoutOwnerPassword(EncryptionAlgorithmType encryption_algorithm, integer_type encryption_key_length) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    SaveEncryptedDocument("", "user", encryption_algorithm, encryption_key_length, io_stream);

    HandleGuard<FileHandle, File_Release> load_file;
    HandleGuard<DocumentHandle, Document_Release> load_document;

    ASSERT_EQ(File_OpenStream(io_stream, "destination", load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(load_file), VANILLAPDF_ERROR_SUCCESS);

    EncryptionAccessType access = EncryptionAccess_Owner;
    ASSERT_EQ(File_SetEncryptionPassword(load_file, ""), VANILLAPDF_ERROR_INVALID_PASSWORD);
    ASSERT_EQ(File_GetEncryptionAccess(load_file, &access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(access, EncryptionAccess_None);

    ASSERT_EQ(File_SetEncryptionPassword(load_file, "user"), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_GetEncryptionAccess(load_file, &access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(access, EncryptionAccess_Owner);

    ASSERT_EQ(Document_OpenFile(load_file, load_document.out()), VANILLAPDF_ERROR_SUCCESS);
    VerifyEncryptedTestData(load_document);
}

TEST(Document, Encrypt_RC4_128_WithoutOwnerPassword) {
    EncryptDocumentWithoutOwnerPassword(EncryptionAlgorithmType_RC4, 128);
}

TEST(Document, Encrypt_AES_256_WithoutOwnerPassword) {
    EncryptDocumentWithoutOwnerPassword(EncryptionAlgorithmType_AES, 256);
}

// A file with an empty user password is unlocked when its first encrypted object is read
void EncryptDocumentWithoutUserPassword(EncryptionAlgorithmType encryption_algorithm, integer_type encryption_key_length) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    SaveEncryptedDocument("owner", "", encryption_algorithm, encryption_key_length, io_stream);

    HandleGuard<FileHandle, File_Release> load_file;
    HandleGuard<DocumentHandle, Document_Release> load_document;

    ASSERT_EQ(File_OpenStream(io_stream, "destination", load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(load_file), VANILLAPDF_ERROR_SUCCESS);

    EncryptionAccessType access = EncryptionAccess_Owner;
    ASSERT_EQ(File_GetEncryptionAccess(load_file, &access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(access, EncryptionAccess_None);

    ASSERT_EQ(Document_OpenFile(load_file, load_document.out()), VANILLAPDF_ERROR_SUCCESS);
    VerifyEncryptedTestData(load_document);

    ASSERT_EQ(File_GetEncryptionAccess(load_file, &access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(access, EncryptionAccess_User);
}

TEST(Document, Encrypt_RC4_128_WithoutUserPassword) {
    EncryptDocumentWithoutUserPassword(EncryptionAlgorithmType_RC4, 128);
}

TEST(Document, Encrypt_AES_256_WithoutUserPassword) {
    EncryptDocumentWithoutUserPassword(EncryptionAlgorithmType_AES, 256);
}

// PDF defines exactly two AES crypt filter methods: AESV2 (128-bit) and AESV3 (256-bit).
// There is no crypt filter for any other key size, so these combinations are rejected
// instead of being silently downgraded to RC4.
TEST(Document, Encrypt_AES_40_Rejected) {
    EncryptDocumentExpectingError("owner", "user", EncryptionAlgorithmType_AES, 40, UserAccessPermissionFlag_None, VANILLAPDF_ERROR_PARAMETER_VALUE);
}

TEST(Document, Encrypt_AES_192_Rejected) {
    EncryptDocumentExpectingError("owner", "user", EncryptionAlgorithmType_AES, 192, UserAccessPermissionFlag_None, VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// RC4 keys range from 40 to 128 bits. /V 2 cannot express a longer key, and the
// resulting document would be rejected by conformant readers.
TEST(Document, Encrypt_RC4_256_Rejected) {
    EncryptDocumentExpectingError("owner", "user", EncryptionAlgorithmType_RC4, 256, UserAccessPermissionFlag_None, VANILLAPDF_ERROR_PARAMETER_VALUE);
}

// Parameterized test for AES encryption roundtrip with various string sizes.
// Verifies that encrypt→save→reopen→decrypt preserves the original data.
// Uses sizes that are not multiples of the AES block size (16) to exercise
// PKCS#7 padding correctness. Runs for both AES-128 (V=4, R=4) and AES-256
// (V=5, R=6), which use entirely different key derivation schemes.
struct AESRoundtripParam {
    std::string name;
    std::string test_data;
    integer_type key_length;
};

class AESEncryptionRoundtrip : public ::testing::TestWithParam<AESRoundtripParam> {
};

TEST_P(AESEncryptionRoundtrip, VerifyStringContent) {
    auto param = GetParam();

    // Create source document in memory
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> src_io;
    HandleGuard<FileHandle, File_Release> src_file;
    HandleGuard<DocumentHandle, Document_Release> src_doc;
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> enc_settings;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(src_io.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(src_io, "src", src_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(src_file, src_doc.out()), VANILLAPDF_ERROR_SUCCESS);

    // Configure AES encryption at the parameterized key length
    HandleGuard<BufferHandle, Buffer_Release> owner_pw;
    HandleGuard<BufferHandle, Buffer_Release> user_pw;
    std::string owner_password = "owner";
    std::string user_password = "user";

    ASSERT_EQ(DocumentEncryptionSettings_Create(enc_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(enc_settings, EncryptionAlgorithmType_AES), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(enc_settings, param.key_length), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserAccessPermissions(enc_settings, UserAccessPermissionFlag_None), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(owner_password.data(), owner_password.length(), owner_pw.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(user_password.data(), user_password.length(), user_pw.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(enc_settings, owner_pw), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(enc_settings, user_pw), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_AddEncryption(src_doc, enc_settings), VANILLAPDF_ERROR_SUCCESS);

    // Insert a test string into the page dictionary under a custom key.
    // Page dictionaries survive save/reopen and their string values are
    // encrypted, so this exercises the full AES encrypt→decrypt roundtrip.
    HandleGuard<CatalogHandle, Catalog_Release> src_catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> src_pages;
    HandleGuard<PageObjectHandle, PageObject_Release> src_page;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> src_page_dict;

    ASSERT_EQ(Document_GetCatalog(src_doc, src_catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(src_catalog, src_pages.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(src_doc, src_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(src_pages, src_page), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(src_page, src_page_dict.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<NameObjectHandle, NameObject_Release> key_name;
    HandleGuard<BufferHandle, Buffer_Release> data_buf;
    HandleGuard<LiteralStringObjectHandle, LiteralStringObject_Release> str_obj;
    HandleGuard<StringObjectHandle, StringObject_Release> str_base;
    HandleGuard<ObjectHandle, Object_Release> str_as_obj;

    ASSERT_EQ(NameObject_CreateFromEncodedString("TestData", key_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(param.test_data.data(), param.test_data.size(), data_buf.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_CreateFromEncodedBuffer(data_buf, str_obj.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LiteralStringObject_ToStringObject(str_obj, str_base.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_ToObject(str_base, str_as_obj.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(src_page_dict, key_name, str_as_obj, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    // Save encrypted document to memory
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> dst_io;
    HandleGuard<FileHandle, File_Release> dst_save_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(dst_io.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(dst_io, "dst", dst_save_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(src_doc, dst_save_file), VANILLAPDF_ERROR_SUCCESS);

    // Reopen the encrypted document and navigate to the page
    HandleGuard<FileHandle, File_Release> dst_load_file;
    HandleGuard<DocumentHandle, Document_Release> dst_doc;

    ASSERT_EQ(File_OpenStream(dst_io, "dst", dst_load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(dst_load_file), VANILLAPDF_ERROR_SUCCESS);

    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;
    ASSERT_EQ(File_IsEncrypted(dst_load_file, &is_encrypted), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(is_encrypted, VANILLAPDF_RV_TRUE);
    ASSERT_EQ(File_SetEncryptionPassword(dst_load_file, user_password.data()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_OpenFile(dst_load_file, dst_doc.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<CatalogHandle, Catalog_Release> dst_catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> dst_pages;
    HandleGuard<PageObjectHandle, PageObject_Release> dst_page;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dst_page_dict;

    ASSERT_EQ(Document_GetCatalog(dst_doc, dst_catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(dst_catalog, dst_pages.out()), VANILLAPDF_ERROR_SUCCESS);

    size_type page_count = 0;
    ASSERT_EQ(PageTree_GetPageCount(dst_pages, &page_count), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_GE(page_count, 1u);

    ASSERT_EQ(PageTree_GetPage(dst_pages, page_count, dst_page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_GetBaseObject(dst_page, dst_page_dict.out()), VANILLAPDF_ERROR_SUCCESS);

    // Read back the test string and verify content matches
    HandleGuard<NameObjectHandle, NameObject_Release> read_key;
    HandleGuard<ObjectHandle, Object_Release> read_obj;
    ASSERT_EQ(NameObject_CreateFromEncodedString("TestData", read_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(dst_page_dict, read_key, read_obj.out()), VANILLAPDF_ERROR_SUCCESS);

    ObjectType read_type = ObjectType_Undefined;
    ASSERT_EQ(Object_GetObjectType(read_obj, &read_type), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(read_type, ObjectType_String);

    HandleGuard<StringObjectHandle, StringObject_Release> read_str;
    ASSERT_EQ(StringObject_FromObject(read_obj, read_str.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<BufferHandle, Buffer_Release> read_buf;
    ASSERT_EQ(StringObject_GetValue(read_str, read_buf.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type read_data = nullptr;
    size_type read_len = 0;
    ASSERT_EQ(Buffer_GetData(read_buf, &read_data, &read_len), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(read_len, param.test_data.size());
    for (size_type i = 0; i < read_len; ++i) {
        EXPECT_EQ(read_data[i], param.test_data[i]);
    }
}

INSTANTIATE_TEST_SUITE_P(
    EncryptionPadding,
    AESEncryptionRoundtrip,
    ::testing::Values(
        // AES-128 (V=4, R=4)
        AESRoundtripParam{"aes128_1byte",  "X", 128},
        AESRoundtripParam{"aes128_5bytes", "Hello", 128},
        AESRoundtripParam{"aes128_15bytes", "FifteenBytesXX!", 128},
        AESRoundtripParam{"aes128_16bytes", "SixteenBytes!!!!", 128},
        AESRoundtripParam{"aes128_17bytes", "SeventeenBytesXX!", 128},
        AESRoundtripParam{"aes128_31bytes", "ThirtyOneBytesOfTestDataHere!!!", 128},
        AESRoundtripParam{"aes128_32bytes", "ThirtyTwoBytesOfTestDataGoHere!!", 128},
        AESRoundtripParam{"aes128_33bytes", "ThirtyThreeBytesOfTestDataGoHere!", 128},

        // AES-256 (V=5, R=6)
        AESRoundtripParam{"aes256_1byte",  "X", 256},
        AESRoundtripParam{"aes256_5bytes", "Hello", 256},
        AESRoundtripParam{"aes256_15bytes", "FifteenBytesXX!", 256},
        AESRoundtripParam{"aes256_16bytes", "SixteenBytes!!!!", 256},
        AESRoundtripParam{"aes256_17bytes", "SeventeenBytesXX!", 256},
        AESRoundtripParam{"aes256_31bytes", "ThirtyOneBytesOfTestDataHere!!!", 256},
        AESRoundtripParam{"aes256_32bytes", "ThirtyTwoBytesOfTestDataGoHere!!", 256},
        AESRoundtripParam{"aes256_33bytes", "ThirtyThreeBytesOfTestDataGoHere!", 256}
    ),
    [](const ::testing::TestParamInfo<AESRoundtripParam>& info) {
        return info.param.name;
    }
);

TEST(Document, Sign) {

    HandleGuard<FileHandle, File_Release> source_memory_file;
    HandleGuard<DocumentHandle, Document_Release> source_memory_document;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;

    HandleGuard<DocumentSignatureSettingsHandle, DocumentSignatureSettings_Release> signature_settings;
    HandleGuard<DateHandle, Date_Release> signing_time;
    HandleGuard<SigningKeyHandle, SigningKey_Release> signing_key;
    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> signature_pkcs12_key;
    HandleGuard<BufferHandle, Buffer_Release> signing_key_data;

    HandleGuard<FileHandle, File_Release> destination_file;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(io_stream.get(), nullptr);

    ASSERT_EQ(File_CreateStream(io_stream, "temp", source_memory_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(source_memory_file.get(), nullptr);

    ASSERT_EQ(Document_CreateFile(source_memory_file, source_memory_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(source_memory_document.get(), nullptr);

    // Create the destination stream file for output
    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(destination_io_stream.get(), nullptr);

    ASSERT_EQ(File_CreateStream(destination_io_stream, "temp_destination", destination_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(destination_file.get(), nullptr);

    // Configure the signature settings
    ASSERT_EQ(DocumentSignatureSettings_Create(signature_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_settings.get(), nullptr);

    ASSERT_EQ(Buffer_CreateFromData(reinterpret_cast<string_type>(SIGNING_CERTIFICATE), sizeof(SIGNING_CERTIFICATE), signing_key_data.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key_data.get(), nullptr);

    ASSERT_EQ(PKCS12Key_CreateFromBuffer(signing_key_data, nullptr, signature_pkcs12_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_pkcs12_key.get(), nullptr);

    ASSERT_EQ(PKCS12Key_ToSigningKey(signature_pkcs12_key, signing_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_key.get(), nullptr);

    ASSERT_EQ(Date_CreateCurrent(signing_time.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signing_time.get(), nullptr);

    ASSERT_EQ(DocumentSignatureSettings_SetSigningKey(signature_settings, signing_key), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetDigest(signature_settings, MessageDigestAlgorithmType_SHA256), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentSignatureSettings_SetSigningTime(signature_settings, signing_time), VANILLAPDF_ERROR_SUCCESS);

    // Sign the document and save it to the destination file
    ASSERT_EQ(Document_Sign(source_memory_document, destination_file, signature_settings), VANILLAPDF_ERROR_SUCCESS);
}

TEST(Document, ButtonFieldConversion) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dict;
    HandleGuard<NameObjectHandle, NameObject_Release> ft_key;
    HandleGuard<NameObjectHandle, NameObject_Release> btn_value;
    HandleGuard<FieldHandle, Field_Release> field;
    HandleGuard<ButtonFieldHandle, ButtonField_Release> button_field;
    HandleGuard<FieldHandle, Field_Release> field_back;
    FieldType field_type = FieldType_Undefined;

    ASSERT_EQ(DictionaryObject_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dict.get(), nullptr);

    ASSERT_EQ(NameObject_CreateFromDecodedString("FT", ft_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromDecodedString("Btn", btn_value.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DictionaryObject_Insert(dict, ft_key, reinterpret_cast<ObjectHandle*>(btn_value.get()), VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Field_CreateFromDictionary(dict, field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field.get(), nullptr);

    ASSERT_EQ(Field_GetType(field, &field_type), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(field_type, FieldType_Button);

    ASSERT_EQ(ButtonField_FromField(field, button_field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(button_field.get(), nullptr);

    ASSERT_EQ(ButtonField_ToField(button_field, field_back.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field_back.get(), nullptr);
}

TEST(Document, TextFieldConversion) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dict;
    HandleGuard<NameObjectHandle, NameObject_Release> ft_key;
    HandleGuard<NameObjectHandle, NameObject_Release> tx_value;
    HandleGuard<FieldHandle, Field_Release> field;
    HandleGuard<TextFieldHandle, TextField_Release> text_field;
    HandleGuard<FieldHandle, Field_Release> field_back;
    FieldType field_type = FieldType_Undefined;

    ASSERT_EQ(DictionaryObject_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dict.get(), nullptr);

    ASSERT_EQ(NameObject_CreateFromDecodedString("FT", ft_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromDecodedString("Tx", tx_value.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DictionaryObject_Insert(dict, ft_key, reinterpret_cast<ObjectHandle*>(tx_value.get()), VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Field_CreateFromDictionary(dict, field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field.get(), nullptr);

    ASSERT_EQ(Field_GetType(field, &field_type), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(field_type, FieldType_Text);

    ASSERT_EQ(TextField_FromField(field, text_field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(text_field.get(), nullptr);

    ASSERT_EQ(TextField_ToField(text_field, field_back.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field_back.get(), nullptr);
}

TEST(Document, ChoiceFieldConversion) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dict;
    HandleGuard<NameObjectHandle, NameObject_Release> ft_key;
    HandleGuard<NameObjectHandle, NameObject_Release> ch_value;
    HandleGuard<FieldHandle, Field_Release> field;
    HandleGuard<ChoiceFieldHandle, ChoiceField_Release> choice_field;
    HandleGuard<FieldHandle, Field_Release> field_back;
    FieldType field_type = FieldType_Undefined;

    ASSERT_EQ(DictionaryObject_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dict.get(), nullptr);

    ASSERT_EQ(NameObject_CreateFromDecodedString("FT", ft_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromDecodedString("Ch", ch_value.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DictionaryObject_Insert(dict, ft_key, reinterpret_cast<ObjectHandle*>(ch_value.get()), VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Field_CreateFromDictionary(dict, field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field.get(), nullptr);

    ASSERT_EQ(Field_GetType(field, &field_type), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(field_type, FieldType_Choice);

    ASSERT_EQ(ChoiceField_FromField(field, choice_field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(choice_field.get(), nullptr);

    ASSERT_EQ(ChoiceField_ToField(choice_field, field_back.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field_back.get(), nullptr);
}

TEST(Document, SignatureFieldConversion) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dict;
    HandleGuard<NameObjectHandle, NameObject_Release> ft_key;
    HandleGuard<NameObjectHandle, NameObject_Release> sig_value;
    HandleGuard<FieldHandle, Field_Release> field;
    HandleGuard<SignatureFieldHandle, SignatureField_Release> signature_field;
    HandleGuard<FieldHandle, Field_Release> field_back;
    FieldType field_type = FieldType_Undefined;

    ASSERT_EQ(DictionaryObject_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dict.get(), nullptr);

    ASSERT_EQ(NameObject_CreateFromDecodedString("FT", ft_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(NameObject_CreateFromDecodedString("Sig", sig_value.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DictionaryObject_Insert(dict, ft_key, reinterpret_cast<ObjectHandle*>(sig_value.get()), VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Field_CreateFromDictionary(dict, field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field.get(), nullptr);

    ASSERT_EQ(Field_GetType(field, &field_type), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(field_type, FieldType_Signature);

    ASSERT_EQ(SignatureField_FromField(field, signature_field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(signature_field.get(), nullptr);

    ASSERT_EQ(SignatureField_ToField(signature_field, field_back.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field_back.get(), nullptr);
}

TEST(Document, NonTerminalFieldCreation) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> dict;
    HandleGuard<FieldHandle, Field_Release> field;
    FieldType field_type = FieldType_Undefined;

    ASSERT_EQ(DictionaryObject_Create(dict.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(dict.get(), nullptr);

    ASSERT_EQ(Field_CreateFromDictionary(dict, field.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(field.get(), nullptr);

    ASSERT_EQ(Field_GetType(field, &field_type), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(field_type, FieldType_NonTerminal);
}

} /* documents */
