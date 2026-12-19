#include "protocol.hpp"

#include <array>

static bool validText(std::string_view line) {
    std::size_t pos = 0;
    while (pos < line.size()) {
        const unsigned char first = line[pos++];
        if (first < 32 || first == 127) {
            return false;
        }
        if (first < 0x80) {
            continue;
        }
        if (first < 0xc2 || first > 0xf4) {
            return false;
        }
        const std::size_t extra = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        if (line.size() - pos < extra) {
            return false;
        }
        // Exclude overlong sequences, UTF-16 surrogates and values above U+10FFFF.
        const unsigned char second = line[pos];
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
            (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90)) {
            return false;
        }
        for (std::size_t i = 0; i < extra; ++i) {
            if ((line[pos++] & 0xc0) != 0x80) {
                return false;
            }
        }
    }
    return true;
}

Command Protocol::parse(std::string_view line) const {
    const Command invalid{Operation::Error, {}, {}, "ERROR INVALID_ARGUMENTS"};
    if (!validText(line)) {
        return invalid;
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
