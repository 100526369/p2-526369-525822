#ifndef VUELO_HPP
#define VUELO_HPP

#include <string>

namespace airport_search {
// One scheduled flight 
struct Flight {
    std::string destination;
    std::string callsign;
    int departure_seconds;
    int arrival_seconds;
};

} // namespace airport_search

#endif