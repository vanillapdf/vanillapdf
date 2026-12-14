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

// Creates an empty document, encrypts it with the passwords and saves it into destination_io_stream
void SaveEncryptedDocument(
    std::string owner_password,
    std::string user_password,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length,
    UserAccessPermissionFlags user_permissions,
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& destination_io_stream) {

    HandleGuard<FileHandle, File_Release> memory_file;
    HandleGuard<DocumentHandle, Document_Release> memory_document;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;

    HandleGuard<FileHandle, File_Release> destination_save_file;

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
    EncryptionAccessType source_access = EncryptionAccessType_Owner;
    ASSERT_EQ(File_GetEncryptionAccess(memory_file, &source_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(source_access, EncryptionAccessType_None);

    integer_type source_permissions = 0;
    EXPECT_EQ(File_GetUserAccessPermissions(memory_file, &source_permissions), VANILLAPDF_ERROR_INVALID_OPERATION);

    // Add encryption dictionary and initialize keys
    ASSERT_EQ(Document_AddEncryption(memory_document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);

    // Whoever added the encryption has owner access
    ASSERT_EQ(File_GetEncryptionAccess(memory_file, &source_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(source_access, EncryptionAccessType_Owner);

    // Create the destination stream file for output
    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(destination_io_stream.get(), nullptr);

    ASSERT_EQ(File_CreateStream(destination_io_stream, "temp_destination", destination_save_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(destination_save_file.get(), nullptr);

    // Save the file into destination memory stream
    ASSERT_EQ(Document_SaveFile(memory_document, destination_save_file), VANILLAPDF_ERROR_SUCCESS);

    // The written file takes over the key and the access of the source
    EncryptionAccessType saved_access = EncryptionAccessType_None;
    ASSERT_EQ(File_GetEncryptionAccess(destination_save_file, &saved_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(saved_access, EncryptionAccessType_Owner);
}

// Opens the document saved in io_stream, checks that it is encrypted and that the password unlocks it
void ExpectPasswordOpensDocument(InputOutputStreamHandle* io_stream, const std::string& password) {
    HandleGuard<FileHandle, File_Release> load_file;
    boolean_type is_encrypted = VANILLAPDF_RV_FALSE;

    ASSERT_EQ(File_OpenStream(io_stream, "temp_destination", load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(load_file.get(), nullptr);

    ASSERT_EQ(File_Initialize(load_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_IsEncrypted(load_file, &is_encrypted), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(is_encrypted, VANILLAPDF_RV_TRUE);

    ASSERT_EQ(File_SetEncryptionPassword(load_file, password.c_str()), VANILLAPDF_ERROR_SUCCESS);
}

void EncryptDocument(
    std::string owner_password,
    std::string user_password,
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length,
    UserAccessPermissionFlags user_permissions,
    EncryptionAccessType expected_user_password_access) {

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;

    ASSERT_NO_FATAL_FAILURE(SaveEncryptedDocument(owner_password, user_password, encryption_algorithm, encryption_key_length, user_permissions, destination_io_stream));

    // Check the destination file for consistency
    HandleGuard<FileHandle, File_Release> destination_load_file;
    boolean_type destination_is_encrypted = VANILLAPDF_RV_FALSE;

    ASSERT_EQ(File_OpenStream(destination_io_stream, "temp_destination", destination_load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NE(destination_load_file.get(), nullptr);

    ASSERT_EQ(File_Initialize(destination_load_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_IsEncrypted(destination_load_file, &destination_is_encrypted), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(destination_is_encrypted, VANILLAPDF_RV_TRUE);

    // Nothing has been decrypted yet
    EncryptionAccessType destination_access = EncryptionAccessType_Owner;
    ASSERT_EQ(File_GetEncryptionAccess(destination_load_file, &destination_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(destination_access, EncryptionAccessType_None);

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
    EXPECT_EQ(destination_access, EncryptionAccessType_Owner);

    // A wrong password keeps the previous access
    ASSERT_EQ(File_SetEncryptionPassword(destination_load_file, "wrong"), VANILLAPDF_ERROR_INVALID_PASSWORD);
    ASSERT_EQ(File_GetEncryptionAccess(destination_load_file, &destination_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(destination_access, EncryptionAccessType_Owner);

    // The user password after the owner password does not lower the access
    ASSERT_EQ(File_SetEncryptionPassword(destination_load_file, user_password.data()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_GetEncryptionAccess(destination_load_file, &destination_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(destination_access, EncryptionAccessType_Owner);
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
    EncryptDocument("owner", "user", EncryptionAlgorithmType_RC4, 40, UserAccessPermissionFlag_None, EncryptionAccessType_User);
}

TEST(Document, Encrypt_RC4_128) {
    EncryptDocument("owner", "user", EncryptionAlgorithmType_RC4, 128, UserAccessPermissionFlag_None, EncryptionAccessType_User);
}

TEST(Document, Encrypt_AES_128) {
    EncryptDocument("owner", "user", EncryptionAlgorithmType_AES, 128, UserAccessPermissionFlag_None, EncryptionAccessType_User);
}

TEST(Document, Encrypt_AES_256) {
    EncryptDocument("owner", "user", EncryptionAlgorithmType_AES, 256, UserAccessPermissionFlag_None, EncryptionAccessType_User);
}

// The owner password is checked first, so a password that is both grants owner access
TEST(Document, Encrypt_RC4_128_SamePasswords) {
    EncryptDocument("secret", "secret", EncryptionAlgorithmType_RC4, 128, UserAccessPermissionFlag_None, EncryptionAccessType_Owner);
}

TEST(Document, Encrypt_AES_256_SamePasswords) {
    EncryptDocument("secret", "secret", EncryptionAlgorithmType_AES, 256, UserAccessPermissionFlag_None, EncryptionAccessType_Owner);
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

    EncryptionAccessType source_access = EncryptionAccessType_None;
    ASSERT_EQ(File_GetEncryptionAccess(source_file, &source_access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(source_access, EncryptionAccessType_Owner);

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
    ASSERT_NO_FATAL_FAILURE(SaveEncryptedDocument("", "user", encryption_algorithm, encryption_key_length, io_stream));

    HandleGuard<FileHandle, File_Release> load_file;
    HandleGuard<DocumentHandle, Document_Release> load_document;

    ASSERT_EQ(File_OpenStream(io_stream, "destination", load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(load_file), VANILLAPDF_ERROR_SUCCESS);

    EncryptionAccessType access = EncryptionAccessType_Owner;
    ASSERT_EQ(File_SetEncryptionPassword(load_file, ""), VANILLAPDF_ERROR_INVALID_PASSWORD);
    ASSERT_EQ(File_GetEncryptionAccess(load_file, &access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(access, EncryptionAccessType_None);

    ASSERT_EQ(File_SetEncryptionPassword(load_file, "user"), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_GetEncryptionAccess(load_file, &access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(access, EncryptionAccessType_Owner);

    ASSERT_EQ(Document_OpenFile(load_file, load_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(VerifyEncryptedTestData(load_document));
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
    ASSERT_NO_FATAL_FAILURE(SaveEncryptedDocument("owner", "", encryption_algorithm, encryption_key_length, io_stream));

    HandleGuard<FileHandle, File_Release> load_file;
    HandleGuard<DocumentHandle, Document_Release> load_document;

    ASSERT_EQ(File_OpenStream(io_stream, "destination", load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(load_file), VANILLAPDF_ERROR_SUCCESS);

    EncryptionAccessType access = EncryptionAccessType_Owner;
    ASSERT_EQ(File_GetEncryptionAccess(load_file, &access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(access, EncryptionAccessType_None);

    ASSERT_EQ(Document_OpenFile(load_file, load_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(VerifyEncryptedTestData(load_document));

    ASSERT_EQ(File_GetEncryptionAccess(load_file, &access), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(access, EncryptionAccessType_User);
}

TEST(Document, Encrypt_RC4_128_WithoutUserPassword) {
    EncryptDocumentWithoutUserPassword(EncryptionAlgorithmType_RC4, 128);
}

TEST(Document, Encrypt_AES_256_WithoutUserPassword) {
    EncryptDocumentWithoutUserPassword(EncryptionAlgorithmType_AES, 256);
}

// Up to revision 4, the standard security handler pads or truncates a password to exactly 32 bytes
// (ISO 32000-1, 7.6.3.3, Algorithm 2, step a). A longer password must not overflow the padding.
// Revision 6 truncates a password to 127 bytes and has no padding.
static const std::string LONG_OWNER_PASSWORD = "owner-password-that-is-longer-than-32-bytes";
static const std::string LONG_USER_PASSWORD = "user-password-that-is-longer-than-32-bytes";

struct PasswordLengthParam {
    PasswordLengthParam(
        std::string name,
        EncryptionAlgorithmType encryption_algorithm,
        integer_type encryption_key_length,
        std::string owner_password,
        std::string user_password)
        : name(name),
        encryption_algorithm(encryption_algorithm),
        encryption_key_length(encryption_key_length),
        owner_password(owner_password),
        user_password(user_password) {
    }

    std::string name;
    EncryptionAlgorithmType encryption_algorithm;
    integer_type encryption_key_length;
    std::string owner_password;
    std::string user_password;
};

class PasswordLength : public ::testing::TestWithParam<PasswordLengthParam> {
protected:
    void SaveDocument(HandleGuard<InputOutputStreamHandle, InputOutputStream_Release>& io_stream) {
        const auto& param = GetParam();
        SaveEncryptedDocument(param.owner_password, param.user_password, param.encryption_algorithm, param.encryption_key_length, UserAccessPermissionFlag_None, io_stream);
    }
};

// Each password opens the document it was encrypted with
TEST_P(PasswordLength, OwnerPasswordOpensDocument) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    ASSERT_NO_FATAL_FAILURE(SaveDocument(io_stream));
    ExpectPasswordOpensDocument(io_stream, GetParam().owner_password);
}

TEST_P(PasswordLength, UserPasswordOpensDocument) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    ASSERT_NO_FATAL_FAILURE(SaveDocument(io_stream));
    ExpectPasswordOpensDocument(io_stream, GetParam().user_password);
}

INSTANTIATE_TEST_SUITE_P(
    Document,
    PasswordLength,
    ::testing::Values(
        PasswordLengthParam("rc4_40_long", EncryptionAlgorithmType_RC4, 40, LONG_OWNER_PASSWORD, LONG_USER_PASSWORD),
        PasswordLengthParam("rc4_128_long", EncryptionAlgorithmType_RC4, 128, LONG_OWNER_PASSWORD, LONG_USER_PASSWORD),
        PasswordLengthParam("aes_128_32_bytes", EncryptionAlgorithmType_AES, 128, std::string(32, 'o'), std::string(32, 'u')),
        PasswordLengthParam("aes_128_33_bytes", EncryptionAlgorithmType_AES, 128, std::string(33, 'o'), std::string(33, 'u')),
        PasswordLengthParam("aes_128_long", EncryptionAlgorithmType_AES, 128, LONG_OWNER_PASSWORD, LONG_USER_PASSWORD),
        PasswordLengthParam("aes_256_long", EncryptionAlgorithmType_AES, 256, LONG_OWNER_PASSWORD, LONG_USER_PASSWORD)
    ),
    [](const ::testing::TestParamInfo<PasswordLengthParam>& info) {
        return info.param.name;
    }
);

// Up to revision 4, the bytes after the first 32 bytes of a password are ignored,
// so the first 32 bytes alone open the document
using PasswordTruncation = PasswordLength;

TEST_P(PasswordTruncation, OwnerPasswordPrefixOpensDocument) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    ASSERT_NO_FATAL_FAILURE(SaveDocument(io_stream));

    auto owner_password_prefix = GetParam().owner_password.substr(0, 32);
    ExpectPasswordOpensDocument(io_stream, owner_password_prefix);
}

TEST_P(PasswordTruncation, UserPasswordPrefixOpensDocument) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    ASSERT_NO_FATAL_FAILURE(SaveDocument(io_stream));

    auto user_password_prefix = GetParam().user_password.substr(0, 32);
    ExpectPasswordOpensDocument(io_stream, user_password_prefix);
}

INSTANTIATE_TEST_SUITE_P(
    Document,
    PasswordTruncation,
    ::testing::Values(
        PasswordLengthParam("rc4_40_long", EncryptionAlgorithmType_RC4, 40, LONG_OWNER_PASSWORD, LONG_USER_PASSWORD),
        PasswordLengthParam("rc4_128_long", EncryptionAlgorithmType_RC4, 128, LONG_OWNER_PASSWORD, LONG_USER_PASSWORD),
        PasswordLengthParam("aes_128_long", EncryptionAlgorithmType_AES, 128, LONG_OWNER_PASSWORD, LONG_USER_PASSWORD)
    ),
    [](const ::testing::TestParamInfo<PasswordLengthParam>& info) {
        return info.param.name;
    }
);

// Finds the encryption dictionary through the trailer of the newest cross-reference section
void FindEncryptionDictionary(FileHandle* file, HandleGuard<DictionaryObjectHandle, DictionaryObject_Release>& result) {
    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    HandleGuard<NameObjectHandle, NameObject_Release> encrypt_key;
    HandleGuard<ObjectHandle, Object_Release> encrypt_object;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> encrypt_reference;
    HandleGuard<ObjectHandle, Object_Release> encryption_object;

    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    // The library writes the encryption dictionary as an indirect object
    ASSERT_EQ(NameObject_CreateFromDecodedString("Encrypt", encrypt_key.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(trailer, encrypt_key, encrypt_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(encrypt_object, encrypt_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(encrypt_reference, encryption_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_FromObject(encryption_object, result.out()), VANILLAPDF_ERROR_SUCCESS);
}

// Changes the length of a string entry of the encryption dictionary in memory.
// A shorter length cuts the value, a longer length appends bytes 0xAB.
void ChangeEncryptionEntryLength(FileHandle* file, const std::string& key, size_t length) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> encryption_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> key_name;
    HandleGuard<ObjectHandle, Object_Release> value_object;
    HandleGuard<StringObjectHandle, StringObject_Release> value_string;
    HandleGuard<BufferHandle, Buffer_Release> value;

    ASSERT_NO_FATAL_FAILURE(FindEncryptionDictionary(file, encryption_dictionary));

    ASSERT_EQ(NameObject_CreateFromDecodedString(key.c_str(), key_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(encryption_dictionary, key_name, value_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_FromObject(value_object, value_string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_GetValue(value_string, value.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type value_data = nullptr;
    size_type value_size = 0;
    ASSERT_EQ(Buffer_GetData(value, &value_data, &value_size), VANILLAPDF_ERROR_SUCCESS);

    auto kept_length = std::min<size_t>(value_size, length);
    std::string changed_value(value_data, kept_length);
    changed_value.resize(length, '\xAB');

    HandleGuard<BufferHandle, Buffer_Release> changed_buffer;
    HandleGuard<HexadecimalStringObjectHandle, HexadecimalStringObject_Release> changed_hexadecimal;
    HandleGuard<StringObjectHandle, StringObject_Release> changed_string;
    HandleGuard<ObjectHandle, Object_Release> changed_object;

    auto changed_size = static_cast<size_type>(changed_value.size());
    ASSERT_EQ(Buffer_CreateFromData(changed_value.data(), changed_size, changed_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HexadecimalStringObject_CreateFromDecodedBuffer(changed_buffer, changed_hexadecimal.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(HexadecimalStringObject_ToStringObject(changed_hexadecimal, changed_string.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_ToObject(changed_string, changed_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(encryption_dictionary, key_name, changed_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

// The string entries of the standard security handler have fixed lengths (ISO 32000-2, Table 21).
// Up to revision 4, a short /O or /U is padded with zeros and a long one is cut to 32 bytes.
// For revision 6, a long value is cut and a short one is rejected with a parse error.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/739
struct EncryptionEntryLengthParam {
    EncryptionEntryLengthParam(
        std::string name,
        EncryptionAlgorithmType encryption_algorithm,
        integer_type encryption_key_length,
        std::string key,
        size_t length,
        std::string password,
        error_type expected_result)
        : name(name),
        encryption_algorithm(encryption_algorithm),
        encryption_key_length(encryption_key_length),
        key(key),
        length(length),
        password(password),
        expected_result(expected_result) {
    }

    std::string name;
    EncryptionAlgorithmType encryption_algorithm;
    integer_type encryption_key_length;
    std::string key;
    size_t length;
    std::string password;
    error_type expected_result;
};

class EncryptionEntryLength : public ::testing::TestWithParam<EncryptionEntryLengthParam> {
};

TEST_P(EncryptionEntryLength, SetEncryptionPassword) {
    const auto& param = GetParam();

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;

    ASSERT_NO_FATAL_FAILURE(SaveEncryptedDocument("owner", "user", param.encryption_algorithm, param.encryption_key_length, UserAccessPermissionFlag_None, io_stream));

    ASSERT_EQ(File_OpenStream(io_stream, "temp_destination", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_NO_FATAL_FAILURE(ChangeEncryptionEntryLength(file, param.key, param.length));

    EXPECT_EQ(File_SetEncryptionPassword(file, param.password.c_str()), param.expected_result);
}

INSTANTIATE_TEST_SUITE_P(
    Document,
    EncryptionEntryLength,
    ::testing::Values(
        // Revision 2 compares all 32 bytes of /U, so a short /U does not match after the padding
        EncryptionEntryLengthParam("rc4_40_u_2_bytes", EncryptionAlgorithmType_RC4, 40, "U", 2, "user", VANILLAPDF_ERROR_INVALID_PASSWORD),
        EncryptionEntryLengthParam("rc4_40_o_2_bytes", EncryptionAlgorithmType_RC4, 40, "O", 2, "owner", VANILLAPDF_ERROR_INVALID_PASSWORD),
        EncryptionEntryLengthParam("rc4_40_u_48_bytes", EncryptionAlgorithmType_RC4, 40, "U", 48, "user", VANILLAPDF_ERROR_SUCCESS),
        EncryptionEntryLengthParam("rc4_40_o_48_bytes", EncryptionAlgorithmType_RC4, 40, "O", 48, "owner", VANILLAPDF_ERROR_SUCCESS),

        // Revision 3 and 4 compare the first 16 bytes of /U, the rest is arbitrary padding
        EncryptionEntryLengthParam("rc4_128_u_16_bytes", EncryptionAlgorithmType_RC4, 128, "U", 16, "user", VANILLAPDF_ERROR_SUCCESS),
        EncryptionEntryLengthParam("rc4_128_u_2_bytes", EncryptionAlgorithmType_RC4, 128, "U", 2, "user", VANILLAPDF_ERROR_INVALID_PASSWORD),
        EncryptionEntryLengthParam("rc4_128_u_48_bytes", EncryptionAlgorithmType_RC4, 128, "U", 48, "user", VANILLAPDF_ERROR_SUCCESS),
        EncryptionEntryLengthParam("aes_128_u_16_bytes", EncryptionAlgorithmType_AES, 128, "U", 16, "user", VANILLAPDF_ERROR_SUCCESS),
        EncryptionEntryLengthParam("aes_128_u_2_bytes", EncryptionAlgorithmType_AES, 128, "U", 2, "user", VANILLAPDF_ERROR_INVALID_PASSWORD),
        EncryptionEntryLengthParam("aes_128_o_2_bytes", EncryptionAlgorithmType_AES, 128, "O", 2, "owner", VANILLAPDF_ERROR_INVALID_PASSWORD),
        EncryptionEntryLengthParam("aes_128_o_48_bytes", EncryptionAlgorithmType_AES, 128, "O", 48, "owner", VANILLAPDF_ERROR_SUCCESS),

        // Revision 6 reads the salts and the encrypted keys at fixed offsets
        EncryptionEntryLengthParam("aes_256_u_47_bytes", EncryptionAlgorithmType_AES, 256, "U", 47, "user", VANILLAPDF_ERROR_PARSE_EXCEPTION),
        EncryptionEntryLengthParam("aes_256_o_47_bytes", EncryptionAlgorithmType_AES, 256, "O", 47, "owner", VANILLAPDF_ERROR_PARSE_EXCEPTION),
        EncryptionEntryLengthParam("aes_256_ue_31_bytes", EncryptionAlgorithmType_AES, 256, "UE", 31, "user", VANILLAPDF_ERROR_PARSE_EXCEPTION),
        EncryptionEntryLengthParam("aes_256_oe_31_bytes", EncryptionAlgorithmType_AES, 256, "OE", 31, "owner", VANILLAPDF_ERROR_PARSE_EXCEPTION),
        EncryptionEntryLengthParam("aes_256_perms_15_bytes", EncryptionAlgorithmType_AES, 256, "Perms", 15, "user", VANILLAPDF_ERROR_PARSE_EXCEPTION),
        EncryptionEntryLengthParam("aes_256_u_64_bytes", EncryptionAlgorithmType_AES, 256, "U", 64, "user", VANILLAPDF_ERROR_SUCCESS),
        EncryptionEntryLengthParam("aes_256_o_64_bytes", EncryptionAlgorithmType_AES, 256, "O", 64, "owner", VANILLAPDF_ERROR_SUCCESS),
        EncryptionEntryLengthParam("aes_256_ue_40_bytes", EncryptionAlgorithmType_AES, 256, "UE", 40, "user", VANILLAPDF_ERROR_SUCCESS),
        EncryptionEntryLengthParam("aes_256_perms_20_bytes", EncryptionAlgorithmType_AES, 256, "Perms", 20, "user", VANILLAPDF_ERROR_SUCCESS)
    ),
    [](const ::testing::TestParamInfo<EncryptionEntryLengthParam>& info) {
        return info.param.name;
    }
);

// Sets /Length of the encryption dictionary in memory, or removes it when length is empty
void ChangeEncryptionKeyLength(FileHandle* file, const std::string& length) {
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> encryption_dictionary;
    HandleGuard<NameObjectHandle, NameObject_Release> length_key;

    ASSERT_NO_FATAL_FAILURE(FindEncryptionDictionary(file, encryption_dictionary));
    ASSERT_EQ(NameObject_CreateFromDecodedString("Length", length_key.out()), VANILLAPDF_ERROR_SUCCESS);

    if (length.empty()) {
        boolean_type removed = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(DictionaryObject_Remove(encryption_dictionary, length_key, &removed), VANILLAPDF_ERROR_SUCCESS);
        return;
    }

    HandleGuard<IntegerObjectHandle, IntegerObject_Release> length_integer;
    HandleGuard<ObjectHandle, Object_Release> length_object;

    auto length_value = std::stoll(length);
    ASSERT_EQ(IntegerObject_CreateFromIntegerValue(length_value, length_integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_ToObject(length_integer, length_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Insert(encryption_dictionary, length_key, length_object, VANILLAPDF_RV_TRUE), VANILLAPDF_ERROR_SUCCESS);
}

// Reads the producer, an encrypted string, and checks that it decrypts to the producer that the library wrote
void ExpectProducerDecrypts(FileHandle* file) {
    HandleGuard<DocumentHandle, Document_Release> document;
    HandleGuard<DocumentInfoHandle, DocumentInfo_Release> document_info;
    HandleGuard<StringObjectHandle, StringObject_Release> producer;
    HandleGuard<BufferHandle, Buffer_Release> producer_value;

    ASSERT_EQ(Document_OpenFile(file, document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetDocumentInfo(document, document_info.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentInfo_GetProducer(document_info, producer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(StringObject_GetValue(producer, producer_value.out()), VANILLAPDF_ERROR_SUCCESS);

    string_type producer_data = nullptr;
    size_type producer_size = 0;
    ASSERT_EQ(Buffer_GetData(producer_value, &producer_data, &producer_size), VANILLAPDF_ERROR_SUCCESS);

    std::string producer_text(producer_data, producer_size);
    EXPECT_EQ(producer_text.rfind("Vanilla.PDF", 0), 0u) << producer_text;
}

// Saves a document encrypted with "owner" and "user", changes /Length in memory,
// and checks the result of the user password. When the password is accepted,
// an encrypted string has to decrypt with the resulting key.
void ExpectUserPasswordResultForKeyLength(
    EncryptionAlgorithmType encryption_algorithm,
    integer_type encryption_key_length,
    const std::string& length,
    error_type expected_result) {

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> file;

    ASSERT_NO_FATAL_FAILURE(SaveEncryptedDocument("owner", "user", encryption_algorithm, encryption_key_length, UserAccessPermissionFlag_None, io_stream));
    ASSERT_EQ(File_OpenStream(io_stream, "temp_destination", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_NO_FATAL_FAILURE(ChangeEncryptionKeyLength(file, length));

    ASSERT_EQ(File_SetEncryptionPassword(file, "user"), expected_result);

    if (expected_result == VANILLAPDF_ERROR_SUCCESS) {
        ExpectProducerDecrypts(file);
    }
}

// Revision 2 always uses a 40-bit key, whatever /Length says
TEST(Document, EncryptionKeyLength_RC4_40_IgnoresLength) {
    ExpectUserPasswordResultForKeyLength(EncryptionAlgorithmType_RC4, 40, "128", VANILLAPDF_ERROR_SUCCESS);
}

// A /Length below 40 is the length in bytes: 16 bytes are 128 bits
TEST(Document, EncryptionKeyLength_RC4_128_LengthInBytes) {
    ExpectUserPasswordResultForKeyLength(EncryptionAlgorithmType_RC4, 128, "16", VANILLAPDF_ERROR_SUCCESS);
}

TEST(Document, EncryptionKeyLength_RC4_128_NotMultipleOf8) {
    ExpectUserPasswordResultForKeyLength(EncryptionAlgorithmType_RC4, 128, "129", VANILLAPDF_ERROR_PARSE_EXCEPTION);
}

TEST(Document, EncryptionKeyLength_RC4_128_AboveRange) {
    ExpectUserPasswordResultForKeyLength(EncryptionAlgorithmType_RC4, 128, "256", VANILLAPDF_ERROR_PARSE_EXCEPTION);
}

TEST(Document, EncryptionKeyLength_RC4_128_Zero) {
    ExpectUserPasswordResultForKeyLength(EncryptionAlgorithmType_RC4, 128, "0", VANILLAPDF_ERROR_PARSE_EXCEPTION);
}

TEST(Document, EncryptionKeyLength_RC4_128_Negative) {
    ExpectUserPasswordResultForKeyLength(EncryptionAlgorithmType_RC4, 128, "-128", VANILLAPDF_ERROR_PARSE_EXCEPTION);
}

// Without /Length, revision 4 uses 128 bits
TEST(Document, EncryptionKeyLength_AES_128_WithoutLength) {
    ExpectUserPasswordResultForKeyLength(EncryptionAlgorithmType_AES, 128, "", VANILLAPDF_ERROR_SUCCESS);
}

// Revision 6 does not use /Length
TEST(Document, EncryptionKeyLength_AES_256_IgnoresLength) {
    ExpectUserPasswordResultForKeyLength(EncryptionAlgorithmType_AES, 256, "7", VANILLAPDF_ERROR_SUCCESS);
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

// Encrypts a document with the given user access permissions, saves it and reads
// the /P entry of the encryption dictionary back from the saved file.
// ISO 32000 Table 22: a set bit in /P grants the action, bits 1-2 are 0, and
// the reserved bits 7-8 and 13-32 are 1.
struct PermissionValueParam {
    std::string name;
    EncryptionAlgorithmType algorithm;
    integer_type key_length;
    UserAccessPermissionFlags permissions;
    bigint_type expected_value;
};

class EncryptionPermissionValue : public ::testing::TestWithParam<PermissionValueParam> {
};

TEST_P(EncryptionPermissionValue, SavedPermissionEntry) {
    auto param = GetParam();

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> io_stream;
    HandleGuard<FileHandle, File_Release> memory_file;
    HandleGuard<DocumentHandle, Document_Release> memory_document;
    HandleGuard<DocumentEncryptionSettingsHandle, DocumentEncryptionSettings_Release> encryption_settings;
    HandleGuard<BufferHandle, Buffer_Release> owner_password_buffer;
    HandleGuard<BufferHandle, Buffer_Release> user_password_buffer;

    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> destination_io_stream;
    HandleGuard<FileHandle, File_Release> destination_save_file;
    HandleGuard<FileHandle, File_Release> destination_load_file;

    std::string owner_password = "owner";
    std::string user_password = "user";

    ASSERT_EQ(InputOutputStream_CreateFromMemory(io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(io_stream, "temp", memory_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(memory_file, memory_document.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(DocumentEncryptionSettings_Create(encryption_settings.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetAlgorithm(encryption_settings, param.algorithm), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetKeyLength(encryption_settings, param.key_length), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserAccessPermissions(encryption_settings, param.permissions), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Buffer_CreateFromData(owner_password.data(), owner_password.length(), owner_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_CreateFromData(user_password.data(), user_password.length(), user_password_buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetOwnerPassword(encryption_settings, owner_password_buffer), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DocumentEncryptionSettings_SetUserPassword(encryption_settings, user_password_buffer), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_AddEncryption(memory_document, encryption_settings), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InputOutputStream_CreateFromMemory(destination_io_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(destination_io_stream, "temp_destination", destination_save_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(memory_document, destination_save_file), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(File_OpenStream(destination_io_stream, "temp_destination", destination_load_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(destination_load_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_SetEncryptionPassword(destination_load_file, user_password.data()), VANILLAPDF_ERROR_SUCCESS);

    // Find the encryption dictionary through the /Encrypt entry of the trailer
    HandleGuard<XrefChainHandle, XrefChain_Release> xref_chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> xref_iterator;
    HandleGuard<XrefHandle, Xref_Release> xref;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> trailer;
    HandleGuard<NameObjectHandle, NameObject_Release> encrypt_name;
    HandleGuard<ObjectHandle, Object_Release> encrypt_object;
    HandleGuard<IndirectReferenceObjectHandle, IndirectReferenceObject_Release> encrypt_reference;
    HandleGuard<ObjectHandle, Object_Release> encryption_object;
    HandleGuard<DictionaryObjectHandle, DictionaryObject_Release> encryption_dictionary;

    ASSERT_EQ(File_XrefChain(destination_load_file, xref_chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(xref_chain, xref_iterator.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChainIterator_GetValue(xref_iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Xref_GetTrailerDictionary(xref, trailer.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(NameObject_CreateFromDecodedString("Encrypt", encrypt_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(trailer, encrypt_name, encrypt_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_FromObject(encrypt_object, encrypt_reference.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IndirectReferenceObject_GetReferencedObject(encrypt_reference, encryption_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_FromObject(encryption_object, encryption_dictionary.out()), VANILLAPDF_ERROR_SUCCESS);

    // Read the /P entry
    HandleGuard<NameObjectHandle, NameObject_Release> permission_name;
    HandleGuard<ObjectHandle, Object_Release> permission_object;
    HandleGuard<IntegerObjectHandle, IntegerObject_Release> permission_integer;
    bigint_type permission_value = 0;

    ASSERT_EQ(NameObject_CreateFromDecodedString("P", permission_name.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(DictionaryObject_Find(encryption_dictionary, permission_name, permission_object.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_FromObject(permission_object, permission_integer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(IntegerObject_GetIntegerValue(permission_integer, &permission_value), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(permission_value, param.expected_value);

    // File_GetUserAccessPermissions returns the same bit pattern as the /P entry
    integer_type file_permissions = 0;
    ASSERT_EQ(File_GetUserAccessPermissions(destination_load_file, &file_permissions), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(file_permissions, param.expected_value);

    // Document_GetUserAccessPermissions returns the flags that were passed to the encryption settings
    HandleGuard<DocumentHandle, Document_Release> destination_load_document;
    UserAccessPermissionFlags document_permissions = UserAccessPermissionFlag_None;

    ASSERT_EQ(Document_OpenFile(destination_load_file, destination_load_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetUserAccessPermissions(destination_load_document, &document_permissions), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(document_permissions, param.permissions);
}

// -3904 (0xFFFFF0C0) denies every action, -4 (0xFFFFFFFC) grants every action
INSTANTIATE_TEST_SUITE_P(
    UserAccessPermissions,
    EncryptionPermissionValue,
    ::testing::Values(
        PermissionValueParam{"rc4_40_none", EncryptionAlgorithmType_RC4, 40, UserAccessPermissionFlag_None, -3904},
        PermissionValueParam{"rc4_128_none", EncryptionAlgorithmType_RC4, 128, UserAccessPermissionFlag_None, -3904},
        PermissionValueParam{"rc4_128_print", EncryptionAlgorithmType_RC4, 128,
            static_cast<UserAccessPermissionFlags>(UserAccessPermissionFlag_PrintDegraded | UserAccessPermissionFlag_PrintFaithful), -1852},
        PermissionValueParam{"rc4_128_all", EncryptionAlgorithmType_RC4, 128,
            static_cast<UserAccessPermissionFlags>(
                UserAccessPermissionFlag_PrintDegraded | UserAccessPermissionFlag_ModifyContents |
                UserAccessPermissionFlag_CopyAndExtract | UserAccessPermissionFlag_AddAnnotations |
                UserAccessPermissionFlag_FillForms | UserAccessPermissionFlag_ExtractText |
                UserAccessPermissionFlag_AssembleDocument | UserAccessPermissionFlag_PrintFaithful), -4},
        PermissionValueParam{"aes_128_none", EncryptionAlgorithmType_AES, 128, UserAccessPermissionFlag_None, -3904},
        PermissionValueParam{"aes_256_none", EncryptionAlgorithmType_AES, 256, UserAccessPermissionFlag_None, -3904},
        PermissionValueParam{"aes_256_copy", EncryptionAlgorithmType_AES, 256, UserAccessPermissionFlag_CopyAndExtract, -3888}
    ),
    [](const ::testing::TestParamInfo<PermissionValueParam>& info) {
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

// Cross-reference section offsets

// Reads the number after the last startxref keyword of the saved bytes
static void ReadStartXref(InputOutputStreamHandle* io_stream, offset_type* result) {
    HandleGuard<InputStreamHandle, InputStream_Release> input_stream;
    HandleGuard<BufferHandle, Buffer_Release> buffer;
    string_type data = nullptr;
    size_type size = 0;

    ASSERT_EQ(InputOutputStream_ToInputStream(io_stream, input_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputStream_SetInputPosition(input_stream, 0), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(InputStream_ToBuffer(input_stream, buffer.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Buffer_GetData(buffer, &data, &size), VANILLAPDF_ERROR_SUCCESS);

    std::string content(data, size);
    auto keyword_position = content.rfind("startxref");
    ASSERT_NE(keyword_position, std::string::npos);

    auto number_position = content.find_first_of("0123456789", keyword_position);
    ASSERT_NE(number_position, std::string::npos);

    *result = std::stoll(content.substr(number_position));
}

// Collects the offsets of all sections, the newest first
static void ReadSectionOffsets(InputOutputStreamHandle* io_stream, std::vector<offset_type>& offsets) {
    HandleGuard<FileHandle, File_Release> file;
    HandleGuard<XrefChainHandle, XrefChain_Release> chain;
    HandleGuard<XrefChainIteratorHandle, XrefChainIterator_Release> iterator;

    ASSERT_EQ(File_OpenStream(io_stream, "xref_offsets", file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_XrefChain(file, chain.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(XrefChain_GetIterator(chain, iterator.out()), VANILLAPDF_ERROR_SUCCESS);

    for (;;) {
        boolean_type valid = VANILLAPDF_RV_FALSE;
        ASSERT_EQ(XrefChainIterator_IsValid(iterator, &valid), VANILLAPDF_ERROR_SUCCESS);
        if (valid != VANILLAPDF_RV_TRUE) {
            break;
        }

        HandleGuard<XrefHandle, Xref_Release> xref;
        ASSERT_EQ(XrefChainIterator_GetValue(iterator, xref.out()), VANILLAPDF_ERROR_SUCCESS);

        offset_type offset = -1;
        ASSERT_EQ(Xref_GetOffset(xref, &offset), VANILLAPDF_ERROR_SUCCESS);
        offsets.push_back(offset);

        ASSERT_EQ(XrefChainIterator_Next(iterator), VANILLAPDF_ERROR_SUCCESS);
    }
}

// A parsed section knows where it starts, while the startxref value is not
// recorded for it. The offset matches the startxref of the saved file.
TEST(Xref, OffsetOfParsedSectionMatchesStartXref) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> saved_stream;
    HandleGuard<FileHandle, File_Release> saved_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "xref_source", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InputOutputStream_CreateFromMemory(saved_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(saved_stream, "xref_saved", saved_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(source_document, saved_file), VANILLAPDF_ERROR_SUCCESS);

    offset_type start_xref = -1;
    ASSERT_NO_FATAL_FAILURE(ReadStartXref(saved_stream, &start_xref));

    std::vector<offset_type> offsets;
    ASSERT_NO_FATAL_FAILURE(ReadSectionOffsets(saved_stream, offsets));

    ASSERT_EQ(offsets.size(), 1u);
    EXPECT_GT(start_xref, 0);
    EXPECT_EQ(offsets[0], start_xref);
}

// Each section of an incrementally updated file has its own offset: the newest
// one matches the last startxref, the older one the startxref of the original file
TEST(Xref, EachSectionOfIncrementalUpdateHasItsOwnOffset) {
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> source_stream;
    HandleGuard<FileHandle, File_Release> source_file;
    HandleGuard<DocumentHandle, Document_Release> source_document;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> original_stream;
    HandleGuard<FileHandle, File_Release> original_save_file;

    ASSERT_EQ(InputOutputStream_CreateFromMemory(source_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(source_stream, "xref_source", source_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_CreateFile(source_file, source_document.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InputOutputStream_CreateFromMemory(original_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(original_stream, "xref_original", original_save_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveFile(source_document, original_save_file), VANILLAPDF_ERROR_SUCCESS);

    offset_type original_start_xref = -1;
    ASSERT_NO_FATAL_FAILURE(ReadStartXref(original_stream, &original_start_xref));

    // Open the original, add a page and append the change as a new section
    HandleGuard<FileHandle, File_Release> original_file;
    HandleGuard<DocumentHandle, Document_Release> original_document;
    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    HandleGuard<PageTreeHandle, PageTree_Release> pages;
    HandleGuard<PageObjectHandle, PageObject_Release> page;
    HandleGuard<InputOutputStreamHandle, InputOutputStream_Release> updated_stream;
    HandleGuard<FileHandle, File_Release> updated_save_file;

    ASSERT_EQ(File_OpenStream(original_stream, "xref_original", original_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_Initialize(original_file), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_OpenFile(original_file, original_document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_GetCatalog(original_document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Catalog_GetPages(catalog, pages.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageObject_CreateFromDocument(original_document, page.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(PageTree_AppendPage(pages, page), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(InputOutputStream_CreateFromMemory(updated_stream.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(File_CreateStream(updated_stream, "xref_updated", updated_save_file.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_SaveIncrementalFile(original_document, updated_save_file), VANILLAPDF_ERROR_SUCCESS);

    offset_type updated_start_xref = -1;
    ASSERT_NO_FATAL_FAILURE(ReadStartXref(updated_stream, &updated_start_xref));

    std::vector<offset_type> offsets;
    ASSERT_NO_FATAL_FAILURE(ReadSectionOffsets(updated_stream, offsets));

    ASSERT_EQ(offsets.size(), 2u);
    EXPECT_EQ(offsets[0], updated_start_xref);
    EXPECT_EQ(offsets[1], original_start_xref);
    EXPECT_LT(offsets[1], offsets[0]);
}

TEST(Xref, GetOffsetNullChecks) {
    offset_type offset = 0;
    EXPECT_EQ(Xref_GetOffset(nullptr, &offset), VANILLAPDF_ERROR_PARAMETER_VALUE);

    HandleGuard<XrefHandle, Xref_Release> xref;
    ASSERT_EQ(Xref_Create(xref.out()), VANILLAPDF_ERROR_SUCCESS);
    EXPECT_EQ(Xref_GetOffset(xref, nullptr), VANILLAPDF_ERROR_PARAMETER_VALUE);
}

} /* documents */
