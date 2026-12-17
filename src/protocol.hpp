#pragma once

#include <cstddef>
#include <string>
#include <string_view>

enum class Operation { Get, Set, Del, Exists, Size, Begin, Commit, Rollback, Error };

struct Command {
    Operation operation;
    std::string key;
    std::string value;
    std::string error;
};

class Protocol {
public:
    static constexpr std::size_t maxLine = 1100;
    Command parse(std::string_view line) const;
    std::string formatValue(const std::string* value) const;
};
