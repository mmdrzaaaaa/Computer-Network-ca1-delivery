#ifndef ROOM_H
#define ROOM_H

#include <string>
#include <set>
#include <cstdint>

class Room {
public:
    explicit Room(const std::string& name = "");

    std::string get_name() const;
    void add_member(int client_id);
    void remove_member(int client_id);
    bool has_member(int client_id) const;
    const std::set<int>& get_members() const;
    size_t get_member_count() const;

    uint64_t next_message_id();
    uint64_t get_current_message_id() const;

private:
    std::string name_;
    uint64_t msg_counter_ = 0;
    std::set<int> member_ids_;
};

#endif // ROOM_H

