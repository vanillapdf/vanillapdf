#ifndef _WINDOWS_UTILS_H
#define _WINDOWS_UTILS_H

#if _WIN32

#include <string>

namespace vanillapdf {

class WindowsUtils {
public:
    static std::wstring MultiByteToWideChar(const std::string& data);
    static std::wstring MultiByteToWideChar(const std::string& data, int code_page);

    // Adds the extended-length prefix \\?\ when the full path (absolute,
    // normalized) has 248 characters or more, so that the Windows file
    // functions accept it. A shorter path is returned unchanged.
    static std::wstring GetExtendedLengthPath(const std::wstring& path);

private:
    WindowsUtils() = default;
};

} // vanillapdf

#endif /* _WIN32 */

#endif /* _WINDOWS_UTILS_H */
