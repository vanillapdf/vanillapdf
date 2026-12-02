# =====================================================================================
# \file compiler_flags.cmake
# \brief Compiler configuration defaults for Vanilla.PDF
#
# This file configures optimal compilation behavior for Vanilla.PDF across supported
# platforms and compilers. It avoids global flag pollution by applying settings
# per-target through `vanillapdf_target_compile_defaults()`.
#
# Features:
# - Applies DEBUG/RELEASE macros based on build configuration.
# - Enables `/WX` or `-Werror` to treat warnings as errors (except in Release).
# - Enables strict warning levels for GCC/Clang.
# - Disables known noisy or non-critical warnings for improved developer ergonomics.
# - Configures MSVC CRT linkage via `CMAKE_MSVC_RUNTIME_LIBRARY`.
#
# To apply these defaults:
#   vanillapdf_target_compile_defaults(<target>)
#
# This module should be included after target creation.
# =====================================================================================

# Function to configure MSVC runtime library for vanillapdf targets
function(vanillapdf_configure_msvc_runtime TARGET)
    if(CMAKE_C_COMPILER_ID MATCHES "MSVC" OR CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
        if(VANILLAPDF_USE_STATIC_CRT)
            set_target_properties(${TARGET} PROPERTIES
                MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
            )
            message(STATUS "Target ${TARGET}: Using static MSVC runtime (/MT or /MTd)")
        else()
            set_target_properties(${TARGET} PROPERTIES
                MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
            )
            message(STATUS "Target ${TARGET}: Using dynamic MSVC runtime (/MD or /MDd)")
        endif()
    endif()
endfunction()

if(VANILLAPDF_ENABLE_CRTDBG)

    # The debug heap belongs to the Microsoft C runtime rather than to the
    # compiler, so clang-cl qualifies as well
    if(NOT MSVC)
        message(FATAL_ERROR
            "VANILLAPDF_ENABLE_CRTDBG requires a compiler targeting the Microsoft C runtime.")
    endif()

    # IUnknown declares its own operator new with mimalloc, which hides the
    # tracking form of pdf_new for the whole hierarchy, and the debug heap
    # would hand out blocks that the mimalloc operator delete cannot release
    if(VANILLAPDF_ENABLE_MIMALLOC)
        message(FATAL_ERROR
            "VANILLAPDF_ENABLE_CRTDBG and VANILLAPDF_ENABLE_MIMALLOC "
            "cannot be enabled simultaneously.")
    endif()
endif()

# Utility functions that change the options on per-targer basis

function(vanillapdf_target_compile_defaults TARGET)

    # Define config-specific macros
    target_compile_definitions(${TARGET} PRIVATE
        $<$<CONFIG:Debug>:DEBUG>
        $<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>,$<CONFIG:MinSizeRel>>:RELEASE>
    )

    # The debug heap exists only in the debug runtime, which the Debug
    # configuration links
    if(VANILLAPDF_ENABLE_CRTDBG)
        target_compile_definitions(${TARGET} PRIVATE
            $<$<CONFIG:Debug>:VANILLAPDF_HAVE_CRTDBG>
        )
    endif()

    # Warning level and warnings as errors for MSVC
    if(CMAKE_C_COMPILER_ID MATCHES "MSVC" OR CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
        target_compile_options(${TARGET} PRIVATE
            # MSVC: Enable maximum warning level for all configurations
            /W4
            # MSVC: apply /WX for Debug and RelWithDebInfo
            $<$<CONFIG:Debug>:/WX>
            $<$<CONFIG:RelWithDebInfo>:/WX>
        )
        # MSVC linker: treat linker warnings as errors
        target_link_options(${TARGET} PRIVATE
            $<$<CONFIG:Debug>:/WX>
            $<$<CONFIG:RelWithDebInfo>:/WX>
        )
    endif()

    # Warnings as errors for GCC, Clang, AppleClang (C and C++)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang" OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
        target_compile_options(${TARGET} PRIVATE
            $<$<CONFIG:Debug>:-Werror>
            $<$<CONFIG:RelWithDebInfo>:-Werror>
        )
    endif()

    # Linker warnings as errors.
    # Apple ld uses -fatal_warnings (single dash, underscore); GNU ld and lld
    # use --fatal-warnings (double dash, hyphen).
    if(CMAKE_CXX_COMPILER_ID MATCHES "AppleClang" OR CMAKE_C_COMPILER_ID MATCHES "AppleClang")
        target_link_options(${TARGET} PRIVATE
            $<$<CONFIG:Debug>:-Wl,-fatal_warnings>
            $<$<CONFIG:RelWithDebInfo>:-Wl,-fatal_warnings>
        )
    elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang" OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_link_options(${TARGET} PRIVATE
            $<$<CONFIG:Debug>:-Wl,--fatal-warnings>
            $<$<CONFIG:RelWithDebInfo>:-Wl,--fatal-warnings>
        )
    endif()

    # GCC/Clang warnings
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")

        # Apply to both C and C++
        target_compile_options(${TARGET} PRIVATE

            # Enable maximum warning level
            -Wall
            -Wextra

            # GCC warns on pragma region directive, which is only IDE feature
            # It could be solved with #ifdef only for MSVC
            # All other pragmas are only for suppressing specific warnings on MSVC
            -Wno-unknown-pragmas

            # On Linux arm GCC the entire log is filled with notes:

            # parameter passing for argument of type 'std::_Rb_tree<vanillapdf::syntax::IndirectReferenceObject,
            # std::pair<const vanillapdf::syntax::IndirectReferenceObject, bool>,
            # std::_Select1st<std::pair<const vanillapdf::syntax::IndirectReferenceObject, bool> >,
            # std::less<vanillapdf::syntax::IndirectReferenceObject>,
            # std::allocator<std::pair<const vanillapdf::syntax::IndirectReferenceObject, bool> > >::const_iterator' changed in GCC 7.1

            # That warning is telling you that there was a subtle ABI change
            # (actually a conformance fix) between 6 and 7.1,
            # such that libraries built with 6.x or earlier may not work properly when called
            # from code built with 7.x (and vice-versa).
            # As long as all your C++ code is built with GCC 7.1 or later, you can safely ignore this warning.
            # To disable it, pass -Wno-psabi to the compiler.
            # https://gcc.gnu.org/bugzilla/show_bug.cgi?id=77728
            -Wno-psabi

            # There are quite some parameters defined in functions, however they are not used.
            # I do not really consider this an issue, as even having the name of the parameter gives you some insights.
            # Having just the type even if it is currently not used is not a bug for me.
            -Wno-unused-parameter
        )

        # Apply only to C
        target_compile_options(${TARGET} PRIVATE

            # The C sources include the public C headers, so these warnings check
            # the headers the way a strict C consumer compiles them.
            # A declaration with empty parentheses has no prototype in C and
            # breaks consumers that build with -Wstrict-prototypes -Werror.
            # Clang enables -Wstrict-prototypes with -Wpedantic, GCC does not.
            $<$<COMPILE_LANGUAGE:C>:-Wpedantic>
            $<$<COMPILE_LANGUAGE:C>:-Wstrict-prototypes>
        )

        # Apply only to C++
        target_compile_options(${TARGET} PRIVATE

            # Variables in constructors should be initialized in order
            # they were declared. I prefer initializing variables
            # in order they make sense and are declared as constructor parameters.
            # This should be harmless unless you take at least a little care.
            $<$<COMPILE_LANGUAGE:CXX>:-Wno-reorder>
        )
    endif()
endfunction()
