#include "tools_utils.h"

std::string ToolsUtils::ToHexadecimal(string_type data, size_type size) {
    const char HEXADECIMAL_DIGITS[] = "0123456789ABCDEF";

    std::string result;
    result.reserve(size * 2);
    for (size_type index = 0; index < size; index += 1) {
        unsigned char value = static_cast<unsigned char>(data[index]);
        result.push_back(HEXADECIMAL_DIGITS[value >> 4]);
        result.push_back(HEXADECIMAL_DIGITS[value & 0x0F]);
    }

    return result;
}
