#ifndef ESTADO_HPP
#define ESTADO_HPP

#include <cctype>
#include <stdexcept>
#include <string>

namespace airport_search {

// An airport identified by its IATA code
struct AirportState {
    std::string aeropuerto;

    explicit AirportState(const std::string& codigo) : aeropuerto(codigo) {
        if (aeropuerto.size() != 3) {
            throw std::invalid_argument(
                "IATA must contain exactly 3 characters"
            );
        }

        // Store all IATA codes in uppercase
        for (char& letra : aeropuerto) {
            letra = static_cast<char>(
                std::toupper(static_cast<unsigned char>(letra))
            );
        }
    }
};

} // namespace airport_search

#endif