#include <algorithm>
#include <catch2/catch_all.hpp>
#include <catch2/catch_test_macros.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// The checker tests need to corrupt the graph on purpose
#define private public
#include "tools/ograph.hpp"
#undef private

using graph_t = ograph::ograph_t<int, std::string>;

TEST_CASE("graph checker accepts well formed graphs", "[graph][checker]") {
    SECTION("empty graph") {
        graph_t g;
        REQUIRE_NOTHROW(g.validate());
    }

    SECTION("graph with isolated nodes") {
        graph_t g;
        for (int i = 0; i < 10; ++i) g.add_node(i);
        REQUIRE_NOTHROW(g.validate());
    }

    SECTION("chain") {
        graph_t g;
        auto a = g.add_node(1);
        auto b = g.add_node(2);
        auto c = g.add_node(3);
        g.add_edge(a, b, "ab");
        g.add_edge(b, c, "bc");
        REQUIRE_NOTHROW(g.validate());
    }

    SECTION("cycle") {
        graph_t g;
        auto a = g.add_node(1);
        auto b = g.add_node(2);
        auto c = g.add_node(3);
        g.add_edge(a, b, "ab");
        g.add_edge(b, c, "bc");
        g.add_edge(c, a, "ca");
        REQUIRE_NOTHROW(g.validate());
    }

    SECTION("edge into itself") {
        graph_t g;
        auto a = g.add_node(1);
        g.add_edge(a, a, "aa");
        REQUIRE_NOTHROW(g.validate());
    }

    SECTION("pair of opposite edges") {
        graph_t g;
        auto a = g.add_node(1);
        auto b = g.add_node(2);
        g.add_edge(a, b, "ab");
        g.add_edge(b, a, "ba");
        REQUIRE_NOTHROW(g.validate());
    }

    SECTION("parallel edges") {
        graph_t g;
        auto a = g.add_node(1);
        auto b = g.add_node(2);
        g.add_edge(a, b, "first");
        g.add_edge(a, b, "second");
        REQUIRE_NOTHROW(g.validate());
    }

    SECTION("after every structural mutation") {
        graph_t g;
        auto a = g.add_node(1);
        auto b = g.add_node(2);
        auto c = g.add_node(3);
        auto e = g.add_edge(a, b, "ab");
        REQUIRE_NOTHROW(g.validate());
        g.set_end(e, c);
        REQUIRE_NOTHROW(g.validate());
        g.set_start(e, c);
        REQUIRE_NOTHROW(g.validate());
        g.erase(e);
        REQUIRE_NOTHROW(g.validate());
        g.erase(a);
        REQUIRE_NOTHROW(g.validate());
    }
}

TEST_CASE("graph checker rejects ill-formed edge", "[graph][checker]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto c = g.add_node(3);
    auto e = g.add_edge(a, b, "ab");
    REQUIRE_NOTHROW(g.validate());

    SECTION("edge is present in lists of two nodes") {
        SECTION("in out list") {
            c->_edges_out.push_back(e);
            REQUIRE_THROWS_AS(g.validate(), std::runtime_error);
        }
        SECTION("in in list") {
            c->_edges_in.push_back(e);
            REQUIRE_THROWS_AS(g.validate(), std::runtime_error);
        }
    }
    SECTION("edge is duplicated in a list of a single node") {
        SECTION("in out list") {
            a->_edges_out.push_back(e);
            REQUIRE_THROWS_AS(g.validate(), std::runtime_error);
        }
        SECTION("in in list") {
            b->_edges_in.push_back(e);
            REQUIRE_THROWS_AS(g.validate(), std::runtime_error);
        }
    }
    SECTION("edge is attached to a wrong node") {
        SECTION("in out list") {
            a->_edges_out.clear();
            c->_edges_out.push_back(e);
            REQUIRE_THROWS_AS(g.validate(), std::runtime_error);
        }
        SECTION("in in list") {
            b->_edges_in.clear();
            c->_edges_in.push_back(e);
            REQUIRE_THROWS_AS(g.validate(), std::runtime_error);
        }
    }
    SECTION("edge ends are flipped") {
        std::swap(e->_start, e->_end);
        REQUIRE_THROWS_AS(g.validate(), std::runtime_error);
    }
}

TEST_CASE("graph checker rejects foreign edge", "[graph][checker]") {
    // The foreign iterator is still a valid pointer to a live edge_t,
    // so validation fails on the "edge is not registered in _edges" path
    // without invoking undefined behaviour.
    graph_t g1;
    auto a1 = g1.add_node(1);
    auto b1 = g1.add_node(2);
    auto e1 = g1.add_edge(a1, b1, "ab");

    graph_t g2;
    auto a2 = g2.add_node(10);
    auto b2 = g2.add_node(20);

    a2->_edges_out.push_back(e1);

    REQUIRE_THROWS_AS(g2.validate(), std::runtime_error);
}

TEST_CASE("graph checker rejects foreign in-edge", "[graph][checker]") {
    graph_t g1;
    auto a1 = g1.add_node(1);
    auto b1 = g1.add_node(2);
    auto e1 = g1.add_edge(a1, b1, "ab");

    graph_t g2;
    auto a2 = g2.add_node(10);
    auto b2 = g2.add_node(20);

    // The edge itself is alive (owned by g1), but is not registered in
    // g2._edges, so validate() must reject it on the "in" side.
    b2->_edges_in.push_back(e1);

    REQUIRE_THROWS_AS(g2.validate(), std::runtime_error);
}
