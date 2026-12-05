#include "supabase/supabaseClient.hpp"
#include "config/config.hpp"

#include <cstdio>
#include <iostream>
#include <string>


namespace dnd::supabase {

    namespace {
        std::string shellEscapeSingle(const std::string& input){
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
    }
        
    RestResponse request(const std::string& method, const std::string& restPath, const std::string& jsonBody, const std::string& preferHeader){
        RestResponse res;
        std::string baseUrl = dnd::config::getEnvOrDefault("SUPABASE_URL");
        std::string secretKey = dnd::config::getEnvOrDefault("SUPABASE_SECRET_KEY");

        if (baseUrl.empty() || secretKey.empty()) {
            std::cerr << "[ERR] Missing SUPABASE_URL or SUPABASE_SECRET_KEY\n";
            return res;
        }

        while (!baseUrl.empty() && baseUrl.back() == '/') {
            baseUrl.pop_back();
        }

        std::string fullUrl = baseUrl + restPath;
        std::string cmd = "curl -sS -X " + shellEscapeSingle(method) + " " + shellEscapeSingle(fullUrl) + " " + "-H " + shellEscapeSingle("apikey: " + secretKey) + " " + "-H " + shellEscapeSingle("Authorization: Bearer " + secretKey) + " " + "-H " + shellEscapeSingle("Content-Type: application/json");

        if (!preferHeader.empty()) {
            cmd += " -H " + shellEscapeSingle("Prefer: " + preferHeader);
        }

        if (!jsonBody.empty()) {
            cmd += " -d " + shellEscapeSingle(jsonBody);
        }

        cmd += " -w " + shellEscapeSingle("\n%{http_code}");

        FILE* pipe = popen(cmd.c_str(), "r");
        if (!pipe) {
            std::cerr << "[ERR] popen failed for curl\n";
            return res;
        }

        std::string rawOut;
        char buf[4096];
        while (std::fgets(buf, sizeof(buf), pipe) != nullptr) {
            rawOut += buf;
        }

        int exitCode = pclose(pipe);
        if (exitCode != 0) {
            std::cerr << "[ERR] curl exited with status " << exitCode << "\n";
            return res;
        }

        auto lastNewline = rawOut.rfind('\n');
        if (lastNewline == std::string::npos) {
            res.body = rawOut;
            res.ok = !res.body.empty();
            return res;
        }

        std::string codeStr = rawOut.substr(lastNewline + 1);
        res.body = rawOut.substr(0, lastNewline);

        try {
            res.statusCode = std::stoi(codeStr);
            res.ok = (res.statusCode >= 200 && res.statusCode < 300);
        } catch (...) {
            res.ok = false;
        }
        return res;
    }
    
}