#include "network.hpp"
#include "protocol.hpp"
#include "store.hpp"

#include <iostream>

class Server {
public:
    int run(SOCKET listener);

private:
    void serve(SOCKET client);
    std::string handleLine(const std::string& line);

    Store store;
    Protocol protocol;
    Transaction transaction;
};

std::string Server::handleLine(const std::string& line) {
    const auto command = protocol.parse(line);
    Store& current = transaction.view(store);
    switch (command.operation) {
    case Operation::Get:
        return protocol.formatValue(current.get(command.key));
    case Operation::Set:
        return current.set(command.key, command.value) ? "OK" : "ERROR LIMIT_EXCEEDED";
    case Operation::Size:
        return "SIZE " + std::to_string(current.size());
    case Operation::Exists:
        return current.get(command.key) ? "EXISTS 1" : "EXISTS 0";
    case Operation::Del:
        return current.del(command.key) ? "DELETED 1" : "DELETED 0";
    case Operation::Begin:
        return transaction.begin(store) ? "OK" : "ERROR TRANSACTION_ACTIVE";
    case Operation::Commit:
        return transaction.commit(store) ? "OK" : "ERROR NO_TRANSACTION";
    case Operation::Rollback:
        return transaction.rollback() ? "OK" : "ERROR NO_TRANSACTION";
    case Operation::Error:
        return command.error;
    }
    return "ERROR UNKNOWN_COMMAND";
}

void Server::serve(SOCKET client) {
    char buffer[4096];
    std::string line;
    int received;
    while ((received = recv(client, buffer, sizeof(buffer), 0)) > 0) {
        for (int i = 0; i < received; ++i) {
            const char ch = buffer[i];
            if (ch == '\n') {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (!sendAll(client, handleLine(line) + "\n")) {
                    return;
                }
                line.clear();
            } else {
                line.push_back(ch);
                // One extra CR can still be part of the CRLF terminator.
                if (line.size() > Protocol::maxLine &&
                    !(line.size() == Protocol::maxLine + 1 && ch == '\r')) {
                    sendAll(client, "ERROR LINE_TOO_LONG\n");
                    return;
                }
            }
        }
    }
}

int Server::run(SOCKET listener) {
    const auto address = serverAddress();
    if (bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR) {
        return socketError("bind 127.0.0.1:6379");
    }
    if (listen(listener, SOMAXCONN) == SOCKET_ERROR) {
        return socketError("listen");
    }
    std::cout << "Listening on 127.0.0.1:6379" << std::endl;
    for (;;) {
        const SOCKET client = accept(listener, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            return socketError("accept");
        }
        serve(client);
        transaction.discard();
        closesocket(client);
    }
}

int main() {
    WSADATA data{};
    const int error = WSAStartup(MAKEWORD(2, 2), &data);
    if (error != 0) {
        std::cerr << "WSAStartup failed: " << error << '\n';
        return 1;
    }
    const SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    int result;
    if (listener == INVALID_SOCKET) {
        result = socketError("socket");
    } else {
        result = Server{}.run(listener);
        closesocket(listener);
    }
    WSACleanup();
    return result;
}
