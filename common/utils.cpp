#include "utils.h"
#include <algorithm>
#include <cctype>
#include <sstream>

ArgParser::ArgParser(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.rfind("--", 0) == 0) {
            std::string key = arg.substr(2);
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                args_[key] = argv[++i];
            } else {
                args_[key] = "true";
            }
        } else if (arg.rfind("-", 0) == 0) {
            std::string key = arg.substr(1);
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                args_[key] = argv[++i];
            } else {
                args_[key] = "true";
            }
        }
    }
}

bool ArgParser::has(const std::string& key) const {
    return args_.find(key) != args_.end();
}

std::string ArgParser::get(const std::string& key, const std::string& default_val) const {
    auto it = args_.find(key);
    if (it != args_.end()) {
        return it->second;
    }
    return default_val;
}

int ArgParser::get_int(const std::string& key, int default_val) const {
    auto it = args_.find(key);
    if (it != args_.end()) {
        try {
            return std::stoi(it->second);
        } catch (...) {
            return default_val;
        }
    }
    return default_val;
}

double ArgParser::get_double(const std::string& key, double default_val) const {
    auto it = args_.find(key);
    if (it != args_.end()) {
        try {
            return std::stod(it->second);
        } catch (...) {
            return default_val;
        }
    }
    return default_val;
}

namespace Utils {

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        start++;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        end--;
    }
    return s.substr(start, end - start);
}

std::string rtrim_crlf(const std::string& s) {
    size_t end = s.size();
    while (end > 0 && (s[end - 1] == '\r' || s[end - 1] == '\n')) {
        end--;
    }
    return s.substr(0, end);
}

std::vector<std::string> split_words(const std::string& s) {
    std::vector<std::string> tokens;
    std::istringstream iss(s);
    std::string word;
    while (iss >> word) {
        tokens.push_back(word);
    }
    return tokens;
}

std::vector<std::string> split(const std::string& s, char delim) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(s);
    while (std::getline(tokenStream, token, delim)) {
        tokens.push_back(token);
    }
    return tokens;
}

std::string to_upper(const std::string& s) {
    std::string res = s;
    std::transform(res.begin(), res.end(), res.begin(), [](unsigned char c) {
        return std::toupper(c);
    });
    return res;
}

std::string to_lower(const std::string& s) {
    std::string res = s;
    std::transform(res.begin(), res.end(), res.begin(), [](unsigned char c) {
        return std::tolower(c);
    });
    return res;
}

bool is_valid_port(const std::string& s, int& out_port) {
    if (s.empty()) return false;
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    try {
        long long val = std::stoll(s);
        if (val >= 1 && val <= 65535) {
            out_port = static_cast<int>(val);
            return true;
        }
    } catch (...) {}
    return false;
}

bool is_valid_loss(const std::string& s, double& out_loss) {
    if (s.empty()) return false;
    try {
        size_t idx = 0;
        double val = std::stod(s, &idx);
        if (idx == s.size() && val >= 0.0 && val <= 1.0) {
            out_loss = val;
            return true;
        }
    } catch (...) {}
    return false;
}

bool is_valid_seq(const std::string& s, uint64_t& out_seq) {
    if (s.empty() || s.size() > 10) return false;
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    try {
        unsigned long long val = std::stoull(s);
        if (val <= 9999999999ULL) {
            out_seq = static_cast<uint64_t>(val);
            return true;
        }
    } catch (...) {}
    return false;
}

bool is_valid_token(const std::string& s) {
    if (s.empty() || s.size() > 64) return false;
    for (char c : s) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 33 || uc > 126) return false;
    }
    return true;
}

bool is_valid_nick(const std::string& s) {
    if (s.empty() || s.size() > 16) return false;
    for (char c : s) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') {
            return false;
        }
    }
    return true;
}

bool is_valid_room(const std::string& s) {
    if (s.size() < 2 || s[0] != '#' || s.size() > 32) return false;
    for (size_t i = 1; i < s.size(); ++i) {
        char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) {
            return false;
        }
    }
    return true;
}

bool is_valid_ftp_filename(const std::string& s) {
    if (s.empty() || s.size() > 64) return false;
    if (s == "." || s == "..") return false;
    for (char c : s) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-' && c != '.') {
            return false;
        }
    }
    return true;
}

bool is_all_ascii(const std::string& s) {
    for (char c : s) {
        if (static_cast<unsigned char>(c) > 127) return false;
    }
    return true;
}

} // namespace Utils

