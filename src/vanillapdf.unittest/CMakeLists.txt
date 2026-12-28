project(vanillapdf.unittest LANGUAGES CXX)

# Solution root folder
include("${VANILLAPDF_SOLUTION_SOURCE_DIR}/include/files.cmake")

# Additional directories in the root project
include_directories("${VANILLAPDF_SOLUTION_SOURCE_DIR}/include")

# Include local files in the directory
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")

# Generate test certificates header from PFX files
include("${VANILLAPDF_SOLUTION_SOURCE_DIR}/cmake/generate_test_certificates.cmake")
set(GENERATED_CERTIFICATES_HEADER "${CMAKE_CURRENT_BINARY_DIR}/test_certificates.h")
generate_test_certificates_header(
    OUTPUT_FILE ${GENERATED_CERTIFICATES_HEADER}
    CERTIFICATES_DIR "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/certificates"
)

# Generate test fixtures header from the files the writer cannot produce
generate_test_fixtures_header(
    OUTPUT_FILE "${CMAKE_CURRENT_BINARY_DIR}/test_fixtures.h"
    FIXTURES
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/indirect-stream-length.pdf"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/indirect-stream-filter.pdf"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/indirect-stream-filter-array.pdf"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/xref-stream-objstm.pdf"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/hybrid-xref.pdf"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/certified-no-changes.pdf"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/certified-form-filling.pdf"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/signatures/signed-data-without-certificates.der"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/signatures/signed-data-without-signers.der"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/signatures/data-content-info.der"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/signatures/signed-data-md4.der"
        "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/signatures/signed-data-encapsulated.der"
)

# Include directory for generated header
include_directories("${CMAKE_CURRENT_BINARY_DIR}")

set(VANILLAPDF_UNITTEST_SOURCES
    main.cpp
    actions_test.cpp
    annotations_creation_test.cpp
    byte_range_test.cpp
    catalog_test.cpp
    character_map_test.cpp
    color_test.cpp
    date_test.cpp
    document_test.cpp
    document_info_test.cpp
    incremental_save_test.cpp
    incremental_signing_test.cpp
    destinations_test.cpp
    fields_test.cpp
    interactive_forms_test.cpp
    field_tree_test.cpp
    filter_test.cpp
    text_string_encoding_test.cpp
    file_structure_validator_test.cpp
    file_writer_test.cpp
    test_environment.cpp
    attributes_test.cpp
    objects_test.cpp
    page_object_test.cpp
    page_tree_test.cpp
    utils_test.cpp
    digital_signature_test.cpp
    sign_field_test.cpp
    signature_field_test.cpp
    signature_verifier_test.cpp
    thread_safety_test.cpp
    name_dictionary_test.cpp
    outline_test.cpp
    io_strategy_test.cpp
    long_path_test.cpp
    license_info_test.cpp
    library_info_test.cpp
    content_stream_test.cpp
    xobject_test.cpp
)

# Tests are gradually being moved out of the flat list above
# into folders mirroring the library layers - syntax, semantics, contents and utils
set(VANILLAPDF_UNITTEST_SYNTAX_SOURCES
    syntax/indirect_reference_test.cpp
    syntax/object_number_test.cpp
    syntax/stream_body_test.cpp
    syntax/xref_test.cpp
)

set(VANILLAPDF_UNITTEST_UTILS_SOURCES
    utils/last_error_test.cpp
    utils/md5_digest_test.cpp
    utils/openssl_legacy_test.cpp
    utils/rc4_cipher_test.cpp
)

set(VANILLAPDF_UNITTEST_HEADERS
    unittest.h
    test_data.h
    handle_guard.h
    temp_file.h
    test_document.h
)

# Resource files
source_group("Resource Files" FILES
    ${VANILLAPDF_UNITTEST_RESOURCE_FILES}
)

source_group("Header Files" FILES
    ${VANILLAPDF_UNITTEST_HEADERS}
)

source_group("Source Files" FILES
    ${VANILLAPDF_UNITTEST_SOURCES}
)

source_group("Source Files\\syntax" FILES
    ${VANILLAPDF_UNITTEST_SYNTAX_SOURCES}
)

source_group("Source Files\\utils" FILES
    ${VANILLAPDF_UNITTEST_UTILS_SOURCES}
)

add_executable(vanillapdf.unittest
    ${VANILLAPDF_UNITTEST_HEADERS}
    ${VANILLAPDF_UNITTEST_SOURCES}
    ${VANILLAPDF_UNITTEST_SYNTAX_SOURCES}
    ${VANILLAPDF_UNITTEST_UTILS_SOURCES}
    ${VANILLAPDF_UNITTEST_RESOURCE_FILES}
)

# Configure default compilation parameters, strict warnings, config based definition for DEBUG/RELEASE, etc.
vanillapdf_target_compile_defaults(vanillapdf.unittest)

