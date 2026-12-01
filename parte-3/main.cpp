#include <algorithm>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include <cctype>

#include "abierta.hpp"
#include "cerrada.hpp"
#include "estado.hpp"
#include "grafo.hpp"

namespace airport_search {

constexpr long long segundos_dia = 86400;

struct Consulta {
    std::string origen;
    std::string destino;
    long long hora_inicio;
    long long holgura;
};

struct Tramo {
    std::string origen;
    std::string destino;
    std::string callsign;
    long long salida;
    long long llegada;
};

// Returns a copy of the text with every letter in uppercase
std::string a_mayusculas(std::string texto) {
    for (char& letra : texto) {
        letra = static_cast<char>(
            std::toupper(static_cast<unsigned char>(letra))
        );
    }
    return texto;
}

// Splits a CSV line, taking quoted fields into account
std::vector<std::string> split_csv(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool inside_quotes = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];

        if (c == '"') {
            if (inside_quotes && i + 1 < line.size() && line[i + 1] == '"') {
                field += '"';
                ++i;
            } else {
                inside_quotes = !inside_quotes;
            }
        } else if (c == ',' && !inside_quotes) {
            fields.push_back(field);
            field.clear();
        } else {
            field += c;
        }
    }

    if (inside_quotes) {
        throw std::runtime_error("Unclosed quotation marks in CSV");
    }

    fields.push_back(field);
    return fields;
}

// Converts a flight timestamp to seconds since 1 December 2022 at 00:00 UTC
int segundos_desde_inicio(const std::string& fecha_hora) {
    int dia     = std::stoi(fecha_hora.substr(8, 2));
    int hora    = std::stoi(fecha_hora.substr(11, 2));
    int minuto  = std::stoi(fecha_hora.substr(14, 2));
    int segundo = std::stoi(fecha_hora.substr(17, 2));

    int dias_completos = dia - 1;
    int segundos_del_dia = hora * 3600 + minuto * 60 + segundo;

    return dias_completos * 86400 + segundos_del_dia;
}

// Creates an empty departure list for each airport in vertices.csv
void cargar_aeropuertos(FlightGraph& grafo, const std::string& nombre_fichero) {
    std::ifstream fichero(nombre_fichero);
    if (!fichero) {
        throw std::runtime_error("Could not open the file");
    }

    std::string fila;
    std::getline(fichero, fila);  // Header vertices.csv

    while (std::getline(fichero, fila)) {
        if (!fila.empty()) {
            const auto columnas = split_csv(fila);
            grafo.add_airport(columnas.at(0));
        }
    }
}

// Reads one flight from edges.csv and adds it to its origin departure list
void agregar_vuelo_desde_fila(FlightGraph& grafo, const std::string& fila) {
    const auto columnas = split_csv(fila);

    if (columnas.size() < 14) {
        throw std::runtime_error("Missing columns in edges.csv.");
    }

    Flight vuelo;
    vuelo.destination = columnas[1];
    vuelo.departure_seconds = segundos_desde_inicio(columnas[3]);
    vuelo.arrival_seconds = segundos_desde_inicio(columnas[4]);
    vuelo.callsign = columnas[13];

    grafo.add_flight(columnas[0], vuelo);
}

// Loads each flight separately
void cargar_vuelos(FlightGraph& grafo, const std::string& nombre_fichero) {
    std::ifstream fichero(nombre_fichero);
    if (!fichero) {
        throw std::runtime_error("Could not open the file");
    }

    std::string fila;
    std::getline(fichero, fila);  // Header edges.csv

    while (std::getline(fichero, fila)) {
        if (!fila.empty()) {
            agregar_vuelo_desde_fila(grafo, fila);
        }
    }
}

// Converts the requested start time from HH:MM to seconds
long long leer_hora_inicio(const std::string& hora) {
    if (hora.size() != 5 || hora[2] != ':') {
        throw std::runtime_error("Format: HH:MM.");
    }

    const std::string horas = hora.substr(0, 2);
    const std::string minutos = hora.substr(3, 2);

    const int h = std::stoi(horas);
    const int m = std::stoi(minutos);

    if (h > 23 || m > 59) {
        throw std::runtime_error("Hour out of range");
    }

    return h * 3600 + m * 60;
}

// Reads the origin, destination, start time and holgura
Consulta leer_consulta(const std::string& nombre_fichero) {
    std::ifstream fichero(nombre_fichero);
    if (!fichero) {
        throw std::runtime_error("Could not open the file");
    }

    Consulta consulta;
    std::string hora;
    int holgura_minutos;

    if (!(fichero >> consulta.origen >> consulta.destino >> hora >> holgura_minutos)) {
        throw std::runtime_error("Origin, destination, HH:MM and slack");
    }

    if (holgura_minutos < 0) {
        throw std::runtime_error("The slack cannot be negative.");
    }
    // IATA codes are case-insensitive for the user
    consulta.origen = a_mayusculas(consulta.origen);
    consulta.destino = a_mayusculas(consulta.destino);

    consulta.hora_inicio = leer_hora_inicio(hora);
    consulta.holgura = 60LL * holgura_minutos;
    return consulta;
}

