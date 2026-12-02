#ifndef ESTADO_HPP
#define ESTADO_HPP

#include <cctype>
#include <stdexcept>
#include <string>


namespace airport_search {

// An airport identified by its IATA code
class AirportState {
public:
    // 
    explicit AirportState(const std::string& codigo) : IATA_(codigo) {
        if (IATA_.size() != 3) {
            throw std::invalid_argument(
                "IATA must contain exactly 3 characters"
            );
        }

        // IATA must be in uppercase
        for (char& letra : IATA_) {
            letra = static_cast<char>(
                std::toupper(static_cast<unsigned char>(letra))
            );
        }
    }

    // Return IATA
    const std::string& get_IATA() const {
        return IATA_;
    }
    // True if two states are the same airport
    bool operator==(const AirportState& other) const {
        return IATA_ == other.IATA_;
    }
    // True if two states are different airports
    bool operator!=(const AirportState& other) const {
        return IATA_ != other.IATA_;
    }
    // Goal is reached when the current airport is the destination
    bool goal(const AirportState& destination) const {
        return *this == destination;
    }

private:
    std::string IATA_;
};

} // namespace airport_search

#endif
