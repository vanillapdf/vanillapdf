project(vanillapdf.tools LANGUAGES CXX)

# Solution root folder
include("${VANILLAPDF_SOLUTION_SOURCE_DIR}/include/files.cmake")

# Additional directories in the root project
include_directories("${VANILLAPDF_SOLUTION_SOURCE_DIR}/include")

# Include local files in the directory
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")

set(VANILLAPDF_TOOLS_SOURCES
    main.cpp
    extract.cpp
    extract_object.cpp
    print_object.cpp
    filter.cpp
    merge.cpp
    read.cpp
    resave.cpp
    incremental.cpp
    remove_page.cpp
    sign.cpp
    sign_custom.cpp
    sign_observer.cpp
    verify.cpp
    validate.cpp
    encrypt.cpp
    decrypt.cpp
    write_custom.cpp
    generate.cpp
    stress_load.cpp
    tools_utils.cpp
    object_utils.cpp
    array_object_utils.cpp
    dictionary_object_utils.cpp
    file_utils.cpp
    signing_operation.cpp
)

set(VANILLAPDF_TOOLS_HEADERS
    tools.h
    tools_utils.h
    object_utils.h
    array_object_utils.h
    dictionary_object_utils.h
    file_utils.h
    signing_operation.h
    handle_guard.h
    concurrency.h
)

set(VANILLAPDF_TOOLS_RESOURCE_FILES
    resources.rc
)

# Resource files
source_group("Resource Files" FILES
    ${VANILLAPDF_TOOLS_RESOURCE_FILES}
)

source_group("Header Files" FILES
    ${VANILLAPDF_TOOLS_HEADERS}
)

source_group("Source Files" FILES
    ${VANILLAPDF_TOOLS_SOURCES}
)

add_executable(vanillapdf.tools
    ${VANILLAPDF_TOOLS_HEADERS}
    ${VANILLAPDF_TOOLS_SOURCES}
    ${VANILLAPDF_TOOLS_RESOURCE_FILES}
)

# Configure default compilation parameters, strict warnings, config based definition for DEBUG/RELEASE, etc.
vanillapdf_target_compile_defaults(vanillapdf.tools)

# Embed a UTF-8 active-code-page manifest so the CLI receives UTF-8 argv and
# treats narrow file paths as UTF-8 on Windows (non-ASCII paths and passwords
# survive the argv boundary unchanged). Adding the .manifest as a target source
# lets CMake embed it through its own manifest-tool invocation, which works with
# both the Visual Studio and Ninja generators. Passing explicit
# "/MANIFEST:EMBED /MANIFESTINPUT" link options instead collides with CMake's
# default "/MANIFESTFILE" under Ninja (LNK4075 -> LNK1218 under the vcpkg port
# build's linker /WX). MSVC only (cl and clang-cl); MinGW would need a .rc manifest.
if(MSVC)
    target_sources(vanillapdf.tools PRIVATE vanillapdf.tools.manifest)
endif()

# Configure MSVC runtime library for tools target
# Skip if already set externally (e.g. vcpkg toolchain, user, parent project)
if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    vanillapdf_configure_msvc_runtime(vanillapdf.tools)
endif()

# Optional sanitizers
enable_asan_for_target(vanillapdf.tools)
enable_ubsan_for_target(vanillapdf.tools)
enable_tsan_for_target(vanillapdf.tools)

if(WIN32)

    # Copy DLL dependencies on windows to our build directory
    add_custom_command(
        TARGET vanillapdf.tools POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "$<TARGET_FILE_DIR:vanillapdf>"
        "$<TARGET_FILE_DIR:vanillapdf.tools>"
    )
endif(WIN32)

# CLI11 parses the command line. It comes from the "tools" vcpkg feature in
# the standalone build (see cmake/vcpkg_init.cmake); any other build that
# enables VANILLAPDF_ENABLE_TOOLS has to provide it through find_package.
find_package(CLI11 CONFIG REQUIRED)

