#include "unittest.h"
#include "handle_guard.h"
#include "test_data.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

#if _WIN32

namespace long_path {

// A folder tree in the temporary directory, with a full path longer than
// MAX_PATH (260 characters). The library must open and save files in it
// without the longPathAware manifest, which this test program does not have.
//
// See also: https://github.com/vanillapdf/vanillapdf/issues/798
class LongPathTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto temp_directory = std::filesystem::temp_directory_path();
        auto test_info = ::testing::UnitTest::GetInstance()->current_test_info();
        auto root_name = std::string("vanillapdf_long_path_") + test_info->name();

        m_root = temp_directory / root_name;
        m_directory = m_root;

        auto extended_root = GetExtendedPath(m_root);

        std::error_code error;
        std::filesystem::remove_all(extended_root, error);

        // The test itself creates the folders with the prefix,
        // because std::filesystem does not add it
        std::filesystem::create_directory(extended_root);
        while (m_directory.native().size() < 300) {
            m_directory /= std::string(40, 'a');

            auto extended_directory = GetExtendedPath(m_directory);
            std::filesystem::create_directory(extended_directory);
        }
    }

    void TearDown() override {
        auto extended_root = GetExtendedPath(m_root);

        std::error_code error;
        std::filesystem::remove_all(extended_root, error);
    }

    static std::filesystem::path GetExtendedPath(const std::filesystem::path& path) {
        auto extended_path = L"\\\\?\\" + path.native();
        return std::filesystem::path(extended_path);
    }

    std::string GetFilePath(const std::string& file_name) const {
        auto file_path = m_directory / file_name;
        return file_path.u8string();
    }

    bool FileExists(const std::string& file_name) const {
        auto file_path = m_directory / file_name;
        auto extended_path = GetExtendedPath(file_path);
        return std::filesystem::exists(extended_path);
    }

    std::filesystem::path m_root;
    std::filesystem::path m_directory;
};

static void CreateSaveOpenAndSaveIncremental(const std::string& created_path, const std::string& saved_path, const std::string& incremental_path, IOStrategyType strategy) {
    {
        HandleGuard<DocumentHandle, Document_Release> document;
        ASSERT_EQ(Document_CreateWithStrategy(created_path.c_str(), strategy, document.out()), VANILLAPDF_ERROR_SUCCESS);
        ASSERT_EQ(Document_Save(document, saved_path.c_str()), VANILLAPDF_ERROR_SUCCESS);
    }

    HandleGuard<DocumentHandle, Document_Release> document;
    ASSERT_EQ(Document_OpenWithStrategy(saved_path.c_str(), strategy, document.out()), VANILLAPDF_ERROR_SUCCESS);

    HandleGuard<CatalogHandle, Catalog_Release> catalog;
    ASSERT_EQ(Document_GetCatalog(document, catalog.out()), VANILLAPDF_ERROR_SUCCESS);

    ASSERT_EQ(Document_SaveIncremental(document, incremental_path.c_str()), VANILLAPDF_ERROR_SUCCESS);
}

TEST_F(LongPathTest, SaveOpenAndSaveIncrementalWithFileStream) {
    auto created_path = GetFilePath("created.pdf");
    auto saved_path = GetFilePath("saved.pdf");
    auto incremental_path = GetFilePath("incremental.pdf");
    ASSERT_LT(260u, saved_path.size());

    CreateSaveOpenAndSaveIncremental(created_path, saved_path, incremental_path, IOStrategy_FileStream);

    EXPECT_TRUE(FileExists("saved.pdf"));
    EXPECT_TRUE(FileExists("incremental.pdf"));
}

TEST_F(LongPathTest, SaveOpenAndSaveIncrementalWithMemory) {
    auto created_path = GetFilePath("created.pdf");
    auto saved_path = GetFilePath("saved.pdf");
    auto incremental_path = GetFilePath("incremental.pdf");
    ASSERT_LT(260u, saved_path.size());

    CreateSaveOpenAndSaveIncremental(created_path, saved_path, incremental_path, IOStrategy_Memory);

    EXPECT_TRUE(FileExists("saved.pdf"));
    EXPECT_TRUE(FileExists("incremental.pdf"));
}

