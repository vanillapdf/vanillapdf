#include "precompiled.h"

#if _WIN32

// Include header for this file
#include "utils/windows_utils.h"

// Platform specific headers
#include "Windows.h"

namespace vanillapdf {

std::wstring WindowsUtils::MultiByteToWideChar(const std::string& data) {
    return MultiByteToWideChar(data, CP_UTF8);
}

std::wstring WindowsUtils::MultiByteToWideChar(const std::string& data, int code_page) {

    int wide_string_size = ::MultiByteToWideChar(code_page, 0, data.c_str(), -1, nullptr, 0);
    if (wide_string_size == 0) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not convert to wide char: {}, errno: {}", data, GetLastError());
    }

    std::wstring result_wide;
    result_wide.resize(wide_string_size);

    auto conversion_result = ::MultiByteToWideChar(code_page, 0, data.c_str(), -1, result_wide.data(), wide_string_size);
    if (conversion_result == 0) {
        LOG_ERROR_AND_THROW(IOErrorException, "Could not convert to wide char: {}, errno: {}", data, GetLastError());
    }

    // The converted size includes the terminating NUL.
    // std::wstring keeps its own terminator, so the NUL is not part of the text.
    result_wide.resize(conversion_result - 1);
    return result_wide;
}

// A path of this length or longer gets the extended-length prefix.
// 248 is MAX_PATH minus 12 (an 8.3 file name), the limit of CreateDirectoryW.
// Java, Go and Rust add the prefix from the same length.
static constexpr size_t EXTENDED_LENGTH_PATH_THRESHOLD = 248;

static constexpr std::wstring_view VERBATIM_PREFIX = L"\\\\?\\";
static constexpr std::wstring_view VERBATIM_NT_PREFIX = L"\\??\\";
static constexpr std::wstring_view DEVICE_PREFIX = L"\\\\.\\";
static constexpr std::wstring_view UNC_PREFIX = L"\\\\";
static constexpr std::wstring_view VERBATIM_UNC_PREFIX = L"\\\\?\\UNC\\";

static bool StartsWith(const std::wstring& path, std::wstring_view prefix) {
    auto prefix_size = prefix.size();
    return (path.compare(0, prefix_size, prefix) == 0);
}

// A verbatim path is passed to the system unchanged: no normalization, no length limit
static bool IsVerbatimPath(const std::wstring& path) {
    return StartsWith(path, VERBATIM_PREFIX)
        || StartsWith(path, VERBATIM_NT_PREFIX);
}

std::wstring WindowsUtils::GetExtendedLengthPath(const std::wstring& path) {
    if (IsVerbatimPath(path)) {
        return path;
    }

    // The system does not normalize a path with the prefix. GetFullPathNameW
    // does it before the prefix is added, as the system does for a short path:
    //
    // relative path -> absolute path
    // forward slashes -> backslashes
    // . and .. -> resolved
    // dots and spaces at the end of a name -> removed
    auto full_path_size = ::GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (full_path_size == 0) {

        // The open reports the error for the original path
        return path;
    }

    std::wstring full_path;
    full_path.resize(full_path_size);

    auto full_path_length = ::GetFullPathNameW(path.c_str(), full_path_size, full_path.data(), nullptr);
    if (full_path_length == 0 || full_path_size <= full_path_length) {
        return path;
    }

    full_path.resize(full_path_length);

    // A short path opens as before
    if (full_path.size() < EXTENDED_LENGTH_PATH_THRESHOLD) {
        return path;
    }

    // A prefix written with forward slashes is a prefix after the resolution,
    // and must not be taken for a network path:
    //
    // //?/C:/... -> \\?\C:\...
    if (IsVerbatimPath(full_path)) {
        return full_path;
    }

    // A device path keeps the length limit. After the resolution it names the
    // same object as the verbatim path, which has no limit:
    //
    // \\.\C:\... or //./C:/... -> \\.\C:\... -> \\?\C:\...
    if (StartsWith(full_path, DEVICE_PREFIX)) {
        auto device_prefix_size = DEVICE_PREFIX.size();
        auto device_path = full_path.substr(device_prefix_size);
        return std::wstring(VERBATIM_PREFIX) + device_path;
    }

    // \\server\share\... -> \\?\UNC\server\share\...
    if (StartsWith(full_path, UNC_PREFIX)) {
        auto unc_prefix_size = UNC_PREFIX.size();
        auto share_path = full_path.substr(unc_prefix_size);
        return std::wstring(VERBATIM_UNC_PREFIX) + share_path;
    }

    return std::wstring(VERBATIM_PREFIX) + full_path;
}

} // vanillapdf

#endif /* _WIN32 */
