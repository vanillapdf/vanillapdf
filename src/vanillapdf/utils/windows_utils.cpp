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

std::wstring WindowsUtils::GetExtendedLengthPath(const std::wstring& path) {
    const std::wstring verbatim_prefix = L"\\\\?\\";
    const std::wstring verbatim_nt_prefix = L"\\??\\";
    const std::wstring device_prefix = L"\\\\.\\";
    const std::wstring unc_prefix = L"\\\\";
    const std::wstring verbatim_unc_prefix = L"\\\\?\\UNC\\";

    // A verbatim or a device path is already passed to the system unchanged
    bool is_verbatim = (path.compare(0, verbatim_prefix.size(), verbatim_prefix) == 0);
    bool is_verbatim_nt = (path.compare(0, verbatim_nt_prefix.size(), verbatim_nt_prefix) == 0);
    bool is_device = (path.compare(0, device_prefix.size(), device_prefix) == 0);
    if (is_verbatim || is_verbatim_nt || is_device) {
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

    // \\server\share\... -> \\?\UNC\server\share\...
    bool is_unc = (full_path.compare(0, unc_prefix.size(), unc_prefix) == 0);
    if (is_unc) {
        auto share_path = full_path.substr(unc_prefix.size());
        return verbatim_unc_prefix + share_path;
    }

    return verbatim_prefix + full_path;
}

} // vanillapdf

#endif /* _WIN32 */
