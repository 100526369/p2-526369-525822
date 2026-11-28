#ifndef ABIERTA_HPP
#define ABIERTA_HPP

#include <memory>
#include <queue>
#include <string>
#include <vector>

#include "estado.hpp"

namespace airport_search {

// A search node represents one way of reaching an airport
struct SearchNode {
    AirportState state;
    long long llegada;
    std::shared_ptr<const SearchNode> parent;
    std::string callsign;
    long long salida;
};

// OpenList stores the nodes that are still waiting to be explored
class OpenList {
public:
    // Shared pointer
    using NodePtr = std::shared_ptr<const SearchNode>;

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
    // For compare de arrival
    struct CompararLlegada {
        bool operator()(const NodePtr& a, const NodePtr& b) const {
            return (*a).llegada > (*b).llegada; // A later arrival has lower priority
        }
    };

    std::priority_queue<NodePtr, std::vector<NodePtr>, CompararLlegada> nodes_;
};

} // namespace airport_search

#endif