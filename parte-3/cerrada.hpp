#ifndef CERRADA_HPP
#define CERRADA_HPP

#include <string>
#include <unordered_set>
#include <cstddef>

namespace airport_search {

class ClosedList {
public:
    // Returns true if the airport is in the closed list
    bool contains(const std::string& airport) const {
        return states_.find(airport) != states_.end();
    }
    // Adds the airport 
    bool insert(const std::string& airport) {
        return states_.insert(airport).second;
    }
    // Returns the number of expanded airports
    std::size_t size() const {
        return states_.size();
    }

private:
    std::unordered_set<std::string> states_;
};

} // namespace airport_search

#endif