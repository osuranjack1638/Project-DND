#include "config/config.hpp"
#include "http/httpUtils.hpp"
#include "routes/routes.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <cerrno>


namespace {
    void handleClient(int clientFd){
        char buffer[8192];
        std::memset(buffer, 0, sizeof(buffer));

        ssize_t bytesRead = recv(clientFd, buffer, sizeof(buffer) - 1, 0);
        if (bytesRead > 0){
            dnd::http::ParsedRequest req = dnd::http::parseRawRequest(std::string(buffer, static_cast<size_t>(bytesRead)));
            std::string response = dnd::routes::dispatch(req);

            size_t totalSent = 0;
            while(totalSent < response.size()){
                ssize_t sent = send(clientFd, response.data() + totalSent, response.size() - totalSent, 0);
                if (sent <= 0){
                    break;
                }
                totalSent += static_cast<size_t>(sent);
            }
        }

        close(clientFd);
    }
}


int main(){
    std::cout << std::unitbuf;
    int port = dnd::config::getPort(8080);

    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0) {
        std::cerr << "Failed to create socket (" << std::strerror(errno) << ")\n";
        return 1;
    }

    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(serverFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0){
        std::cerr << "Failed to bind port " << port << " (" << std::strerror(errno) << ")\n";
        close(serverFd);
        return 1;
    }

    if (listen(serverFd, 64) < 0){
        std::cerr << "Failed to listen on socket\n";
        close(serverFd);
        return 1;
    }

    std::cout << "C++ server listening. Port: " << port << "\n";

    while (true){
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientFd = accept(serverFd, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientFd < 0) {
            continue;
        }
        std::thread(handleClient, clientFd).detach();
    }

    close(serverFd);
    return 0;
}