# Configure MSVC runtime library for unittest target
# Skip if already set externally (e.g. vcpkg toolchain, user, parent project)
if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    vanillapdf_configure_msvc_runtime(vanillapdf.unittest)
endif()

# Optional sanitizers
enable_asan_for_target(vanillapdf.unittest)
enable_ubsan_for_target(vanillapdf.unittest)
enable_tsan_for_target(vanillapdf.unittest)

if(WIN32)
    # Copy DLL dependencies on windows to our build directory
    add_custom_command(
        TARGET vanillapdf.unittest POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "$<TARGET_FILE_DIR:vanillapdf>"
        "$<TARGET_FILE_DIR:vanillapdf.unittest>"
    )
endif(WIN32)

if (VANILLAPDF_EXTERNAL_GTEST)
    find_package(GTest MODULE REQUIRED)
else()
    find_package(GTest CONFIG REQUIRED)
endif()

set(VANILLAPDF_UNITTEST_LIBS
    vanillapdf
    GTest::gtest
)

# GCC < 9 requires explicit -lstdc++fs for std::filesystem (e.g. Rocky 8)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    list(APPEND VANILLAPDF_UNITTEST_LIBS stdc++fs)
endif()

target_link_libraries(vanillapdf.unittest PRIVATE ${VANILLAPDF_UNITTEST_LIBS})

# Tests of algorithms served only by the OpenSSL legacy provider expect them
# to work when the library loads it, and to be reported unavailable otherwise
if(VANILLAPDF_ENABLE_OPENSSL_LEGACY_PROVIDER)
    target_compile_definitions(vanillapdf.unittest PRIVATE VANILLAPDF_TEST_OPENSSL_LEGACY_PROVIDER)
endif()

# The field tree tests build hierarchies at and beyond the nesting limit of the
# library, which the build can change
target_compile_definitions(vanillapdf.unittest PRIVATE -DVANILLAPDF_UNITTEST_MAX_NESTING_DEPTH=${VANILLAPDF_MAX_NESTING_DEPTH})

# Pass licensing flag to test code so it can skip license loading when disabled
if(VANILLAPDF_ENABLE_LICENSING)
    target_compile_definitions(vanillapdf.unittest PRIVATE VANILLAPDF_ENABLE_LICENSING)
endif()

# The available features come from the generated c_vanillapdf_config.h. The tests
# also read OPENSSL_VERSION_NUMBER, so they need the OpenSSL headers.
if(VANILLAPDF_ENABLE_ENCRYPTION)
    target_include_directories(vanillapdf.unittest PRIVATE ${OPENSSL_INCLUDE_DIR})
endif()

# We do not need unit test project to be shipped
#install(TARGETS vanillapdf.unittest
#	RUNTIME DESTINATION bin
#)

# Specify version identificators
target_compile_definitions(vanillapdf.unittest PRIVATE -DVANILLAPDF_UNITTEST_VERSION_MAJOR=${VANILLAPDF_VERSION_MAJOR})
target_compile_definitions(vanillapdf.unittest PRIVATE -DVANILLAPDF_UNITTEST_VERSION_MINOR=${VANILLAPDF_VERSION_MINOR})
target_compile_definitions(vanillapdf.unittest PRIVATE -DVANILLAPDF_UNITTEST_VERSION_PATCH=${VANILLAPDF_VERSION_PATCH})
target_compile_definitions(vanillapdf.unittest PRIVATE -DVANILLAPDF_UNITTEST_VERSION_BUILD=${VANILLAPDF_VERSION_BUILD})

target_compile_definitions(vanillapdf.unittest PRIVATE -DVANILLAPDF_UNITTEST_ICON="${VANILLAPDF_SOLUTION_SOURCE_DIR}/cmake/vanilla_logo.ico")

# Use GoogleTest for unit test execution
include(GoogleTest)

# Update 01.05.2025
# On GitHub windows runners they are failing with discovering the cases
# CMake Error at C:/Program Files/CMake/share/cmake-3.31/Modules/GoogleTestAddTests.cmake:132 (message): Error running test executable.
# DISCOVERY_MODE PRE_TEST delays test discovery until just prior to test execution.
# This way test discovery occurs in the target environment where the test has a better chance at finding appropriate runtime dependencies.
#
# Update 22.11.2025
# NO_PRETTY_VALUES prevents appending "# GetParam() = <raw bytes>" to test names for parameterized tests.
# Without this flag, test names include raw memory addresses making output unreadable:
#   Before: CertificateTypes/.../40-byte object <B0-4E 79-8B F7-7F 00-00...>
#   After:  CertificateTypes/.../2kDSA_SHA256
#
# The tests of the legacy algorithms need the environment, see cmake/test_environment.cmake
gtest_discover_tests(vanillapdf.unittest DISCOVERY_MODE PRE_TEST NO_PRETTY_VALUES
    PROPERTIES ENVIRONMENT_MODIFICATION "${VANILLAPDF_TEST_ENVIRONMENT}"
)
