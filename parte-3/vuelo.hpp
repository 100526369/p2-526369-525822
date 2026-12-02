#ifndef VUELO_HPP
#define VUELO_HPP

#include <string>

namespace airport_search {
// One flight 
class Flight { public: 
    std::string destination; // Where is the flight going
    std::string callsign; // Flight identifier
    int departure_seconds; // Takeoff 
    int arrival_seconds; // Landing
};

} // namespace airport_search

#endif