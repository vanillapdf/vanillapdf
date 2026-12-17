#ifndef _VANILLAPDF_TOOLS_UTILS_H
#define _VANILLAPDF_TOOLS_UTILS_H

#include "vanillapdf/c_types.h"

#include <string>

// Helpers shared by the commands of the tools project
class ToolsUtils {
public:
    // Two uppercase hexadecimal digits per byte
    static std::string ToHexadecimal(string_type data, size_type size);
};

#endif /* _VANILLAPDF_TOOLS_UTILS_H */