# stress_load uses std::thread, which needs libpthread before glibc 2.34.
find_package(Threads REQUIRED)

set(VANILLAPDF_TOOLS_LIBS
    vanillapdf
    CLI11::CLI11
    Threads::Threads
)

target_link_libraries(vanillapdf.tools PRIVATE ${VANILLAPDF_TOOLS_LIBS})

# The installed tool has to find the shared library at runtime
if(VANILLAPDF_SHARED_LIBRARY)

    # CMake strips build-time RPATHs during install, so the installed binary
    # has no RPATH entries and cannot find libvanillapdf in ../lib.
    # Only set if CMAKE_INSTALL_RPATH was not provided externally (e.g. by a
    # package manager), so their value is respected when present.
    # The path has to follow CMAKE_INSTALL_LIBDIR, which is lib64 on 64-bit
    # RPM distributions and a multiarch triplet on Debian.
    if(NOT CMAKE_INSTALL_RPATH)
        if(UNIX AND NOT APPLE)
            set_target_properties(vanillapdf.tools PROPERTIES
                INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}"
            )
        elseif(APPLE)
            set_target_properties(vanillapdf.tools PROPERTIES
                INSTALL_RPATH "@loader_path/../${CMAKE_INSTALL_LIBDIR}"
            )
        endif()
    endif()
endif()

# Project install targets
# The CLI tool is an internal/testing utility (weakly documented) and is
# intentionally NOT shipped in the distributable packages. It is assigned to a
# dedicated "Tools" component that is excluded from CPACK_COMPONENTS_ALL, so it
# can still be installed on demand (cmake --install --component Tools) without
# leaking into the deb/rpm/etc. packages.
install(TARGETS vanillapdf.tools
    RUNTIME DESTINATION bin COMPONENT Tools
)

# Specify version identificators
target_compile_definitions(vanillapdf.tools PRIVATE -DVANILLAPDF_TOOLS_VERSION_MAJOR=${VANILLAPDF_VERSION_MAJOR})
target_compile_definitions(vanillapdf.tools PRIVATE -DVANILLAPDF_TOOLS_VERSION_MINOR=${VANILLAPDF_VERSION_MINOR})
target_compile_definitions(vanillapdf.tools PRIVATE -DVANILLAPDF_TOOLS_VERSION_PATCH=${VANILLAPDF_VERSION_PATCH})
target_compile_definitions(vanillapdf.tools PRIVATE -DVANILLAPDF_TOOLS_VERSION_BUILD=${VANILLAPDF_VERSION_BUILD})

target_compile_definitions(vanillapdf.tools PRIVATE -DVANILLAPDF_TOOLS_ICON="${VANILLAPDF_SOLUTION_SOURCE_DIR}/cmake/vanilla_logo.ico")

