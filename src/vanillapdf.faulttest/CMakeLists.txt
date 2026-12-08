project(vanillapdf.faulttest LANGUAGES CXX)

# TESTING ONLY. Added only with VANILLAPDF_ENABLE_FAULT_INJECTION and
# VANILLAPDF_ENABLE_TESTS. The tests make allocations and stream operations of
# the library fail, through the C interface in src/vanillapdf/testing/include,
# which exists only in builds with the option. That folder holds the C interface
# only, so the tests cannot reach any other header of the library

set(VANILLAPDF_FAULTTEST_SOURCES
    main.cpp
    sweep.cpp
    fault_injection_test.cpp
    corpus_sweep.cpp
)

set(VANILLAPDF_FAULTTEST_HEADERS
    faulttest.h
    handle_guard.h
    sweep.h
    corpus_sweep.h
)

source_group("Header Files" FILES
    ${VANILLAPDF_FAULTTEST_HEADERS}
)

source_group("Source Files" FILES
    ${VANILLAPDF_FAULTTEST_SOURCES}
)

add_executable(vanillapdf.faulttest
    ${VANILLAPDF_FAULTTEST_HEADERS}
    ${VANILLAPDF_FAULTTEST_SOURCES}
)

target_include_directories(vanillapdf.faulttest PRIVATE
    "${VANILLAPDF_SOLUTION_SOURCE_DIR}/include"
    "${VANILLAPDF_SOLUTION_SOURCE_DIR}/src/vanillapdf/testing/include"
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_definitions(vanillapdf.faulttest PRIVATE VANILLAPDF_HAVE_FAULT_INJECTION)

# Configure default compilation parameters, strict warnings, config based definition for DEBUG/RELEASE, etc.
vanillapdf_target_compile_defaults(vanillapdf.faulttest)

# Skip if already set externally (e.g. vcpkg toolchain, user, parent project)
if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    vanillapdf_configure_msvc_runtime(vanillapdf.faulttest)
endif()

# Optional sanitizers
enable_asan_for_target(vanillapdf.faulttest)
enable_ubsan_for_target(vanillapdf.faulttest)
enable_tsan_for_target(vanillapdf.faulttest)

if(WIN32)
    # Copy DLL dependencies on windows to our build directory
    add_custom_command(
        TARGET vanillapdf.faulttest POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "$<TARGET_FILE_DIR:vanillapdf>"
        "$<TARGET_FILE_DIR:vanillapdf.faulttest>"
    )
endif(WIN32)

if (VANILLAPDF_EXTERNAL_GTEST)
    find_package(GTest MODULE REQUIRED)
else()
    find_package(GTest CONFIG REQUIRED)
endif()

# CLI11 parses the options of the program, like in vanillapdf.tools. The
# "tools" vcpkg feature provides it, see cmake/vcpkg_init.cmake
find_package(CLI11 CONFIG REQUIRED)

target_link_libraries(vanillapdf.faulttest PRIVATE vanillapdf GTest::gtest CLI11::CLI11)

# Incremental save and encryption need a license, the tests use the one of the integration tests
if(VANILLAPDF_ENABLE_LICENSING)
    target_compile_definitions(vanillapdf.faulttest PRIVATE
        VANILLAPDF_ENABLE_LICENSING
        VANILLAPDF_FAULTTEST_LICENSE_FILE="${VANILLAPDF_SOLUTION_SOURCE_DIR}/scripts/VanillaPDF.lic"
    )
endif()

# Use GoogleTest for unit test execution
include(GoogleTest)

# DISCOVERY_MODE PRE_TEST and NO_PRETTY_VALUES for the same reasons as in
# src/vanillapdf.unittest/CMakeLists.txt. The label selects these tests in the
# fault injection workflow: ctest -L fault_injection
gtest_discover_tests(vanillapdf.faulttest DISCOVERY_MODE PRE_TEST NO_PRETTY_VALUES
    PROPERTIES
        LABELS fault_injection
        ENVIRONMENT_MODIFICATION "${VANILLAPDF_TEST_ENVIRONMENT}"
)

# One ctest per corpus document, with the options from the manifest.
# Small documents, chosen by the feature they cover
set(VANILLAPDF_FAULTTEST_CORPUS_DOCUMENTS
    corpus/pdftest2.pdf                                 # xref stream, object streams
    corpus/custom/xref_recovery_reentry.pdf             # xref rebuild
    corpus/pdfjs/devicen.pdf                            # incremental updates, form
    corpus/pdfjs/annotation-tx.pdf                      # form fields
    corpus/pdfjs/alphatrans.pdf                         # DCTDecode
    corpus/pdfjs/issue5475.pdf                          # JPXDecode
    corpus/pdf-test.pdf                                 # RC4, empty user password
    corpus/custom/sample-encrypted-aes-256-rev6.pdf     # AES-256, user password
    corpus/certificate_encrypted_s5.pdf                 # certificate encryption
)

file(READ "${VANILLAPDF_MANIFEST_FILE}" VANILLAPDF_FAULTTEST_MANIFEST)
string(JSON VANILLAPDF_FAULTTEST_MANIFEST_FILES GET "${VANILLAPDF_FAULTTEST_MANIFEST}" files)

foreach(CORPUS_KEY IN LISTS VANILLAPDF_FAULTTEST_CORPUS_DOCUMENTS)
    set(CORPUS_ARGUMENTS "--document=${VANILLAPDF_TESTDATA_ROOT}/${CORPUS_KEY}")

    # Fails the configuration when the document is not in the manifest
    string(JSON CORPUS_ENTRY GET "${VANILLAPDF_FAULTTEST_MANIFEST_FILES}" "${CORPUS_KEY}")

    string(JSON CORPUS_PASSWORD ERROR_VARIABLE CORPUS_ERROR GET "${CORPUS_ENTRY}" user_password)
    if(NOT CORPUS_ERROR)
        list(APPEND CORPUS_ARGUMENTS "--password=${CORPUS_PASSWORD}")
    endif()

    string(JSON CORPUS_CERTIFICATE ERROR_VARIABLE CORPUS_ERROR GET "${CORPUS_ENTRY}" certificate)
    if(NOT CORPUS_ERROR)
        list(APPEND CORPUS_ARGUMENTS "--certificate=${VANILLAPDF_TESTDATA_ROOT}/${CORPUS_CERTIFICATE}")
    endif()

    string(JSON CORPUS_SKIP_COUNT ERROR_VARIABLE CORPUS_ERROR LENGTH "${CORPUS_ENTRY}" skip)
    if(NOT CORPUS_ERROR AND 0 LESS CORPUS_SKIP_COUNT)
        math(EXPR CORPUS_SKIP_LAST "${CORPUS_SKIP_COUNT} - 1")
        foreach(CORPUS_SKIP_INDEX RANGE ${CORPUS_SKIP_LAST})
            string(JSON CORPUS_SKIP GET "${CORPUS_ENTRY}" skip ${CORPUS_SKIP_INDEX})

            # The other steps of the integration tests (edit) are not part of the sweep
            if(CORPUS_SKIP STREQUAL "process")
                list(APPEND CORPUS_ARGUMENTS "--skip-process")
            elseif(CORPUS_SKIP STREQUAL "save")
                list(APPEND CORPUS_ARGUMENTS "--skip-save")
            elseif(CORPUS_SKIP STREQUAL "incremental_save")
                list(APPEND CORPUS_ARGUMENTS "--skip-incremental-save")
            endif()
        endforeach()
    endif()

    # The incremental save is not finished yet, so the sweep skips it for every document
    list(APPEND CORPUS_ARGUMENTS "--skip-incremental-save")
    list(REMOVE_DUPLICATES CORPUS_ARGUMENTS)

    get_filename_component(CORPUS_NAME "${CORPUS_KEY}" NAME)
    set(CORPUS_TEST_NAME "FaultInjection.Corpus.${CORPUS_NAME}")

    add_test(
        NAME ${CORPUS_TEST_NAME}
        COMMAND vanillapdf.faulttest "--gtest_filter=CorpusSweep.*" ${CORPUS_ARGUMENTS}
    )

    set_tests_properties(${CORPUS_TEST_NAME} PROPERTIES
        LABELS "fault_injection;fault_injection_corpus"
        TIMEOUT 3600
        ENVIRONMENT_MODIFICATION "${VANILLAPDF_TEST_ENVIRONMENT}"
    )
endforeach()
