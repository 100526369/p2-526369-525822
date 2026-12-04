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
#include <chrono>
#include <optional>
#include <unordered_set>

#include "abierta.hpp"
#include "cerrada.hpp"
#include "estado.hpp"
#include "grafo.hpp"

namespace airport_search {

constexpr long long segundos_dia = 86400;

// Journey user request
struct BusquedaDeRuta {
    std::string origen;
    std::string destino;
    long long hora_inicio;
    long long holgura;
};

// A flight in the journey with departure and arrival times
struct Tramo {
    std::string origen;
    std::string destino;
    std::string callsign;
    long long salida;
    long long llegada;
};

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

// Converts a flight timestamp to seconds since 1 December 2022 at 00:00 
int segundos_desde_inicio(const std::string& fecha_hora) {
    int dia     = std::stoi(fecha_hora.substr(8, 2));
    int hora    = std::stoi(fecha_hora.substr(11, 2));
    int minuto  = std::stoi(fecha_hora.substr(14, 2));
    int segundo = std::stoi(fecha_hora.substr(17, 2));
    int dias_completos = dia - 1;
    int segundos_del_dia = hora * 3600 + minuto * 60 + segundo;
    return dias_completos * 86400 + segundos_del_dia;
}

// Reads all airports from vertices.csv and adds them to the graph
void cargar_aeropuertos(FlightGraph& grafo, const std::string& nombre_fichero) {
    std::ifstream fichero(nombre_fichero);
    if (!fichero) {
        throw std::runtime_error("Could not open the file");
    }

    std::string fila;
    std::getline(fichero, fila);  // Skip the header of the csv

    while (std::getline(fichero, fila)) {
        if (!fila.empty()) {
            const auto columnas = split_csv(fila);
            grafo.add_airport(columnas.at(0));
        }
    }
}

// Reads one flight from a CSV row and adds it to the graph
void agregar_vuelo_desde_fila(FlightGraph& grafo, const std::string& fila) {
    const auto columnas = split_csv(fila);

    if (columnas.size() < 14) {
        throw std::runtime_error("Missing columns in edges.csv.");
    }
    // Create a flight and store its information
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

    if (h < 0 || h > 23 || m < 0 || m > 59) {
        throw std::runtime_error("Hour out of range");
    }
    return h * 3600 + m * 60;
}

// Reads the origin, destination, start time and holgura that the user request
BusquedaDeRuta leer_busqueda(const std::string& nombre_fichero) {
    std::ifstream fichero(nombre_fichero);
    if (!fichero) {
        throw std::runtime_error("Could not open the file");
    }

    BusquedaDeRuta busqueda;
    std::string hora;
    int holgura_minutos;

    if (!(fichero >> busqueda.origen >> busqueda.destino >> hora >> holgura_minutos)) {
        throw std::runtime_error("Origin, destination, HH:MM and slack");
    }

    if (holgura_minutos < 0) {
        throw std::runtime_error("The slack cannot be negative.");
    }
    // IATA codes 
    busqueda.origen = AirportState{busqueda.origen}.get_IATA();
    busqueda.destino = AirportState{busqueda.destino}.get_IATA();

    // Convert the start time and slack to seconds
    busqueda.hora_inicio = leer_hora_inicio(hora);
    busqueda.holgura = 60LL * holgura_minutos;
    return busqueda;
}

// Finds the first daily departure
long long siguiente_salida(const Flight& vuelo, long long disponible) {
    // Integer division gives the day number; multiplication gives its midnight.
    const long long inicio_del_dia =
        (disponible / segundos_dia) * segundos_dia;

    long long salida = inicio_del_dia + vuelo.departure_seconds;

    // An exact match is feasible. A missed departure repeats the next day.
    if (salida < disponible) {
        salida += segundos_dia;
    }

    return salida;
}

// Returns the next available flights from the current airport
std::vector<Tramo> sucesores(const SearchNode& actual, const FlightGraph& grafo, long long holgura) {
    // Time at which we arrive at the current airport
    long long llegada_actual = actual.get_llegada();
    // The initial node has no incoming flight. Only connections require slack
    if (actual.get_parent() != nullptr) {
        llegada_actual += holgura;
    }

    const auto& origen = actual.get_IATA();
    std::vector<Tramo> tramos;
    for (const Flight& vuelo : grafo.departures_from(origen)) {
        const long long salida = siguiente_salida(vuelo, llegada_actual);
        const long long duracion = vuelo.arrival_seconds - vuelo.departure_seconds;
        tramos.push_back({origen, vuelo.destination, vuelo.callsign, salida, salida + duracion});
    }
    return tramos;
}

// Reconstructs the journey from the destination to the origin
std::vector<Tramo> reconstruir_itinerario(OpenList::NodePtr nodo) {
    std::vector<Tramo> itinerario;
    while (auto padre = nodo->get_parent()) {
        itinerario.push_back({padre->get_IATA(), nodo->get_IATA(), nodo->get_callsign(), nodo->get_salida(), nodo->get_llegada()});
        nodo = padre;
    }
    std::reverse(itinerario.begin(), itinerario.end());
    return itinerario;
}

struct Estadisticas {
    long long expandidos = 0;
    long long generados = 0;
};

// Brute-force (uninformed) search: Dijkstra / uniform-cost search
// Priority f(n) = g(n), so no heuristic is used (h = 0 for every node)
std::vector<Tramo> dijkstra(
    const FlightGraph& grafo, const BusquedaDeRuta& busqueda, Estadisticas* stats = nullptr
) { // Check that the origin and destionations airports exist
    if (!grafo.contains(busqueda.origen)) {
        throw std::runtime_error("Unknown origin airport: " + busqueda.origen);
    }
    if (!grafo.contains(busqueda.destino)) {
        throw std::runtime_error(
            "Unknown destination airport: " + busqueda.destino
        );
    }

    OpenList abierta; // Nodes still need to be explored
    ClosedList cerrada; // Nodes explored
    // Earliest arrival discovered so far at each airport
    std::unordered_map<std::string, long long> mejor_llegada;
    // Create the destination state
    const AirportState destino{busqueda.destino};
    // Add the initial airport to the open list
    abierta.push(std::make_shared<SearchNode>(
        AirportState{busqueda.origen}, busqueda.hora_inicio, nullptr, "", busqueda.hora_inicio
    ));
    // Store the initial time at the origin airport
    mejor_llegada[busqueda.origen] = busqueda.hora_inicio;

    while (!abierta.empty()) {
        // Get the node with the earliest arrival time
        const auto actual = abierta.pop();

        // If we are at the destination we return the journey
        if (actual->goal(destino)) {
            return reconstruir_itinerario(actual);
        }

        // Get the airport of the current node
        const auto& aeropuerto = actual->get_IATA();
        // Skip the airport if it has already been explored
        if (cerrada.contains(aeropuerto)) {
            continue;
        }
        cerrada.insert(aeropuerto); // The airport is explored

        // Explore all possible flights from the current airport
        const auto tramos = sucesores(*actual, grafo, busqueda.holgura);

        if (stats != nullptr) {
            ++stats->expandidos;
            stats->generados += tramos.size();
        }

        for (const Tramo& tramo : tramos) {
            /// Check if we already know an arrival time for this airport
            const auto anterior = mejor_llegada.find(tramo.destino);
            // Ignore if does not improve the arrival time
            if (anterior != mejor_llegada.end() && tramo.llegada >= anterior->second) {
                continue;
            }
            // Update the best arrival time
            mejor_llegada[tramo.destino] = tramo.llegada;
            // Create the new node and add it to the open list
            abierta.push(std::make_shared<SearchNode>(
                AirportState{tramo.destino}, tramo.llegada, actual, tramo.callsign, tramo.salida
            ));
        }
    }

    throw std::runtime_error("No route between the requested airports");
}

