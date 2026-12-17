#include "protocol.hpp"

#include <windows.h>
#include <array>

Command Protocol::parse(std::string_view line) const {
    const Command invalid{Operation::Error, {}, {}, "ERROR INVALID_ARGUMENTS"};
    if (line.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line.data(),
                                            static_cast<int>(line.size()), nullptr, 0) == 0) {
        return invalid;
    }
    for (const unsigned char ch : line) {
        if (ch < 32 || ch == 127) {
            return invalid;
        }
    }

    std::array<std::string_view, 3> words{};
    std::size_t count = 0;
    std::size_t pos = line.find_first_not_of(' ');
    while (pos != line.npos && count < words.size()) {
        const auto end = line.find(' ', pos);
        words[count++] = line.substr(pos, end - pos);
        pos = end == line.npos ? end : line.find_first_not_of(' ', end);
    }
    if (count == 0) {
        return invalid;
    }

    struct Spec {
        std::string_view name;
        Operation operation;
        std::size_t words;
    };
    static constexpr Spec commands[] = {
        {"GET", Operation::Get, 2}, {"SET", Operation::Set, 3}, {"DEL", Operation::Del, 2}, {"EXISTS", Operation::Exists, 2},
        {"SIZE", Operation::Size, 1}, {"BEGIN", Operation::Begin, 1},
        {"COMMIT", Operation::Commit, 1}, {"ROLLBACK", Operation::Rollback, 1}
    };
    for (const auto& spec : commands) {
        if (words[0] == spec.name) {
            if (count != spec.words || pos != line.npos) {
                return invalid;
            }
            if (words[1].size() > 64 || words[2].size() > 1024) {
                return {Operation::Error, {}, {}, "ERROR LIMIT_EXCEEDED"};
            }
            return {spec.operation, std::string(words[1]), std::string(words[2]), {}};
        }
    }
    return {Operation::Error, {}, {}, "ERROR UNKNOWN_COMMAND"};
}

std::string Protocol::formatValue(const std::string* value) const {
    return value ? "VALUE " + *value : "NOT_FOUND";
}
