#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

int getPort(){
    const char* portEnv = std::getenv("PORT");
    if (portEnv != nullptr){
        try {
            return std::stoi(portEnv);
        } catch (...){
            return 8080;
        }
    }
    return 8080;
}

std::string buildHTTPResponse(int statusCode, const std::string& statusText, const std::string& body){
    std::ostringstream oss;
    oss << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n" << "Content-Type: application/json\r\n" << "Content-Length: " << body.size() << "\r\n" << "Connection: close\r\n\r\n" << body;
    return oss.str();
}

void handleClient(int clientFd){
    char buffer[4096];
    std::memset(buffer, 0, sizeof(buffer));

    ssize_t bytesRead = recv(clientFd, buffer, sizeof(buffer) - 1, 0);
    std::string response;

    if (bytesRead > 0){
        std::istringstream reqStream(buffer);
        std::string method, path, version;
        reqStream >> method >> path >> version;

        if (method == "GET" && path == "/ping"){
            response = buildHTTPResponse(200, "OK", R"({"status": "ok", "message":"pong"})");
        }else{
            response = buildHTTPResponse(404, "Not Found", R"({"error":"not_found"})");
        }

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



int main(){
    std::cout << std::unitbuf;
    int port = getPort();

    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0){
        std::cerr << "Failed to create socket\n";
        return 1;
    }

    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(serverFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0){
        std::cerr << "Failed to bind port " << port << "\n";
        close(serverFd);
        return 1;
    }

    if (listen(serverFd, 64) < 0){
        std::cerr << "Failed to listen on socket\n";
        close(serverFd);
        return 1;
    }

    std::cout << "C++ server listening. Port: " << port << "\n";

    while (true) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientFd = accept(serverFd, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientFd < 0){
            continue;
        }
        std::thread(handleClient, clientFd).detach();
    }

    close(serverFd);
    return 0;
}