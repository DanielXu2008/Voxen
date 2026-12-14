#pragma once

#include "ixwebsocket/IXNetSystem.h"
#include "ixwebsocket/IXWebSocketServer.h"

#include <string>
#include <span>
#include <cstdint>

class AppServer {
public:
    AppServer(int port, std::string host);
    ~AppServer();

    void start();
    void stop();

    void broadcastBinary(std::span<const std::uint8_t> data);

private:
    int port_;
    std::string host_;

    ix::WebSocketServer server_;
};
