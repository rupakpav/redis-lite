#include "network.hpp"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <iostream>

int runWithSocket(int (*run)(SOCKET)) {
#ifdef _WIN32
    WSADATA data{};
    const int error = WSAStartup(MAKEWORD(2, 2), &data);
    if (error != 0) {
        std::cerr << "WSAStartup failed: " << error << '\n';
        return 1;
    }
#endif
    const SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    int result;
    if (sock == INVALID_SOCKET) {
        result = socketError("socket");
    } else {
        result = run(sock);
        closesocket(sock);
    }
#ifdef _WIN32
    WSACleanup();
#endif
    return result;
}

sockaddr_in serverAddress() {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(6379);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return address;
}

bool sendAll(SOCKET socket, std::string_view bytes) {
#ifdef _WIN32
    constexpr int flags = 0;
#else
    // A disconnected peer must not terminate the server with SIGPIPE.
    constexpr int flags = MSG_NOSIGNAL;
#endif
    while (!bytes.empty()) {
        const auto size = (std::min)(bytes.size(), static_cast<std::size_t>(INT_MAX));
        const auto sent = send(socket, bytes.data(), static_cast<int>(size), flags);
        if (sent <= 0) {
            return false;
        }
        bytes.remove_prefix(sent);
    }
    return true;
}

int socketError(const char* operation) {
#ifdef _WIN32
    const int code = WSAGetLastError();
    std::cerr << operation << " failed (Winsock " << code << ")\n";
#else
    std::perror(operation);
#endif
    return 1;
}
