#include "config/config.hpp"
#include "http/httpUtils.hpp"
#include "routes/routes.hpp"
#include "auth/passwordHash.hpp"
#include "events/eventsManager.hpp"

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
    size_t parseContentLength(const std::string& raw, size_t headerEnd) {
        std::string head = raw.substr(0, headerEnd);
        size_t pos = 0;
        while (pos < head.size()) {
            size_t lineEnd = head.find("\r\n", pos);
            std::string line = (lineEnd == std::string::npos) ? head.substr(pos) : head.substr(pos, lineEnd - pos);
            size_t colon = line.find(':');
            if (colon != std::string::npos) {
                std::string name = line.substr(0, colon);
                for (char& c : name) {
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                }
                if (name == "content-length") {
                    std::string val = line.substr(colon + 1);
                    size_t start = val.find_first_not_of(" \t");
                    if (start != std::string::npos) {
                        val = val.substr(start);
                        try {
                            long long parsed = std::stoll(val);
                            if (parsed > 0) {
                                return static_cast<size_t>(parsed);
                            }
                        } catch (...) {
                            return 0;
                        }
                    }
                    return 0;
                }
            }
            if (lineEnd == std::string::npos) {
                break;
            }
            pos = lineEnd + 2;
        }
        return 0;
    }

    bool readFullHttpRequest(int clientFd, std::string& outRaw) {
        outRaw.clear();
        char buffer[8192];

        size_t headerEnd = std::string::npos;
        size_t contentLength = 0;
        bool headersParsed = false;

        while (true) {
            if (headersParsed) {
                size_t totalExpected = headerEnd + 4 + contentLength;
                if (outRaw.size() >= totalExpected) {
                    return true;
                }
            }

            ssize_t bytesRead;
            do {
                bytesRead = recv(clientFd, buffer, sizeof(buffer), 0);
            } while (bytesRead < 0 && errno == EINTR);

            if (bytesRead < 0) {
                return false;
            }
            if (bytesRead == 0) {
                return !outRaw.empty();
            }

            outRaw.append(buffer, static_cast<size_t>(bytesRead));

            if (!headersParsed) {
                headerEnd = outRaw.find("\r\n\r\n");
                if (headerEnd != std::string::npos) {
                    headersParsed = true;
                    contentLength = parseContentLength(outRaw, headerEnd);
                }
            }
        }
    }

    void handleClient(int clientFd) {
        std::string raw;
        if (readFullHttpRequest(clientFd, raw) && !raw.empty()) {
            dnd::http::ParsedRequest req = dnd::http::parseRawRequest(raw);
            std::string response = dnd::routes::dispatch(req);

            size_t totalSent = 0;
            while (totalSent < response.size()) {
                ssize_t sent = send(clientFd, response.data() + totalSent, response.size() - totalSent, 0);
                if (sent < 0 && errno == EINTR) {
                    continue;
                }
                if (sent <= 0) {
                    break;
                }
                totalSent += static_cast<size_t>(sent);
            }
        }

        close(clientFd);
    }
}


int main(int argc, char* argv[]){
    std::cout << std::unitbuf;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        std::string password;

        if (arg == "--hash-password") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --hash-password requires a value\n";
                return 1;
            }
            password = argv[++i];
        } else if (arg.rfind("--hash-password=", 0) == 0) {
            password = arg.substr(std::string("--hash-password=").size());
        } else {
            continue;
        }

        if (password.empty()) {
            std::cerr << "Error: password cannot be empty\n";
            return 1;
        }

        std::string hashed = dnd::auth::passwordHash::hashPassword(password);
        if (hashed.empty()) {
            std::cerr << "Error: failed to generate password hash\n";
            return 1;
        }

        std::cout << hashed << "\n";
        return 0;
    }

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