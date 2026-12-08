#include "unittest.h"

namespace library_info {

TEST(LibraryInfo, CompileTimeVersionMatchesRuntime) {
    integer_type major = -1;
    integer_type minor = -1;
    integer_type patch = -1;

    ASSERT_EQ(LibraryInfo_GetVersionMajor(&major), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LibraryInfo_GetVersionMinor(&minor), VANILLAPDF_ERROR_SUCCESS);
    ASSERT_EQ(LibraryInfo_GetVersionPatch(&patch), VANILLAPDF_ERROR_SUCCESS);

    EXPECT_EQ(major, VANILLAPDF_VERSION_MAJOR);
    EXPECT_EQ(minor, VANILLAPDF_VERSION_MINOR);
    EXPECT_EQ(patch, VANILLAPDF_VERSION_PATCH);
}

TEST(LibraryInfo, VersionEncode) {
    EXPECT_EQ(VANILLAPDF_VERSION_ENCODE(2, 4, 0), 2004000);
    EXPECT_EQ(VANILLAPDF_VERSION_ENCODE(10, 20, 30), 10020030);

    // The nightly builds use patch 999, which must stay below the next minor version
    EXPECT_EQ(VANILLAPDF_VERSION_ENCODE(2, 4, 999), 2004999);
    EXPECT_LT(VANILLAPDF_VERSION_ENCODE(2, 4, 999), VANILLAPDF_VERSION_ENCODE(2, 5, 0));
}

TEST(LibraryInfo, VersionNumber) {
    integer_type expected = VANILLAPDF_VERSION_ENCODE(VANILLAPDF_VERSION_MAJOR, VANILLAPDF_VERSION_MINOR, VANILLAPDF_VERSION_PATCH);
    EXPECT_EQ(VANILLAPDF_VERSION_NUMBER, expected);

    // Usable in the preprocessor, which is the reason it exists
#if VANILLAPDF_VERSION_NUMBER < VANILLAPDF_VERSION_ENCODE(2, 0, 0)
    FAIL() << "VANILLAPDF_VERSION_NUMBER is not usable in #if";
#endif
}

} /* library_info */
