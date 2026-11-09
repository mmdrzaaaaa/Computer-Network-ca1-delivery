#include "Room.h"

Room::Room(const std::string& name) : name_(name) {}

std::string Room::get_name() const {
    return name_;
}

void Room::add_member(int client_id) {
    member_ids_.insert(client_id);
}

void Room::remove_member(int client_id) {
    member_ids_.erase(client_id);
}

bool Room::has_member(int client_id) const {
    return member_ids_.find(client_id) != member_ids_.end();
}

const std::set<int>& Room::get_members() const {
    return member_ids_;
}

size_t Room::get_member_count() const {
    return member_ids_.size();
}

uint64_t Room::next_message_id() {
    return ++msg_counter_;
}

uint64_t Room::get_current_message_id() const {
    return msg_counter_;
}

