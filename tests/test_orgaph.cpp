#include <algorithm>
#include <catch2/catch_all.hpp>
#include <catch2/catch_test_macros.hpp>
#include <random>
#include <set>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

#include "tools/ograph.hpp"

namespace {

using graph_t = ograph::ograph_t<int, std::string>;
using node_iter = graph_t::node_iterator;
using edge_iter = graph_t::edge_iterator;

// Visitor that collects data of every edge which discovers a new node in
// the given traversal direction. Reproduces the "!is_visited" filter used
// by the other graph's test suite.
template <class Direction>
struct discovering_edge_collector {
    std::vector<std::string> *edges;
    std::unordered_set<const void *> *visited;

    ograph::ControlStatus visit_edge(edge_iter e) {
        node_iter next;
        if constexpr (std::is_same_v<Direction, ograph::Forward>) {
            next = e->end();
        } else {
            next = e->start();
        }
        if (visited->insert(static_cast<const void *>(&*next)).second) {
            edges->push_back(e->data());
        }
        return ograph::ControlStatus::Continue;
    }
};

template <class Strategy, class Direction>
std::vector<std::string> traverse(graph_t &g, node_iter start) {
    std::vector<std::string> result;
    std::unordered_set<const void *> visited;
    visited.insert(static_cast<const void *>(&*start));
    discovering_edge_collector<Direction> visitor{&result, &visited};
    g.template traverse<Strategy, Direction>(start, visitor);
    std::sort(result.begin(), result.end());
    return result;
}

} // namespace

TEST_CASE("graph node insertion", "[graph]") {
    graph_t g;
    auto n1 = g.add_node(10);
    auto n2 = g.add_node(20);
    REQUIRE(n1->data() == 10);
    REQUIRE(n2->data() == 20);

    // Without edges nothing is traversed
    REQUIRE(traverse<ograph::DFS, ograph::Forward>(g, n1).empty());
    REQUIRE(traverse<ograph::DFS, ograph::Forward>(g, n2).empty());

    g.validate();
}

TEST_CASE("graph with void types works", "[graph]") {
    ograph::ograph_t<void, void> g;
    auto a = g.add_node();
    auto b = g.add_node();
    auto e = g.add_edge(a, b);

    REQUIRE(e->start() == a);
    REQUIRE(e->end() == b);

    g.validate();
}

TEST_CASE("graph edge insertion", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto e = g.add_edge(a, b, "ab");

    REQUIRE(e->start() == a);
    REQUIRE(e->end() == b);
    REQUIRE(e->data() == "ab");

    // Inspection from a discovers b along ab
    REQUIRE(
        traverse<ograph::DFS, ograph::Forward>(g, a)
        == std::vector<std::string>{"ab"}
    );
    // Inspection from b does not discover a because ab is a backward edge
    REQUIRE(traverse<ograph::DFS, ograph::Forward>(g, b).empty());

    g.validate();
}

TEST_CASE("graph allows parallel edges", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto e1 = g.add_edge(a, b, "first");
    auto e2 = g.add_edge(a, b, "second");

    REQUIRE(e1 != e2);
    REQUIRE(e1->data() == "first");
    REQUIRE(e2->data() == "second");

    g.validate();
}

TEST_CASE("graph opposite edges coexist", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto eab = g.add_edge(a, b, "ab");
    auto eba = g.add_edge(b, a, "ba");
    REQUIRE(eab != eba);

    REQUIRE(
        traverse<ograph::DFS, ograph::Forward>(g, a)
        == std::vector<std::string>{"ab"}
    );
    REQUIRE(
        traverse<ograph::DFS, ograph::Forward>(g, b)
        == std::vector<std::string>{"ba"}
    );

    g.validate();
}

TEST_CASE("graph edge removal", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto e = g.add_edge(a, b, "ab");

    REQUIRE(
        traverse<ograph::DFS, ograph::Forward>(g, a)
        == std::vector<std::string>{"ab"}
    );

    g.erase(e);

    REQUIRE(traverse<ograph::DFS, ograph::Forward>(g, a).empty());
    REQUIRE(traverse<ograph::DFS, ograph::Forward>(g, b).empty());

    g.validate();
}

TEST_CASE("graph node removal removes incident edges", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto c = g.add_node(3);
    g.add_edge(a, b, "ab");
    g.add_edge(a, c, "ac");
    g.add_edge(b, c, "bc");

    g.erase(a);

    // From b we can still reach c along bc, but ab and ac are gone
    REQUIRE(
        traverse<ograph::DFS, ograph::Forward>(g, b)
        == std::vector<std::string>{"bc"}
    );

    // a no longer exists in graph
    std::vector<int> remaining;
    for (auto &n : g) remaining.push_back(n.data());
    REQUIRE(remaining == std::vector<int>{2, 3});

    g.validate();
}

TEST_CASE("graph edge retargeting", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto c = g.add_node(3);
    auto e = g.add_edge(a, b, "ab");

    g.set_end(e, c);

    REQUIRE(e->start() == a);
    REQUIRE(e->end() == c);

    // Traversal from a still uses the same edge, now pointing at c
    REQUIRE(
        traverse<ograph::DFS, ograph::Forward>(g, a)
        == std::vector<std::string>{"ab"}
    );

    g.validate();
}

TEST_CASE("graph edge resourcing", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto c = g.add_node(3);
    auto e = g.add_edge(a, b, "ab");

    g.set_start(e, c);

    REQUIRE(e->start() == c);
    REQUIRE(e->end() == b);

    REQUIRE(
        traverse<ograph::DFS, ograph::Forward>(g, c)
        == std::vector<std::string>{"ab"}
    );
    REQUIRE(traverse<ograph::DFS, ograph::Forward>(g, a).empty());

    g.validate();
}

