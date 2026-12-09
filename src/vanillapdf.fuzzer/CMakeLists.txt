project(vanillapdf.fuzzer LANGUAGES CXX)

# Solution root folder
include("${VANILLAPDF_SOLUTION_SOURCE_DIR}/include/files.cmake")

# Additional directories in the root project
include_directories("${VANILLAPDF_SOLUTION_SOURCE_DIR}/include")

# Include local files in the directory
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")

set(VANILLAPDF_FUZZER_HEADERS
    encryption_fuzzer.h
    fuzzer.h
    handle_guard.h
)

source_group("Header Files" FILES
    ${VANILLAPDF_FUZZER_HEADERS}
)

# Helper function to add a fuzz target with standard configuration
function(add_fuzz_target TARGET_NAME SOURCE_FILE)
    add_executable(${TARGET_NAME} ${SOURCE_FILE} ${VANILLAPDF_FUZZER_HEADERS})

    # Configure default compilation parameters
    vanillapdf_target_compile_defaults(${TARGET_NAME})

    # Configure MSVC runtime library
    # Skip if already set externally (e.g. vcpkg toolchain, user, parent project)
    if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
        vanillapdf_configure_msvc_runtime(${TARGET_NAME})
    endif()

    # Apply fuzzer instrumentation and ASan to the executable
    enable_fuzzer_for_target(${TARGET_NAME})

    target_link_libraries(${TARGET_NAME} PRIVATE vanillapdf)
endfunction()

# Always-available fuzz targets
add_fuzz_target(vanillapdf.fuzz.flate_decode      fuzz_flate_decode.cpp)
add_fuzz_target(vanillapdf.fuzz.flate_predictor    fuzz_flate_predictor.cpp)
add_fuzz_target(vanillapdf.fuzz.ascii85_decode     fuzz_ascii85_decode.cpp)
add_fuzz_target(vanillapdf.fuzz.ascii85_roundtrip  fuzz_ascii85_roundtrip.cpp)
add_fuzz_target(vanillapdf.fuzz.asciihex_decode    fuzz_asciihex_decode.cpp)
add_fuzz_target(vanillapdf.fuzz.asciihex_roundtrip fuzz_asciihex_roundtrip.cpp)
add_fuzz_target(vanillapdf.fuzz.runlength_decode   fuzz_runlength_decode.cpp)
add_fuzz_target(vanillapdf.fuzz.file_parse         fuzz_file_parse.cpp)
add_fuzz_target(vanillapdf.fuzz.content_stream     fuzz_content_stream.cpp)

# These targets encrypt documents, which needs the encryption feature
if(VANILLAPDF_ENABLE_ENCRYPTION)
    add_fuzz_target(vanillapdf.fuzz.password              fuzz_password.cpp)
    add_fuzz_target(vanillapdf.fuzz.encryption_dictionary fuzz_encryption_dictionary.cpp)

    # The target loads its document templates from the source tree
    target_compile_definitions(vanillapdf.fuzz.encryption_dictionary PRIVATE
        VANILLAPDF_FUZZER_TEMPLATE_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/templates"
    )
endif()

# Conditional fuzz targets based on feature availability
if(VANILLAPDF_ENABLE_JPEG)
    add_fuzz_target(vanillapdf.fuzz.dct_decode     fuzz_dct_decode.cpp)
endif()

if(VANILLAPDF_ENABLE_JPEG2000)
    add_fuzz_target(vanillapdf.fuzz.jpx_decode     fuzz_jpx_decode.cpp)
endif()
