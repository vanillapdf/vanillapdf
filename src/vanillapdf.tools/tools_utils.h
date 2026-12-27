#ifndef _VANILLAPDF_TOOLS_UTILS_H
#define _VANILLAPDF_TOOLS_UTILS_H

#include "tools.h"

#include <exception>
#include <stdexcept>
#include <string>

// A failed C API call, or a document that a command cannot work with
class ToolsException : public std::runtime_error {
public:
    explicit ToolsException(const std::string& message);
    ToolsException(error_type error_code, const std::string& message);

    error_type GetErrorCode(void) const noexcept {
        return m_error_code;
    }

private:
    error_type m_error_code = VANILLAPDF_ERROR_GENERAL;
};

// Throws ToolsException when a C API call fails. The message names the call and its place.
#define THROW_IF_NOT_SUCCESS(fn) \
do { \
    error_type __result__ = (fn); \
    if (VANILLAPDF_ERROR_SUCCESS != __result__) \
    { \
        ToolsUtils::ThrowCallFailed(__result__, #fn, __FILE__, __LINE__); \
    } \
} while(0)

// General helpers of the tools project. The helpers for the syntax objects are in object_utils.h,
// array_object_utils.h, dictionary_object_utils.h and file_utils.h.
//
// A command written with the throwing helpers runs through RunCommand, and every callback that
// the library calls runs through GuardCallback: no exception may cross the C interface.
class ToolsUtils {
public:
    // Runs a command, and turns an exception into the exit code of the tool
    template <typename Function>
    static int RunCommand(Function function) noexcept {
        try {
            function();
            return VANILLAPDF_TOOLS_ERROR_SUCCESS;
        } catch (const std::exception& exception) {
            printf("Error: %s\n", exception.what());
            return VANILLAPDF_TOOLS_ERROR_FAILURE;
        } catch (...) {

            // The function is noexcept: an exception of any other type would end the program
            printf("Error: Unknown exception\n");
            return VANILLAPDF_TOOLS_ERROR_FAILURE;
        }
    }

    // Runs the body of a callback, and turns an exception into the error code the library expects
    template <typename Function>
    static error_type GuardCallback(Function function) noexcept {
        try {
            function();
            return VANILLAPDF_ERROR_SUCCESS;
        } catch (const ToolsException& exception) {
            printf("Error: %s\n", exception.what());
            return exception.GetErrorCode();
        } catch (const std::exception& exception) {
            printf("Error: %s\n", exception.what());
            return VANILLAPDF_ERROR_GENERAL;
        } catch (...) {

            // No exception may cross the C interface back into the library
            printf("Error: Unknown exception\n");
            return VANILLAPDF_ERROR_GENERAL;
        }
    }

    [[noreturn]] static void ThrowCallFailed(error_type error_code, const char* call, const char* file, int line);

    // Two uppercase hexadecimal digits per byte
    static std::string ToHexadecimal(string_type data, size_type size);
};

#endif /* _VANILLAPDF_TOOLS_UTILS_H */
