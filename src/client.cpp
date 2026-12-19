#include "network.hpp"

#ifdef _WIN32
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#endif
#include <cstdio>
#include <iostream>
#include <string>

#ifdef _WIN32
bool readConsoleLine(std::string& line) {
    std::wstring wide;
    if (!std::getline(std::wcin, wide)) {
        return false;
    }
    line.clear();
    if (!wide.empty()) {
        const int length = static_cast<int>(wide.size());
        const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, nullptr, 0, nullptr, nullptr);
        line.resize(bytes);
        WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, line.data(), bytes, nullptr, nullptr);
    }
    return true;
}
#endif

bool readLine(std::string& line) {
    return static_cast<bool>(std::getline(std::cin, line));
}

int runClient(SOCKET connection) {
    const auto address = serverAddress();
    if (connect(connection, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR) {
        return socketError("connect 127.0.0.1:6379");
    }
#ifdef _WIN32
    DWORD mode;
    const bool console = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) != 0;
    if (console) {
        _setmode(_fileno(stdin), _O_U16TEXT);
    }
    const UINT previousCodePage = GetConsoleOutputCP();
    const bool consoleOutput = GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) != 0;
    if (consoleOutput) {
        SetConsoleOutputCP(CP_UTF8);
    }
    DWORD outputMode = 0;
    const bool interactive = console && consoleOutput;
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    const bool colors = interactive && GetConsoleMode(output, &outputMode)
        && SetConsoleMode(output, outputMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    const char* exitKeys = "Ctrl+Z then Enter";
    const auto readInput = console ? readConsoleLine : readLine;
#else
    const bool interactive = isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
    const bool colors = interactive;
    const char* exitKeys = "Ctrl+D";
    const auto readInput = readLine;
#endif
    if (interactive) {
        std::cout << "Redis Lite | Connected to 127.0.0.1:6379\n"
                     "Enter a command, or press " << exitKeys << " to exit.\n";
    }
    int result = 0;
    std::string line;
    for (;;) {
        if (interactive) {
            std::cout << (colors ? "\x1b[36mredis> \x1b[0m" : "redis> ") << std::flush;
        }
        if (!readInput(line)) {
            break;
        }
        line.push_back('\n');
        if (!sendAll(connection, line)) {
            result = socketError("send");
            break;
        }
        std::string response;
        char buffer[2048];
        int received;
        do {
            received = recv(connection, buffer, sizeof(buffer), 0);
            if (received > 0) {
                response.append(buffer, received);
            }
        } while (received > 0 && response.back() != '\n' && response.size() <= 1031);
        if (received <= 0 || response.back() != '\n' || response.size() > 1031) {
            std::cerr << "Incomplete or invalid server response\n";
            result = 1;
            break;
        }
        if (colors) {
            const char* color = response.rfind("ERROR ", 0) == 0 ? "\x1b[31m"
                : response == "NOT_FOUND\n" ? "\x1b[33m" : "\x1b[32m";
            std::cout << color << response << "\x1b[0m" << std::flush;
        } else {
            std::cout << response << std::flush;
        }
        if (response == "ERROR LINE_TOO_LONG\n") {
            break;
        }
    }
#ifdef _WIN32
    if (consoleOutput) {
        SetConsoleOutputCP(previousCodePage);
    }
#endif
    return result;
}

int main() {
    return runWithSocket(runClient);
}