TEST_CASE("graph iterators survive mass insertions and removals", "[graph]") {
    struct tracked_node {
        node_iter it;
        int value;
    };

    struct tracked_edge {
        edge_iter it;
        std::string value;
    };

    // Fixed seed keeps the test reproducible
    std::mt19937 rng(12345);

    constexpr size_t total_nodes = 2000;
    constexpr size_t total_edges = 10000;
    constexpr size_t extra_nodes = 1000;
    constexpr size_t extra_edges = 5000;

    graph_t g;

    // insert tracked nodes and remove a random half
    std::vector<tracked_node> nodes;
    nodes.reserve(total_nodes);
    for (size_t i = 0; i < total_nodes; ++i) {
        int v = static_cast<int>(i);
        nodes.push_back({g.add_node(v), v});
    }

    g.validate();
    for (auto &n : nodes) REQUIRE(n.it->data() == n.value);

    std::shuffle(nodes.begin(), nodes.end(), rng);
    for (size_t i = 0; i < total_nodes / 2; ++i) { g.erase(nodes[i].it); }
    nodes.erase(nodes.begin(), nodes.begin() + total_nodes / 2);

    g.validate();
    for (auto &n : nodes) REQUIRE(n.it->data() == n.value);

    // insert tracked edges and remove a random half
    std::set<std::pair<int, int>> used_pairs;
    std::vector<tracked_edge> edges;
    edges.reserve(total_edges);
    std::uniform_int_distribution<size_t> node_dist(0, nodes.size() - 1);
    while (edges.size() < total_edges) {
        size_t si = node_dist(rng);
        size_t ti = node_dist(rng);
        if (si == ti) continue;
        int sv = nodes[si].value;
        int tv = nodes[ti].value;
        if (!used_pairs.insert({sv, tv}).second) continue;
        std::string data = "e" + std::to_string(edges.size());
        edge_iter e = g.add_edge(nodes[si].it, nodes[ti].it, data);
        edges.push_back({e, std::move(data)});
    }

    g.validate();
    for (auto &e : edges) REQUIRE(e.it->data() == e.value);

    std::shuffle(edges.begin(), edges.end(), rng);
    for (size_t i = 0; i < total_edges / 2; ++i) { g.erase(edges[i].it); }
    edges.erase(edges.begin(), edges.begin() + total_edges / 2);

    g.validate();
    for (auto &n : nodes) REQUIRE(n.it->data() == n.value);
    for (auto &e : edges) REQUIRE(e.it->data() == e.value);

    // insert untracked nodes and edges around the tracked ones
    std::vector<node_iter> pool;
    pool.reserve(nodes.size() + extra_nodes);
    for (auto &n : nodes) pool.push_back(n.it);
    for (size_t i = 0; i < extra_nodes; ++i) {
        pool.push_back(g.add_node(static_cast<int>(1000000 + i)));
    }

    // rebuild used pairs
    used_pairs.clear();
    for (auto &e : edges) {
        used_pairs.insert({e.it->start()->data(), e.it->end()->data()});
    }

    std::uniform_int_distribution<size_t> pool_dist(0, pool.size() - 1);
    size_t created = 0;
    while (created < extra_edges) {
        size_t si = pool_dist(rng);
        size_t ti = pool_dist(rng);
        if (si == ti) continue;
        int sv = pool[si]->data();
        int tv = pool[ti]->data();
        if (!used_pairs.insert({sv, tv}).second) continue;
        g.add_edge(pool[si], pool[ti], "extra");
        ++created;
    }

    g.validate();

    // Everything tracked from earlier stages must be valid
    for (auto &n : nodes) REQUIRE(n.it->data() == n.value);
    for (auto &e : edges) REQUIRE(e.it->data() == e.value);
}

TEST_CASE("graph node removal cleans up incoming edges", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto c = g.add_node(3);
    g.add_edge(a, b, "ab");
    g.add_edge(c, b, "cb");

    // b has only incoming edges: erase_edges<In> must walk its body
    g.erase(b);

    REQUIRE(traverse<ograph::DFS, ograph::Forward>(g, a).empty());
    REQUIRE(traverse<ograph::DFS, ograph::Forward>(g, c).empty());

    std::vector<int> remaining;
    for (auto &n : g) remaining.push_back(n.data());
    REQUIRE(remaining == std::vector<int>{1, 3});

    g.validate();
}

TEST_CASE("graph set_start is idempotent", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto e = g.add_edge(a, b, "ab");

    g.set_start(e, a);  // same as current source -> early return

    REQUIRE(e->start() == a);
    REQUIRE(e->end() == b);
    g.validate();
}

TEST_CASE("graph set_end is idempotent", "[graph]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto e = g.add_edge(a, b, "ab");

    g.set_end(e, b);  // same as current target -> early return

    REQUIRE(e->start() == a);
    REQUIRE(e->end() == b);
    g.validate();
}

TEST_CASE("visit_nodes and visit_edges iterate data", "[graph]") {
    graph_t g;
    auto a = g.add_node(10);
    auto b = g.add_node(20);
    g.add_edge(a, b, "ab");

    int node_sum = 0;
    int edge_count = 0;
    g.visit_nodes([&](int &v) { node_sum += v; });
    g.visit_edges([&](std::string &) { ++edge_count; });

    REQUIRE(node_sum == 30);
    REQUIRE(edge_count == 1);

    const graph_t &cg = g;
    int cnode_sum = 0;
    cg.visit_nodes([&](const int &v) { cnode_sum += v; });
    REQUIRE(cnode_sum == 30);
}
