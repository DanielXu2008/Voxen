#include "server.h"

#include <stdexcept>
#include <iostream>

AppServer::AppServer(int port, std::string host) : port_(port), host_(host), server_(port, host) {
    ix::initNetSystem();
    server_.setOnClientMessageCallback(
        [](std::shared_ptr<ix::ConnectionState> connectionState, ix::WebSocket& webSocket, const ix::WebSocketMessagePtr& msg) {
            if (msg->type == ix::WebSocketMessageType::Open) {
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