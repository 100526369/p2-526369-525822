#ifndef ABIERTA_HPP
#define ABIERTA_HPP

#include <memory>
#include <queue>
#include <string>
#include <vector>
#include <utility>

#include "estado.hpp"

namespace airport_search {

// A search node represents one way of reaching the airport
class SearchNode : public AirportState {
    // Arrival time in seconds.
    long long llegada_;
    // Previous node in the itinerary
    std::shared_ptr<const SearchNode> parent_;
    // Flight used to reach this airport
    std::string callsign_;
    // Departure time
    long long salida_;

public:
    // Constructor
    SearchNode(const AirportState& state, long long arrival_time, std::shared_ptr<const SearchNode> parent_node, const std::string& flight_callsign, long long departure_time)
        : AirportState(state), llegada_(arrival_time), parent_(std::move(parent_node)), callsign_(flight_callsign), salida_(departure_time) {}

    // Getters
    long long get_llegada() const {
        return llegada_;
    }
    std::shared_ptr<const SearchNode> get_parent() const {
        return parent_;
    }
    const std::string& get_callsign() const {
        return callsign_;
    }
    long long get_salida() const {
        return salida_;
    }
};

// OpenList stores the nodes that are still waiting to be explored
class OpenList {
public:
    using NodePtr = std::shared_ptr<const SearchNode>;

    // Returns true if there are no nodes left to explore
    bool empty() const {
        return nodes_.empty();
    }

    // Adds a new node to the open list
    void push(NodePtr nodo) {
        nodes_.push(nodo);
    }

    // Removes and returns the node with the earliest arrival time
    NodePtr pop() {
        NodePtr primero = nodes_.top();
        nodes_.pop();
        return primero;
    }

private:
    struct CompararLlegada {
        bool operator()(const NodePtr& a, const NodePtr& b) const {
            return a->get_llegada() > b->get_llegada(); // A later arrival has lower priority
        }
    };
    std::priority_queue<NodePtr, std::vector<NodePtr>, CompararLlegada> nodes_;
};

} // namespace airport_search

#endif
