#include "ixwebsocket/IXNetSystem.h"
#include "ixwebsocket/IXWebSocketServer.h"

#include <string>

class AppServer {
public:
    AppServer(int port, std::string host);
    ~AppServer();

    void start();
    void stop();

private:
    int port_;
    std::string host_;

    ix::WebSocketServer server_;
};
