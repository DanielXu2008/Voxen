#include "server.h"

#include <stdexcept>
#include <iostream>

AppServer::AppServer(int port, std::string host) : port_(port), host_(host), server_(port, host) {
    ix::initNetSystem();
    server_.setOnClientMessageCallback(
        [this](std::shared_ptr<ix::ConnectionState> connectionState, ix::WebSocket& webSocket, const ix::WebSocketMessagePtr& msg) {
            if (msg->type == ix::WebSocketMessageType::Open) {
                std::string origin;
                for (const auto& [k, v]: msg->openInfo.headers) {
                    if (k == "Origin" || k == "origin") {
                        origin = v;
                        break;
                    }
                }       
                if (origin != "http://localhost:5173" && origin != "http://127.0.0.1:5173") {
                    std::cout << "Rejected connection from origin: " << origin << "\n";
                    webSocket.close(1008, "origin not allowed");
                    return;
                }

                for (const auto& client: server_.getClients()) {
                    if (client.get() != &webSocket) {
                        client->close(4000, "replaced");
                    }
                }
                
                webSocket.send(R"({"type":"config","sampleRate":48000,"hop":256})", false);
                
                std::cout << "New connection from " << connectionState->getRemoteIp() << std::endl;
            } 
            else if (msg->type == ix::WebSocketMessageType::Message) {
                std::cout << "Received: " << msg->str << std::endl;
                webSocket.send(msg->str, msg->binary);
            } 
            else if (msg->type == ix::WebSocketMessageType::Close) {
                std::cout << "Connection closed" << std::endl;
            } 
            else if (msg->type == ix::WebSocketMessageType::Error) {
                std::cerr << "Error: " << msg->errorInfo.reason << std::endl;
            }
        }
    );
}

AppServer::~AppServer(){
    server_.stop();
    ix::uninitNetSystem();
}

void AppServer::start() {
    auto res = server_.listen(); 
    if (!res.first) {
        throw std::runtime_error("AppServer: " + res.second);
        return;
    }
    server_.start();
}

void AppServer::stop(){
    server_.stop();
}

void AppServer::broadcastBinary(std::span<const std::uint8_t> data) {
    const std::string payload(reinterpret_cast<const char*>(data.data()), data.size());
    for (const auto& client : server_.getClients()) {
        if (client->getReadyState() == ix::ReadyState::Open && client->bufferedAmount() < 256 * 1024) {
            client->sendBinary(payload);
        }
    }
}
