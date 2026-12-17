#include "tools_utils.h"

// ---- ToolsException ----

ToolsException::ToolsException(const std::string& message)
    : std::runtime_error(message) {
}

ToolsException::ToolsException(error_type error_code, const std::string& message)
    : std::runtime_error(message), m_error_code(error_code) {
}

// ---- ToolsUtils ----

void ToolsUtils::ThrowCallFailed(error_type error_code, const char* call, const char* file, int line) {
    std::string error_code_text = std::to_string(error_code);
    std::string line_text = std::to_string(line);
    std::string message = std::string("Function call \"") + call + "\" has failed with result " + error_code_text + " { " + file + ":" + line_text + " }";
    throw ToolsException(error_code, message);
}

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
