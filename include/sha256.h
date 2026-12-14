#pragma once

#include <string>

// Чистый C++: SHA-256 в виде 64 строчных шестнадцатеричных знаков.
std::string sha256(const std::string &text);
std::string generateSalt(int length);
std::string makePasswordHash(const std::string &password, const std::string &salt, const std::string &pepper);
bool checkPassword(const std::string &enteredPassword, const std::string &salt,
                   const std::string &storedHash, const std::string &pepper);
