#include "network.hpp"

#include <algorithm>
#include <climits>
#include <iostream>

sockaddr_in serverAddress() {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(6379);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return address;
}

bool sendAll(SOCKET socket, std::string_view bytes) {
    while (!bytes.empty()) {
        const auto size = (std::min)(bytes.size(), static_cast<std::size_t>(INT_MAX));
        const int sent = send(socket, bytes.data(), static_cast<int>(size), 0);
        if (sent <= 0) {
            return false;
        }
        bytes.remove_prefix(sent);
    }
    return true;
}

int socketError(const char* operation) {
    const int code = WSAGetLastError();
    std::cerr << operation << " failed (Winsock " << code << ")\n";
    return 1;
}