// Finds the first daily departure
long long siguiente_salida(const Flight& vuelo, long long disponible) {
    const long long inicio_del_dia =
        (disponible / segundos_dia) * segundos_dia;

    long long salida = inicio_del_dia + vuelo.departure_seconds;

    if (salida < disponible) {
        salida += segundos_dia;
    }

    return salida;
}

// Finds the first daily departure 
std::vector<Tramo> buscar_itinerario(
    const FlightGraph& grafo, const Consulta& consulta
) {
    if (!grafo.contains(consulta.origen)) {
        throw std::runtime_error("Unknown origin airport: " + consulta.origen);
    }
    if (!grafo.contains(consulta.destino)) {
        throw std::runtime_error(
            "Unknown destination airport: " + consulta.destino
        );
    }

    OpenList abierta;
    ClosedList cerrada;
    std::unordered_map<std::string, long long> mejor_llegada;

    // Save the current node as the parent so the route can be rebuilt
    SearchNode inicial{
        AirportState{consulta.origen},
        consulta.hora_inicio,
        nullptr,
        "",
        consulta.hora_inicio
    };

    abierta.push(std::make_shared<SearchNode>(inicial));
    mejor_llegada[consulta.origen] = consulta.hora_inicio;

    while (!abierta.empty()) {
        const auto actual = abierta.pop();
        const std::string& aeropuerto = actual->state.aeropuerto;

        if (cerrada.contains(aeropuerto)) {
            continue;
        }
        cerrada.insert(aeropuerto);
        // If origin == destination the itinerary is empty: zero flights are
        // needed, so nothing is written (the output file is created empty).
        if (aeropuerto == consulta.destino) {
            std::vector<Tramo> itinerario;

            for (auto nodo = actual; nodo->parent; nodo = nodo->parent) {
                itinerario.push_back({
                    nodo->parent->state.aeropuerto,
                    nodo->state.aeropuerto,
                    nodo->callsign,
                    nodo->salida,
                    nodo->llegada
                });
            }

            std::reverse(itinerario.begin(), itinerario.end());
            return itinerario;
        }

        long long disponible = actual->llegada;
        if (actual->parent) {
            disponible += consulta.holgura;
        }

        for (const Flight& vuelo : grafo.departures_from(aeropuerto)) {
            const long long salida = siguiente_salida(vuelo, disponible);
            const long long duracion =
                vuelo.arrival_seconds - vuelo.departure_seconds;
            const long long llegada = salida + duracion;

            const auto anterior = mejor_llegada.find(vuelo.destination);
            if (anterior != mejor_llegada.end() && llegada >= anterior->second) {
                continue;
            }

            mejor_llegada[vuelo.destination] = llegada;

            SearchNode hijo{
                AirportState{vuelo.destination},
                llegada,
                actual,
                vuelo.callsign,
                salida
            };
            abierta.push(std::make_shared<SearchNode>(hijo));
        }
    }

    throw std::runtime_error("This airports has not a route");
}


std::string formato_hora(long long segundos) {
    const long long segundos_del_dia = segundos % segundos_dia;
    const long long horas = segundos_del_dia / 3600;
    const long long minutos = (segundos_del_dia % 3600) / 60;

    std::ostringstream texto;
    texto << std::setfill('0') << std::setw(2) << horas
          << ':' << std::setw(2) << minutos;
    return texto.str();
}

void escribir_itinerario(std::ostream& salida, const std::vector<Tramo>& itinerario) {
    for (const Tramo& tramo : itinerario) {
        salida << tramo.origen << " - " << tramo.destino << ' '
               << tramo.callsign << ' '
               << formato_hora(tramo.salida) << " - "
               << formato_hora(tramo.llegada) << '\n';
    }
}

} // namespace airport_search

int main(int argc, char* argv[]) {
    using namespace airport_search;

    if (argc != 3) {
        std::cerr << "Uso: " << argv[0] << " fichero-entrada fichero-salida\n";
        return 1;
    }

    try {
        const Consulta consulta = leer_consulta(argv[1]);

        // Register the airports before adding flights to their departure lists
        FlightGraph grafo;
        cargar_aeropuertos(grafo, "vertices.csv");
        cargar_vuelos(grafo, "edges.csv");

        const auto itinerario = buscar_itinerario(grafo, consulta);

        std::ofstream salida(argv[2]);
        if (!salida) {
            throw std::runtime_error("Could not open the file");
        }

        // Write the same itinerary to the output file and standard output
        escribir_itinerario(salida, itinerario);
        escribir_itinerario(std::cout, itinerario);
        return 0;

    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}