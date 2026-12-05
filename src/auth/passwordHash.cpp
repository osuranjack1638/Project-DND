// src/auth/passwordHash.cpp
#include "auth/passwordHash.hpp"

#include <openssl/evp.h>
#include <openssl/rand.h>

#include <cstdint>
#include <iomanip>
#include <sstream>
#include <vector>

namespace dnd::auth {

    namespace {
        constexpr size_t kSaltBytes = 16;
        constexpr size_t kKeyBytes = 32;

        std::string toHex(const uint8_t* data, size_t len) {
            std::ostringstream oss;
            oss << std::hex << std::setfill('0');
            for (size_t i = 0; i < len; ++i) {
                oss << std::setw(2) << static_cast<unsigned int>(data[i]);
            }
            return oss.str();
        }

        bool fromHex(const std::string& hex, std::vector<uint8_t>& out) {
            if (hex.size() % 2 != 0 || hex.empty()) {
                return false;
            }
            out.clear();
            out.reserve(hex.size() / 2);
            for (size_t i = 0; i < hex.size(); i += 2) {
                unsigned int byteVal = 0;
                std::istringstream iss(hex.substr(i, 2));
                if (!(iss >> std::hex >> byteVal) || byteVal > 0xFF) {
                    return false;
                }
                out.push_back(static_cast<uint8_t>(byteVal));
            }
            return true;
        }

        bool slowEquals(const std::string& a, const std::string& b) {
            if (a.size() != b.size()) {
                return false;
            }
            unsigned char diff = 0;
            for (size_t i = 0; i < a.size(); ++i) {
                diff |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
            }
            return diff == 0;
        }

        std::string deriveHex(const std::string& password, const uint8_t* salt, size_t saltLen, int iterations) {
            uint8_t derived[kKeyBytes];
            int ok = PKCS5_PBKDF2_HMAC(
                password.c_str(),
                static_cast<int>(password.size()),
                salt,
                static_cast<int>(saltLen),
                iterations,
                EVP_sha256(),
                static_cast<int>(sizeof(derived)),
                derived
            );
            if (ok != 1) {
                return {};
            }
            return toHex(derived, sizeof(derived));
        }

    }

    std::string hashPassword(const std::string& plainPassword, int iterations) {
        if (plainPassword.empty() || iterations <= 0) {
            return {};
        }
        uint8_t salt[kSaltBytes];
        if (RAND_bytes(salt, static_cast<int>(sizeof(salt))) != 1) {
            return {};
        }
        std::string derivedHex = deriveHex(plainPassword, salt, sizeof(salt), iterations);
        if (derivedHex.empty()) {
            return {};
        }
        return "pbkdf2_sha256$" + std::to_string(iterations) + "$" + toHex(salt, sizeof(salt)) + "$" + derivedHex;
    }

    bool verifyPassword(const std::string& plainPassword, const std::string& storedHash) {
        if (plainPassword.empty() || storedHash.empty()) {
            return false;
        }

        size_t p1 = storedHash.find('$');
        if (p1 == std::string::npos || storedHash.substr(0, p1) != "pbkdf2_sha256") {
            return false;
        }
        size_t p2 = storedHash.find('$', p1 + 1);
        size_t p3 = (p2 == std::string::npos) ? std::string::npos : storedHash.find('$', p2 + 1);
        if (p2 == std::string::npos || p3 == std::string::npos) {
            return false;
        }

        int iterations = 0;
        try {
            iterations = std::stoi(storedHash.substr(p1 + 1, p2 - (p1 + 1)));
        } catch (...) {
            return false;
        }
        if (iterations < 10000 || iterations > 5000000) {
            return false;
        }

        std::string saltHex = storedHash.substr(p2 + 1, p3 - (p2 + 1));
        std::string expectedHex = storedHash.substr(p3 + 1);

        std::vector<uint8_t> saltBytes;
        if (!fromHex(saltHex, saltBytes) || saltBytes.empty() || expectedHex.empty()) {
            return false;
        }

        std::string actualHex = deriveHex(plainPassword, saltBytes.data(), saltBytes.size(), iterations);
        if (actualHex.empty()) {
            return false;
        }
        return slowEquals(actualHex, expectedHex);
    }

}