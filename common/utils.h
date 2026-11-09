#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <vector>
#include <map>
#include <cstdint>

class ArgParser {
public:
    ArgParser(int argc, char* argv[]);
    bool has(const std::string& key) const;
    std::string get(const std::string& key, const std::string& default_val = "") const;
    int get_int(const std::string& key, int default_val = 0) const;
    double get_double(const std::string& key, double default_val = 0.0) const;

private:
    std::map<std::string, std::string> args_;
};

namespace Utils {
    std::string trim(const std::string& s);
    std::string rtrim_crlf(const std::string& s);
    std::vector<std::string> split_words(const std::string& s);
    std::vector<std::string> split(const std::string& s, char delim);
    std::string to_upper(const std::string& s);
    std::string to_lower(const std::string& s);

    bool is_valid_port(const std::string& s, int& out_port);
    bool is_valid_loss(const std::string& s, double& out_loss);
    bool is_valid_seq(const std::string& s, uint64_t& out_seq);
    bool is_valid_token(const std::string& s); // 1 to 64 printable ASCII (33 to 126)
    bool is_valid_nick(const std::string& s);  // 1 to 16 chars from [a-zA-Z0-9_]
    bool is_valid_room(const std::string& s);  // starts with # followed by 1 to 31 chars [a-z0-9_-]
    bool is_valid_ftp_filename(const std::string& s); // 1 to 64 chars from [a-zA-Z0-9_.-], no path / ..

    bool is_all_ascii(const std::string& s);
}

#endif // UTILS_H

