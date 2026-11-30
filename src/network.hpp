#pragma once

#include <winsock2.h>
#include <string_view>

sockaddr_in serverAddress();
bool sendAll(SOCKET socket, std::string_view bytes);
int socketError(const char* operation);