// The system does not normalize a path with the prefix,
// so the library must resolve .. and forward slashes before it adds the prefix
TEST_F(LongPathTest, ResolvesParentFolderAndForwardSlashes) {
    auto file_path = GetFilePath("sub\\..\\document.pdf");
    std::replace(file_path.begin(), file_path.end(), '\\', '/');

    HandleGuard<DocumentHandle, Document_Release> document;
    ASSERT_EQ(Document_Create(file_path.c_str(), document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Save(document, file_path.c_str()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_TRUE(FileExists("document.pdf"));
}

// A path that already has the prefix is passed to the system unchanged
TEST_F(LongPathTest, AcceptsExtendedLengthPrefix) {
    auto file_path = "\\\\?\\" + GetFilePath("document.pdf");

    HandleGuard<DocumentHandle, Document_Release> document;
    ASSERT_EQ(Document_Create(file_path.c_str(), document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Save(document, file_path.c_str()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_TRUE(FileExists("document.pdf"));
}

// A prefix written with forward slashes becomes a prefix after the resolution:
//   //?/C:/.../sub/../document.pdf -> \\?\C:\...\document.pdf
// It must not be taken for a network path and get \\?\UNC\ in front of it.
TEST_F(LongPathTest, AcceptsExtendedLengthPrefixWithForwardSlashes) {
    auto file_path = "\\\\?\\" + GetFilePath("sub\\..\\document.pdf");
    std::replace(file_path.begin(), file_path.end(), '\\', '/');

    HandleGuard<DocumentHandle, Document_Release> document;
    ASSERT_EQ(Document_Create(file_path.c_str(), document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Save(document, file_path.c_str()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_TRUE(FileExists("document.pdf"));
}

// A device path keeps the length limit of the system, so a long one gets the
// verbatim prefix after the resolution, with backslashes or forward slashes:
//   \\.\C:\...\document.pdf -> \\?\C:\...\document.pdf
//   //./C:/.../document.pdf -> \\?\C:\...\document.pdf
TEST_F(LongPathTest, AcceptsDevicePrefix) {
    auto file_path = "\\\\.\\" + GetFilePath("document.pdf");

    HandleGuard<DocumentHandle, Document_Release> document;
    ASSERT_EQ(Document_Create(file_path.c_str(), document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Save(document, file_path.c_str()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_TRUE(FileExists("document.pdf"));
}

TEST_F(LongPathTest, AcceptsDevicePrefixWithForwardSlashes) {
    auto file_path = "\\\\.\\" + GetFilePath("document.pdf");
    std::replace(file_path.begin(), file_path.end(), '\\', '/');

    HandleGuard<DocumentHandle, Document_Release> document;
    ASSERT_EQ(Document_Create(file_path.c_str(), document.out()), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(Document_Save(document, file_path.c_str()), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_TRUE(FileExists("document.pdf"));
}

TEST_F(LongPathTest, MissingFileReportsError) {
    auto file_path = GetFilePath("missing.pdf");

    HandleGuard<DocumentHandle, Document_Release> document;
    EXPECT_NE(Document_Open(file_path.c_str(), document.out()), VANILLAPDF_ERROR_SUCCESS);
}

#if VANILLAPDF_FEATURE_ENCRYPTION

TEST_F(LongPathTest, LoadsSigningKey) {
    auto key_path = GetFilePath("signing-key.p12");

    {
        auto file_path = m_directory / "signing-key.p12";
        auto extended_path = GetExtendedPath(file_path);
        std::ofstream key_file(extended_path, std::ios::out | std::ios::binary);
        key_file.write(reinterpret_cast<const char*>(SIGNING_CERTIFICATE), static_cast<std::streamsize>(SIGNING_CERTIFICATE_SIZE));
        ASSERT_TRUE(key_file.good());
    }

    HandleGuard<PKCS12KeyHandle, PKCS12Key_Release> key;
    ASSERT_EQ(PKCS12Key_CreateFromFile(key_path.c_str(), nullptr, key.out()), VANILLAPDF_ERROR_SUCCESS);
}

#endif /* VANILLAPDF_FEATURE_ENCRYPTION */

} // long_path

#endif /* _WIN32 */