# Add tests for vanillapdf-tools CLI
if(VANILLAPDF_ENABLE_TESTS)
    # Tests reference the target by name (not $<TARGET_FILE:...>) so CMake
    # prepends CMAKE_CROSSCOMPILING_EMULATOR when cross-compiling — the adb
    # wrapper that runs the binary on an Android device (see the android
    # presets and scripts/android/adb_test_runner.sh).

    # Verify test for Granizo-signed.PDF (self-signed certificate) - should succeed with flag
    # Uses --skip-certificate-validation to bypass untrusted root check
    add_test(
        NAME "Tools.verify.Granizo-signed.with-flag"
        COMMAND vanillapdf.tools verify -f "${VANILLAPDF_CORPUS_DIR}/custom/Granizo-signed.PDF" --skip-certificate-validation
    )

    # Verify test for Granizo-signed.PDF without flag - should fail (untrusted root)
    add_test(
        NAME "Tools.verify.Granizo-signed.without-flag"
        COMMAND vanillapdf.tools verify -f "${VANILLAPDF_CORPUS_DIR}/custom/Granizo-signed.PDF"
    )
    set_tests_properties("Tools.verify.Granizo-signed.without-flag" PROPERTIES WILL_FAIL TRUE)

    # Signing with a key file protected with RC2, which only the OpenSSL legacy provider decrypts
    if(VANILLAPDF_ENABLE_OPENSSL_LEGACY_PROVIDER)
        add_test(
            NAME "Tools.sign.legacy-rc2-key"
            COMMAND vanillapdf.tools sign -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/sample-document.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/sign-legacy-rc2-key.pdf" -k "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/certificates/Test_Legacy_RC2.pfx" -p test -l "${VANILLAPDF_SOLUTION_SOURCE_DIR}/scripts/VanillaPDF.lic"
        )
        set_tests_properties("Tools.sign.legacy-rc2-key" PROPERTIES FIXTURES_SETUP ToolsLegacySignature)

        add_test(
            NAME "Tools.verify.legacy-rc2-key"
            COMMAND vanillapdf.tools verify -f "${CMAKE_CURRENT_BINARY_DIR}/sign-legacy-rc2-key.pdf" --skip-certificate-validation
        )
        set_tests_properties("Tools.verify.legacy-rc2-key" PROPERTIES FIXTURES_REQUIRED ToolsLegacySignature)

        # RC2 needs the legacy provider module, see cmake/test_environment.cmake
        set_tests_properties("Tools.sign.legacy-rc2-key" "Tools.verify.legacy-rc2-key" PROPERTIES
            ENVIRONMENT_MODIFICATION "${VANILLAPDF_TEST_ENVIRONMENT}"
        )
    endif()

    # sign_custom and sign_observer, each checked by verify. The signature interoperability
    # workflow also checks them with pdfsig and pyHanko, but on Linux only.
    if(VANILLAPDF_ENABLE_ENCRYPTION)
        set(TOOLS_SIGNING_SOURCE "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/sample-document.pdf")
        set(TOOLS_SIGNING_KEY "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/certificates/Test_EC384_SHA512.pfx")
        set(TOOLS_SIGNING_LICENSE "${VANILLAPDF_SOLUTION_SOURCE_DIR}/scripts/VanillaPDF.lic")

        add_test(
            NAME "Tools.sign_custom"
            COMMAND vanillapdf.tools sign_custom -s "${TOOLS_SIGNING_SOURCE}" -d "${CMAKE_CURRENT_BINARY_DIR}/sign-custom.pdf" -k "${TOOLS_SIGNING_KEY}" -p test -l "${TOOLS_SIGNING_LICENSE}"
        )
        set_tests_properties("Tools.sign_custom" PROPERTIES FIXTURES_SETUP ToolsSignCustom)

        add_test(
            NAME "Tools.verify.sign_custom"
            COMMAND vanillapdf.tools verify -f "${CMAKE_CURRENT_BINARY_DIR}/sign-custom.pdf" --skip-certificate-validation
        )
        set_tests_properties("Tools.verify.sign_custom" PROPERTIES FIXTURES_REQUIRED ToolsSignCustom)

        # An approval signature, and a certification at each access permissions level
        set(TOOLS_SIGN_OBSERVER_VARIANTS "approval" "certify-1" "certify-2" "certify-3")
        foreach(TOOLS_SIGN_OBSERVER_VARIANT IN LISTS TOOLS_SIGN_OBSERVER_VARIANTS)
            set(TOOLS_SIGN_OBSERVER_ARGUMENTS "")
            if(TOOLS_SIGN_OBSERVER_VARIANT MATCHES "^certify-([1-3])$")
                set(TOOLS_SIGN_OBSERVER_ARGUMENTS --certify ${CMAKE_MATCH_1})
            endif()

            add_test(
                NAME "Tools.sign_observer.${TOOLS_SIGN_OBSERVER_VARIANT}"
                COMMAND vanillapdf.tools sign_observer -s "${TOOLS_SIGNING_SOURCE}" -d "${CMAKE_CURRENT_BINARY_DIR}/sign-observer-${TOOLS_SIGN_OBSERVER_VARIANT}.pdf" -k "${TOOLS_SIGNING_KEY}" -p test -l "${TOOLS_SIGNING_LICENSE}" ${TOOLS_SIGN_OBSERVER_ARGUMENTS}
            )
            set_tests_properties("Tools.sign_observer.${TOOLS_SIGN_OBSERVER_VARIANT}" PROPERTIES FIXTURES_SETUP "ToolsSignObserver.${TOOLS_SIGN_OBSERVER_VARIANT}")

            add_test(
                NAME "Tools.verify.sign_observer.${TOOLS_SIGN_OBSERVER_VARIANT}"
                COMMAND vanillapdf.tools verify -f "${CMAKE_CURRENT_BINARY_DIR}/sign-observer-${TOOLS_SIGN_OBSERVER_VARIANT}.pdf" --skip-certificate-validation
            )
            set_tests_properties("Tools.verify.sign_observer.${TOOLS_SIGN_OBSERVER_VARIANT}" PROPERTIES FIXTURES_REQUIRED "ToolsSignObserver.${TOOLS_SIGN_OBSERVER_VARIANT}")
        endforeach()

        # sign_observer writes the whole file again, which would break the earlier signatures,
        # so it refuses a signed document: one with a signed field (approval), and one that
        # also has /Perms (certify-1).
        # A test with PASS_REGULAR_EXPRESSION ignores the exit code, so each case is two tests:
        # one matches the message, so that any other failure does not pass, and one checks
        # that the exit code reports the failure.
        foreach(TOOLS_SIGN_OBSERVER_VARIANT "approval" "certify-1")
            add_test(
                NAME "Tools.sign_observer.refuse-signed.${TOOLS_SIGN_OBSERVER_VARIANT}"
                COMMAND vanillapdf.tools sign_observer -s "${CMAKE_CURRENT_BINARY_DIR}/sign-observer-${TOOLS_SIGN_OBSERVER_VARIANT}.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/sign-observer-refuse-signed-${TOOLS_SIGN_OBSERVER_VARIANT}.pdf" -k "${TOOLS_SIGNING_KEY}" -p test -l "${TOOLS_SIGNING_LICENSE}"
            )
            set_tests_properties("Tools.sign_observer.refuse-signed.${TOOLS_SIGN_OBSERVER_VARIANT}" PROPERTIES
                FIXTURES_REQUIRED "ToolsSignObserver.${TOOLS_SIGN_OBSERVER_VARIANT}"
                PASS_REGULAR_EXPRESSION "The document is already signed"
            )

            add_test(
                NAME "Tools.sign_observer.refuse-signed.${TOOLS_SIGN_OBSERVER_VARIANT}.exit-code"
                COMMAND vanillapdf.tools sign_observer -s "${CMAKE_CURRENT_BINARY_DIR}/sign-observer-${TOOLS_SIGN_OBSERVER_VARIANT}.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/sign-observer-refuse-signed-${TOOLS_SIGN_OBSERVER_VARIANT}-exit-code.pdf" -k "${TOOLS_SIGNING_KEY}" -p test -l "${TOOLS_SIGNING_LICENSE}"
            )
            set_tests_properties("Tools.sign_observer.refuse-signed.${TOOLS_SIGN_OBSERVER_VARIANT}.exit-code" PROPERTIES
                FIXTURES_REQUIRED "ToolsSignObserver.${TOOLS_SIGN_OBSERVER_VARIANT}"
                WILL_FAIL TRUE
            )
        endforeach()
    endif()

    # Certificate encrypted documents generated by scripts/generate_certificate_encrypted_fixtures.py.
    # Their envelopes are addressed to issuer C=SK, serial 4: the TestUser3 certificate of the corpus.
    set(DECRYPT_TEST_FILES
        "s4-rc4-128-3des"
        "s5-aesv3-aes256"
    )

    # RC2 envelopes, which only the OpenSSL legacy provider decrypts
    if(VANILLAPDF_ENABLE_OPENSSL_LEGACY_PROVIDER)
        list(APPEND DECRYPT_TEST_FILES
            "s4-rc4-40-rc2-40"
            "s5-aesv3-rc2-128"
        )
    endif()

    foreach(DECRYPT_TEST_FILE ${DECRYPT_TEST_FILES})
        add_test(
            NAME "Tools.decrypt.${DECRYPT_TEST_FILE}"
            COMMAND vanillapdf.tools decrypt -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/certificate-encrypted/${DECRYPT_TEST_FILE}.pdf" -k "${VANILLAPDF_CORPUS_DIR}/certificates/TestUser3.pfx" -d "${CMAKE_CURRENT_BINARY_DIR}/decrypt-${DECRYPT_TEST_FILE}.pdf" -l "${VANILLAPDF_SOLUTION_SOURCE_DIR}/scripts/VanillaPDF.lic"
        )

        # The RC2 envelopes need the legacy provider module, see cmake/test_environment.cmake
        set_tests_properties("Tools.decrypt.${DECRYPT_TEST_FILE}" PROPERTIES ENVIRONMENT_MODIFICATION "${VANILLAPDF_TEST_ENVIRONMENT}")
    endforeach()

    # Validate tests (paths are relative to the fetched corpus)
    set(VALIDATE_TEST_FILES
        "example.pdf"
        "19005-1_FAQ.PDF"
        "custom/minimalist.pdf"
        "pdf-association/pdf20examples/Simple-PDF-2.0-file.pdf"

        # Cross-reference stream that does not list itself
        "request_for_taxpayer.pdf"
        "pdfjs/issue5874.pdf"
    )

    foreach(TEST_FILE ${VALIDATE_TEST_FILES})
        string(REPLACE "/" "." TEST_NAME "${TEST_FILE}")
        string(REPLACE "\\" "." TEST_NAME "${TEST_NAME}")
        string(REGEX REPLACE "\\.[pP][dD][fF]$" "" TEST_NAME "${TEST_NAME}")

        add_test(
            NAME "Tools.validate.${TEST_NAME}"
            COMMAND vanillapdf.tools validate -f "${VANILLAPDF_CORPUS_DIR}/${TEST_FILE}"
        )
        set_tests_properties("Tools.validate.${TEST_NAME}" PROPERTIES
            PASS_REGULAR_EXPRESSION "Issues: 0 \\(0 error"
        )
    endforeach()

    # Validate tests for files with known structural errors (expected to fail validation)

    # bug1011159.pdf: 1 TrailerSizeMismatch warning (code=202) only - still reports VALID
    add_test(
        NAME "Tools.validate.pdfjs.bug1011159"
        COMMAND vanillapdf.tools validate -f "${VANILLAPDF_CORPUS_DIR}/pdfjs/bug1011159.pdf"
    )
    set_tests_properties("Tools.validate.pdfjs.bug1011159" PROPERTIES
        PASS_REGULAR_EXPRESSION "Issues: 1 \\(0 error\\(s\\), 1 warning"
    )

    # objstm-self-contained.pdf: object stream 3 is stored inside itself, reported (code=304)
    # for both compressed entries - the object stream itself and object 4 stored inside it
    add_test(
        NAME "Tools.validate.objstm-self-contained"
        COMMAND vanillapdf.tools validate -f "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/objstm-self-contained.pdf"
    )
    set_tests_properties("Tools.validate.objstm-self-contained" PROPERTIES
        PASS_REGULAR_EXPRESSION "Issues: 2 \\(2 error\\(s\\), 0 warning\\(s\\)\\)[\r\n]+\\[severity=3 code=304\\]"
    )

    # nesting-too-deep.pdf: object 4 holds 10,000 nested arrays and dictionaries, which
    # exhausted the stack of the recursive parser. The document opens, and only a read
    # of object 4 fails, with a parse error. The test matches the log line of the
    # library, which names the cause. The limit in the message depends on
    # VANILLAPDF_MAX_NESTING_DEPTH.
    #
    # See also: https://github.com/vanillapdf/vanillapdf/issues/801
    add_test(
        NAME "Tools.print_object.nesting-too-deep"
        COMMAND vanillapdf.tools print_object -f "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/nesting-too-deep.pdf" -o 4
    )
    set_tests_properties("Tools.print_object.nesting-too-deep" PROPERTIES
        PASS_REGULAR_EXPRESSION "Arrays and dictionaries are nested deeper than [0-9]+ levels"
    )

    # An incremental update writes only the changed objects and copies the original
    # bytes, so it never reads object 4 and succeeds.
    add_test(
        NAME "Tools.incremental.nesting-too-deep"
        COMMAND vanillapdf.tools incremental -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/nesting-too-deep.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/incremental-nesting-too-deep.pdf"
    )

    # page-tree-cycle.pdf: the Pages node 4 lists itself in /Kids, and
    # page-tree-shared-node.pdf: the root lists the Pages node 3 twice. A walk of
    # the page tree without a cycle check never ended (extract) or exhausted the
    # stack (remove_page). Both walks now fail with a parse error. The tests match
    # the log line of the library, which names the cause.
    #
    # See also: https://github.com/vanillapdf/vanillapdf/issues/802
    add_test(
        NAME "Tools.extract.page-tree-cycle"
        COMMAND vanillapdf.tools extract -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/page-tree-cycle.pdf"
    )
    set_tests_properties("Tools.extract.page-tree-cycle" PROPERTIES
        PASS_REGULAR_EXPRESSION "The page tree reaches the node 4 0 R more than once"
    )

    add_test(
        NAME "Tools.remove_page.page-tree-cycle"
        COMMAND vanillapdf.tools remove_page -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/page-tree-cycle.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/remove_page-page-tree-cycle.pdf" -n 1
    )
    set_tests_properties("Tools.remove_page.page-tree-cycle" PROPERTIES
        PASS_REGULAR_EXPRESSION "The page tree reaches the node 4 0 R more than once"
    )

    add_test(
        NAME "Tools.extract.page-tree-shared-node"
        COMMAND vanillapdf.tools extract -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/page-tree-shared-node.pdf"
    )
    set_tests_properties("Tools.extract.page-tree-shared-node" PROPERTIES
        PASS_REGULAR_EXPRESSION "The page tree reaches the node 3 0 R more than once"
    )

    # reference-loop.pdf: the catalog's /Pages is 4 0 R, object 4 holds 5 0 R, and
    # object 5 holds 4 0 R. Once the references of the loop were cached, the check
    # of a cached reference followed the loop again on every step and exhausted the
    # stack, which stopped the process. A save caches them before it walks the
    # objects. The save now fails with a conversion error. The test matches the log
    # line of the library, which names the cause. The writer renumbers the objects,
    # so the number in the message is not fixed.
    #
    # See also: https://github.com/vanillapdf/vanillapdf/issues/830
    add_test(
        NAME "Tools.resave.reference-loop"
        COMMAND vanillapdf.tools resave -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/reference-loop.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/resave-reference-loop.pdf"
    )
    set_tests_properties("Tools.resave.reference-loop" PROPERTIES
        PASS_REGULAR_EXPRESSION "Cyclic reference was found for [0-9]+ 0 R"
    )

    # Read tests using memory IO strategy (paths are relative to the fetched corpus)
    set(MEMORY_STRATEGY_TEST_FILES
        "example.pdf"
        "19005-1_FAQ.PDF"
        "custom/minimalist.pdf"
        "pdf-association/pdf20examples/Simple-PDF-2.0-file.pdf"
    )

    foreach(TEST_FILE ${MEMORY_STRATEGY_TEST_FILES})
        # Derive test name from file path: replace / and \ with . and remove extension
        string(REPLACE "/" "." TEST_NAME "${TEST_FILE}")
        string(REPLACE "\\" "." TEST_NAME "${TEST_NAME}")
        string(REGEX REPLACE "\\.[pP][dD][fF]$" "" TEST_NAME "${TEST_NAME}")

        add_test(
            NAME "Tools.read.${TEST_NAME}"
            COMMAND vanillapdf.tools read -f "${VANILLAPDF_CORPUS_DIR}/${TEST_FILE}"
        )
    endforeach()

    # Non-ASCII path coverage: this CJK-named fixture lives in-repo rather than in
    # the fetched corpus. git checks out a UTF-8 filename correctly on every
    # platform and locale, whereas a non-ASCII name inside the downloaded archive
    # trips libarchive's locale conversion during extraction ("Pathname can't be
    # converted from UTF-8 to current locale" under a C/POSIX locale). Reading it
    # through the CLI exercises the UTF-8 app manifest end to end (argv ->
    # File_Open) — the reason narrow non-ASCII paths survive on Windows.
    add_test(
        NAME "Tools.read.chinese_names_中文的名字-2"
        COMMAND vanillapdf.tools read -f "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/chinese_names_中文的名字-2.pdf"
    )

    # remove_page sanity tests on the in-repo fixtures. The tool itself checks
    # that the page count dropped by exactly one, so each test only asserts
    # the reported counts.

    # nested-pages.pdf: root -> [3-page node, 2-page node]. Page 4 is the
    # first page of the second subtree - the regression case where the flat
    # page number used to be applied directly to the root Kids array.
    add_test(
        NAME "Tools.remove_page.nested-pages.subtree-boundary"
        COMMAND vanillapdf.tools remove_page -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/nested-pages.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/remove_page-nested-pages.pdf" -n 4
    )
    set_tests_properties("Tools.remove_page.nested-pages.subtree-boundary" PROPERTIES
        PASS_REGULAR_EXPRESSION "Removed page 4 \\(5 -> 4 pages\\)"
    )

    # Flat single-node tree, removal from the middle of the wide Kids array
    add_test(
        NAME "Tools.remove_page.flat-pages.middle"
        COMMAND vanillapdf.tools remove_page -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/flat-pages.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/remove_page-flat-pages.pdf" -n 725
    )
    set_tests_properties("Tools.remove_page.flat-pages.middle" PROPERTIES
        PASS_REGULAR_EXPRESSION "Removed page 725 \\(1451 -> 1450 pages\\)"
    )

    # First page of a document with real content
    add_test(
        NAME "Tools.remove_page.sample-document.first"
        COMMAND vanillapdf.tools remove_page -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/sample-document.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/remove_page-sample-document.pdf" -n 1
    )
    set_tests_properties("Tools.remove_page.sample-document.first" PROPERTIES
        PASS_REGULAR_EXPRESSION "Removed page 1 \\(2 -> 1 pages\\)"
    )

    # Removing the only page leaves a document with an empty page tree
    add_test(
        NAME "Tools.remove_page.chinese_names.only-page"
        COMMAND vanillapdf.tools remove_page -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/chinese_names_中文的名字-2.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/remove_page-chinese_names.pdf" -n 1
    )
    set_tests_properties("Tools.remove_page.chinese_names.only-page" PROPERTIES
        PASS_REGULAR_EXPRESSION "Removed page 1 \\(1 -> 0 pages\\)"
    )

    # Removing from an empty document reports a clean out-of-range error
    # instead of the historical silent success
    add_test(
        NAME "Tools.remove_page.minimalist.out-of-range"
        COMMAND vanillapdf.tools remove_page -s "${VANILLAPDF_SOLUTION_SOURCE_DIR}/fixtures/minimalist.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/remove_page-minimalist.pdf" -n 1
    )
    set_tests_properties("Tools.remove_page.minimalist.out-of-range" PROPERTIES
        PASS_REGULAR_EXPRESSION "out of range, the document has 0 pages"
    )

    # Concurrent loading of a file whose stream /Length integers are stored in object streams.
    # Two threads load all objects, starting at different entries, so that they initialize the object
    # streams at the same time. A regression deadlocks, so the timeout turns the hang into a failure.
    #
    # See also: https://github.com/vanillapdf/vanillapdf/issues/697
    add_test(
        NAME "Tools.stress_load.objstm_indirect_stream_length"
        COMMAND vanillapdf.tools stress_load -f "${VANILLAPDF_CORPUS_DIR}/custom/objstm_indirect_stream_length.pdf" -t 2 -i 100
    )
    set_tests_properties("Tools.stress_load.objstm_indirect_stream_length" PROPERTIES
        TIMEOUT 60
    )

    # Objects stored in an object stream of an old revision, and written again in a later revision.
    # The first object loads the old object stream, the next ones have to keep their newest version.
    #
    # See also: https://github.com/vanillapdf/vanillapdf/issues/775

    # request_for_taxpayer.pdf: object 932 loads object stream 912 of section 2,
    # object 949 is written again as a plain object in section 5, with the filled value
    add_test(
        NAME "Tools.print_object.request_for_taxpayer"
        COMMAND vanillapdf.tools print_object -f "${VANILLAPDF_CORPUS_DIR}/request_for_taxpayer.pdf" -o 932 949
    )
    set_tests_properties("Tools.print_object.request_for_taxpayer" PROPERTIES
        PASS_REGULAR_EXPRESSION "Object 949 0:[\r\n]+<<[^\r\n]*/V \\(dasfasf\\)"
    )

    # j130013du1.pdf: object 4 loads object stream 102 of section 1,
    # objects 50 and 80 are written again in object stream 123 of section 2, with two added pages
    add_test(
        NAME "Tools.print_object.j130013du1"
        COMMAND vanillapdf.tools print_object -f "${VANILLAPDF_CORPUS_DIR}/j130013du1.pdf" -o 4 50 80
    )
    set_tests_properties("Tools.print_object.j130013du1" PROPERTIES
        PASS_REGULAR_EXPRESSION "Object 50 0:[\r\n]+<</Count 6 /Kids \\[51 0 R 53 0 R 55 0 R 59 0 R 110 0 R 111 0 R\\][^\r\n]*[\r\n]+Object 80 0:[\r\n]+<</Count 26 "
    )

    # The same file saved after the old object stream has been loaded keeps the filled value
    add_test(
        NAME "Tools.resave.request_for_taxpayer.preload"
        COMMAND vanillapdf.tools resave -s "${VANILLAPDF_CORPUS_DIR}/request_for_taxpayer.pdf" -d "${CMAKE_CURRENT_BINARY_DIR}/resave-request_for_taxpayer-preload.pdf" --preload 932
    )
    set_tests_properties("Tools.resave.request_for_taxpayer.preload" PROPERTIES FIXTURES_SETUP ToolsResavePreload)

    # The save renumbers the objects, the widget is found by its field name
    add_test(
        NAME "Tools.print_object.request_for_taxpayer.resaved"
        COMMAND vanillapdf.tools print_object -f "${CMAKE_CURRENT_BINARY_DIR}/resave-request_for_taxpayer-preload.pdf" --all
    )
    set_tests_properties("Tools.print_object.request_for_taxpayer.resaved" PROPERTIES
        FIXTURES_REQUIRED ToolsResavePreload
        PASS_REGULAR_EXPRESSION "/T \\(topmostSubform\\[0\\]\\.Page1\\[0\\]\\.FederalClassification\\[0\\]\\.f1_4\\[0\\]\\) /Type /Annot /V \\(dasfasf\\)"
    )
endif()
