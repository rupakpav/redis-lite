#pragma once

#include <string_view>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

using SOCKET = int;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;
inline int closesocket(SOCKET socket) { return close(socket); }
#endif

int runWithSocket(int (*run)(SOCKET));
sockaddr_in serverAddress();
bool sendAll(SOCKET socket, std::string_view bytes);
int socketError(const char* operation);