    using Reloj = std::chrono::steady_clock;

struct LimiteDeTiempo {};

// DFS with backtracking implementation for the performance
void dfs_backtracking(
    const FlightGraph& grafo,
    const BusquedaDeRuta& busqueda,
    const OpenList::NodePtr& actual,
    std::unordered_set<std::string>& en_ruta,
    OpenList::NodePtr& mejor_destino,
    Estadisticas& stats,
    Reloj::time_point limite
) {
    if (Reloj::now() >= limite) {
        throw LimiteDeTiempo{};
    }

    // This route can no longer improve the best arrival found by DFS.
    if (mejor_destino &&
        actual->get_llegada() >= mejor_destino->get_llegada()) {
        return;
    }

    if (actual->get_IATA() == busqueda.destino) {
        mejor_destino = actual;
        return;
    }

    const auto tramos = sucesores(*actual, grafo, busqueda.holgura);
    ++stats.expandidos;
    stats.generados += tramos.size();

    for (const Tramo& tramo : tramos) {
        // Skip airports already visited on this particular route.
        if (en_ruta.count(tramo.destino) > 0) {
            continue;
        }

        auto hijo = std::make_shared<SearchNode>(
            AirportState{tramo.destino}, tramo.llegada, actual,
            tramo.callsign, tramo.salida
        );

        en_ruta.insert(tramo.destino);
        dfs_backtracking(
            grafo, busqueda, hijo, en_ruta, mejor_destino, stats, limite
        );
        en_ruta.erase(tramo.destino);  // Backtrack before trying the next flight.
    }
}

    // Display the time as HH:MM
    std::string formato_hora(long long segundos) {
        const long long segundos_del_dia = segundos % segundos_dia;
        const long long horas = segundos_del_dia / 3600;
        const long long minutos = (segundos_del_dia % 3600) / 60;

        std::ostringstream texto;
        texto << std::setfill('0') << std::setw(2) << horas << ':' << std::setw(2) << minutos;
        return texto.str();
    }

// Write each line in the same format in the file and terminal
void escribir_itinerario(std::ostream& salida, const std::vector<Tramo>& itinerario) {
    for (const Tramo& tramo : itinerario) {
        salida << tramo.origen << " - " << tramo.destino << ' '<< tramo.callsign << ' ' << formato_hora(tramo.salida) << " - "<< formato_hora(tramo.llegada) << '\n';
    }
}

} // namespace airport_search

int main(int argc, char* argv[]) {
    using namespace airport_search;

    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] 
                  << " <input_file> <output_file>\n";
        return 1;
    }

    try {
        const BusquedaDeRuta busqueda = leer_busqueda(argv[1]);

        // Register the airports
        FlightGraph grafo;
        cargar_aeropuertos(grafo, "vertices.csv");
        cargar_vuelos(grafo, "edges.csv");

        // Find the optimal itinerary using Dijkstra's algorithm
        const auto itinerario = dijkstra(grafo, busqueda);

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
