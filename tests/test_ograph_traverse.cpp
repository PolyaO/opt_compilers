#include <algorithm>
#include <array>
#include <catch2/catch_all.hpp>
#include <catch2/catch_test_macros.hpp>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

#include "tools/ograph.hpp"

namespace {

using graph_t = ograph::ograph_t<int, std::string>;
using node_iter = graph_t::node_iterator;
using edge_iter = graph_t::edge_iterator;

// Tag types for the template test case — one per combination of
// traversal strategy and direction
struct dfs_fwd {
    using strategy = ograph::DFS;
    using direction = ograph::Forward;
};
struct dfs_bwd {
    using strategy = ograph::DFS;
    using direction = ograph::Backward;
};
struct bfs_fwd {
    using strategy = ograph::BFS;
    using direction = ograph::Forward;
};
struct bfs_bwd {
    using strategy = ograph::BFS;
    using direction = ograph::Backward;
};

// Visitor that collects data of every node reported by the traversal.
struct node_collector {
    std::vector<int> *nodes;
    ograph::ControlStatus visit_node(node_iter n) {
        nodes->push_back(n->data());
        return ograph::ControlStatus::Continue;
    }
};

// Visitor that counts calls to visit_edge.
struct edge_counter {
    int *calls;
    ograph::ControlStatus visit_edge(edge_iter) {
        ++*calls;
        return ograph::ControlStatus::Continue;
    }
};

struct const_node_counter {
    int *calls;
    ograph::ControlStatus visit_node(graph_t::node_const_iterator) {
        ++*calls;
        return ograph::ControlStatus::Continue;
    }
};

// Visitor that collects data of every visited edge.
struct edge_collector {
    std::vector<std::string> *edges;
    ograph::ControlStatus visit_edge(edge_iter e) {
        edges->push_back(e->data());
        return ograph::ControlStatus::Continue;
    }
};

struct stopping_node_visitor {
    int *visited;
    ograph::ControlStatus visit_node(node_iter) {
        ++*visited;
        return ograph::ControlStatus::Stop;
    }
};

struct stopping_edge_visitor {
    int *visited;
    ograph::ControlStatus visit_edge(edge_iter) {
        ++*visited;
        return ograph::ControlStatus::Stop;
    }
};

// Builds the diamond
//
//       1
//      / \
//     2   3
//      \ /
//       4
//
// - node 1 reaches every other node along forward edges
// - node 4 reaches every other node along backward edges
std::array<node_iter, 4> build_diamond(graph_t &g) {
    node_iter a = g.add_node(1);
    node_iter b = g.add_node(2);
    node_iter c = g.add_node(3);
    node_iter d = g.add_node(4);
    g.add_edge(a, b, "ab");
    g.add_edge(a, c, "ac");
    g.add_edge(b, d, "bd");
    g.add_edge(c, d, "cd");
    return {a, b, c, d};
}

} // namespace

TEMPLATE_TEST_CASE(
    "graph traverse inspect",
    "[graph][traverse]",
    dfs_fwd,
    dfs_bwd,
    bfs_fwd,
    bfs_bwd
) {
    using Strategy = typename TestType::strategy;
    using Direction = typename TestType::direction;

    SECTION("traversal visits every node reachable from the start") {
        graph_t g;
        auto &&[a, b, c, d] = build_diamond(g);

        // Start from the node that sees all others in the given direction
        node_iter start = std::is_same_v<Direction, ograph::Forward> ? a : d;

        // Every node except the start is expected to be discovered
        std::vector<int> expected;
        for (auto it = g.begin(); it != g.end(); ++it) {
            if (it == start) continue;
            expected.push_back(it->data());
        }

        std::vector<int> discovered;
        node_collector visitor{&discovered};
        g.template traverse<Strategy, Direction>(start, visitor);

        // visit_node is also called for the start node: drop it
        discovered.erase(
            std::remove(discovered.begin(), discovered.end(), start->data()),
            discovered.end()
        );

        std::sort(expected.begin(), expected.end());
        std::sort(discovered.begin(), discovered.end());

        REQUIRE(discovered == expected);
    }

    SECTION("backward traversal from any node reaches the start") {
        if constexpr (std::is_same_v<Direction, ograph::Backward>) {
            graph_t g;
            auto &&[a, b, c, d] = build_diamond(g);

            // From any node except the start going backward the traversal
            // must eventually reach the start node 1
            for (auto start : {b, c, d}) {
                std::vector<int> discovered;
                node_collector visitor{&discovered};
                g.template traverse<Strategy, Direction>(start, visitor);
                REQUIRE(
                    std::count(discovered.begin(), discovered.end(), 1) == 1
                );
            }
        }
    }

    SECTION("unreachable nodes are not reported") {
        graph_t g;
        auto &&[a, b, c, d] = build_diamond(g);
        g.add_node(123);

        node_iter start = std::is_same_v<Direction, ograph::Forward> ? a : d;

        std::vector<int> discovered;
        node_collector visitor{&discovered};
        g.template traverse<Strategy, Direction>(start, visitor);

        REQUIRE(std::count(discovered.begin(), discovered.end(), 123) == 0);
    }

    SECTION("single node produces no edge calls") {
        graph_t g;
        auto a = g.add_node(123);

        int calls = 0;
        edge_counter visitor{&calls};
        g.template traverse<Strategy, Direction>(a, visitor);

        REQUIRE(calls == 0);
    }

    SECTION("each traversed edge is reported at most once") {
        graph_t g;
        auto &&[a, b, c, d] = build_diamond(g);

        node_iter start = std::is_same_v<Direction, ograph::Forward> ? a : d;

        std::vector<std::string> reported;
        edge_collector visitor{&reported};
        g.template traverse<Strategy, Direction>(start, visitor);

        // No edge may appear twice in the reported sequence
        std::set<std::string> seen;
        for (auto &e : reported) { REQUIRE(seen.insert(e).second); }

        REQUIRE(reported.size() == 4);
    }
}

TEST_CASE("traverse stops on visit_node", "[graph][traverse]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    g.add_edge(a, b, "ab");

    int visited = 0;
    stopping_node_visitor v{&visited};
    g.traverse<ograph::DFS, ograph::Forward>(a, v);

    // Handler requested Stop on the very first node
    REQUIRE(visited == 1);
}

TEST_CASE("traverse stops on visit_edge in both directions", "[graph][traverse]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    g.add_edge(a, b, "ab");

    SECTION("forward") {
        int seen = 0;
        stopping_edge_visitor v{&seen};
        g.traverse<ograph::DFS, ograph::Forward>(a, v);
        REQUIRE(seen == 1);
    }

    SECTION("backward") {
        int seen = 0;
        stopping_edge_visitor v{&seen};
        g.traverse<ograph::DFS, ograph::Backward>(b, v);
        REQUIRE(seen == 1);
    }
}

TEST_CASE("const traverse overload works", "[graph][traverse]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    g.add_edge(a, b, "ab");

    const graph_t &cg = g;
    int calls = 0;
    const_node_counter v{&calls};
    cg.traverse<ograph::DFS, ograph::Forward>(cg.begin(), v);

    REQUIRE(calls == 2);
}
