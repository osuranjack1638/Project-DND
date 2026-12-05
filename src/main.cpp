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

std::string shellEscapeSingle(const std::string& input) {
    std::string escaped = "'";
    for (char c : input) {
        if (c == '\'') {
            escaped += "'\\''";
        } else {
            escaped += c;
        }
    }
    escaped += "'";
    return escaped;
}

std::string runCurlRequest(const std::string& method, const std::string& restPath, const std::string& jsonBody = "", const std::string& extraHeader = ""){
    const char* urlEnv = std::getenv("SUPABASE_URL");
    const char* keyEnv = std::getenv("SUPABASE_SECRET_KEY");
    if (urlEnv == nullptr || keyEnv == nullptr) {
        std::cerr << "[ERR] Missing SUPABASE_URL or SUPABASE_KEY\n";
        return "";
    }

    std::string baseUrl(urlEnv);
    while (!baseUrl.empty() && baseUrl.back() == '/') {
        baseUrl.pop_back();
    }

    std::string fullUrl = baseUrl + restPath;
    std::string cmd = "curl -sS -X " + shellEscapeSingle(method) + " " + shellEscapeSingle(fullUrl) + " " + "-H " + shellEscapeSingle("apikey: " + std::string(keyEnv)) + " " + "-H " + shellEscapeSingle("Authorization: Bearer " + std::string(keyEnv)) + " " + "-H " + shellEscapeSingle("Content-Type: application/json");

    if (!extraHeader.empty()) {
        cmd += " -H " + shellEscapeSingle(extraHeader);
    }
    if (!jsonBody.empty()) {
        cmd += " -d " + shellEscapeSingle(jsonBody);
    }

    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        std::cerr << "[ERR] popen failed for curl\n";
        return "";
    }

    std::string output;
    char chunk[4096];
    while (std::fgets(chunk, sizeof(chunk), pipe) != nullptr) {
        output += chunk;
    }

    int status = pclose(pipe);
    if (status != 0) {
        std::cerr << "[ERR] curl exited with status " << status << "\n";
    }
    return output;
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
        } else if (method == "GET" && path == "/players") {
            std::string supabaseData = runCurlRequest("GET", "/rest/v1/players?select=*");
            if (supabaseData.empty()) {
                response = buildHTTPResponse(502, "Bad Gateway", R"({"error":"supabase_request_failed"})");
            } else {
                response = buildHTTPResponse(200, "OK", supabaseData);
            }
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