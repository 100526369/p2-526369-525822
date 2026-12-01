#ifndef GRAFO_HPP
#define GRAFO_HPP

#include <string>
#include <unordered_map>
#include <vector>

#include "vuelo.hpp"

namespace airport_search {
// Stores flights for each airport
class FlightGraph {
public:
    // Empty list if the airport is new
    void add_airport(const std::string& code) {
        vuelos_por_origen[code]; 
    }

    // Adds a flight
    void add_flight(const std::string& origin, const Flight& flight) {
        vuelos_por_origen.at(origin).push_back(flight);
    }

        // Returns true if the airport exists in vertices.csv
    bool contains(const std::string& code) const {
        return vuelos_por_origen.find(code) != vuelos_por_origen.end();
    }
    
    // Returns the origin's departure list
    const std::vector<Flight>& departures_from(const std::string& origin) const {
        return vuelos_por_origen.at(origin);
    }

private:
    std::unordered_map<std::string, std::vector<Flight>> vuelos_por_origen;  // Key: origin IATA code Value: all flights departing from the airport
};

} // namespace airport_search

#endif