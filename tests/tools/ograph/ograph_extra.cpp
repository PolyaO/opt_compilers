#include <catch2/catch_all.hpp>
#include <catch2/catch_test_macros.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "tools/ograph.hpp"

using graph_t = ograph::ograph_t<int, std::string>;

// ---------------------------------------------------------------------------
// write_dot — happy paths
// ---------------------------------------------------------------------------

TEST_CASE("write_dot produces well formed DOT", "[ograph][write_dot]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    g.add_edge(a, b, "ab");

    std::ostringstream os;
    g.write_dot(
        os,
        [](const int &v) {
            return graph_t::graphviz_node_descriptor_t{
                {"label", std::to_string(v)}};
        },
        [](const std::string &e) {
            return graph_t::graphviz_edge_descriptor_t{{"label", e}};
        });

    const std::string out = os.str();
    REQUIRE(out.find("digraph G {") != std::string::npos);
    REQUIRE(out.find("n0 -> n1") != std::string::npos);
    REQUIRE(out.find("label=\"1\"") != std::string::npos);
    REQUIRE(out.find("label=\"2\"") != std::string::npos);
    REQUIRE(out.find("label=\"ab\"") != std::string::npos);
}

TEST_CASE("write_dot escapes special characters", "[ograph][write_dot]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    g.add_edge(a, b, "q\"b\\c\n\td");

    std::ostringstream os;
    g.write_dot(
        os,
        [](const int &) { return graph_t::graphviz_node_descriptor_t{}; },
        [](const std::string &e) {
            return graph_t::graphviz_edge_descriptor_t{{"label", e}};
        });

    REQUIRE(os.str().find("label=\"q\\\"b\\\\c\\n\\td\"") !=
            std::string::npos);
}

TEST_CASE("write_dot on empty graph emits empty digraph",
          "[ograph][write_dot]") {
    graph_t g;
    std::ostringstream os;
    g.write_dot(
        os,
        [](const int &) { return graph_t::graphviz_node_descriptor_t{}; },
        [](const std::string &) {
            return graph_t::graphviz_edge_descriptor_t{};
        });
    REQUIRE(os.str() == "digraph G {\n}\n");
}

TEST_CASE("write_dot rejects edges whose endpoint is not in the graph",
          "[ograph][write_dot]") {
    graph_t g1;
    auto a1 = g1.add_node(1);
    auto b1 = g1.add_node(2);
    g1.add_edge(a1, b1, "ab");

    graph_t g2;
    auto a2 = g2.add_node(10);
    auto b2 = g2.add_node(20);
    auto e2 = g2.add_edge(a2, b2, "xy");

    // public set_end doesn't validate membership — write_dot must reject it
    g2.set_end(e2, b1);

    std::ostringstream os;
    REQUIRE_THROWS_WITH(
        g2.write_dot(
            os,
            [](const int &) { return graph_t::graphviz_node_descriptor_t{}; },
            [](const std::string &) {
                return graph_t::graphviz_edge_descriptor_t{};
            }),
        "write_dot: edge endpoint is not present in this graph"
    );
}

// ---------------------------------------------------------------------------
// operator==
// ---------------------------------------------------------------------------

TEST_CASE("graph equality", "[ograph][equality]") {
    graph_t g1;
    auto a1 = g1.add_node(1);
    auto b1 = g1.add_node(2);
    g1.add_edge(a1, b1, "ab");

    graph_t g2;
    auto a2 = g2.add_node(1);
    auto b2 = g2.add_node(2);
    g2.add_edge(a2, b2, "ab");

    REQUIRE(g1 == g2);
}

TEST_CASE("graph inequality on edge data", "[ograph][equality]") {
    graph_t g1;
    auto a1 = g1.add_node(1);
    auto b1 = g1.add_node(2);
    g1.add_edge(a1, b1, "ab");

    graph_t g2;
    auto a2 = g2.add_node(1);
    auto b2 = g2.add_node(2);
    g2.add_edge(a2, b2, "OTHER");

    REQUIRE(g1 != g2);
}

TEST_CASE("graph inequality on node data", "[ograph][equality]") {
    graph_t g1;
    auto a1 = g1.add_node(1);
    auto b1 = g1.add_node(2);
    g1.add_edge(a1, b1, "ab");

    graph_t g2;
    auto a2 = g2.add_node(10);
    auto b2 = g2.add_node(20);
    g2.add_edge(a2, b2, "ab");

    REQUIRE(g1 != g2);
}

TEST_CASE("graph inequality on node count", "[ograph][equality]") {
    graph_t g1;
    auto a1 = g1.add_node(1);
    auto b1 = g1.add_node(2);
    g1.add_edge(a1, b1, "ab");

    graph_t g2;
    auto a2 = g2.add_node(1);
    auto b2 = g2.add_node(2);
    g2.add_node(3);
    g2.add_edge(a2, b2, "ab");

    REQUIRE(g1 != g2);
}

TEST_CASE("empty graphs compare equal", "[ograph][equality]") {
    graph_t e1, e2;
    REQUIRE(e1 == e2);
}

// ---------------------------------------------------------------------------
// node_t / edge_t operator==
// ---------------------------------------------------------------------------

TEST_CASE("node_t compares by data", "[ograph][equality]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(1);
    auto c = g.add_node(2);

    REQUIRE(*a == *b);
    REQUIRE(*a != *c);
}

TEST_CASE("edge_t compares by data and endpoints", "[ograph][equality]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);

    auto e1 = g.add_edge(a, b, "x");
    auto e2 = g.add_edge(a, b, "x");
    auto e3 = g.add_edge(a, b, "y");

    REQUIRE(*e1 == *e2);
    REQUIRE(*e1 != *e3);
}

// ---------------------------------------------------------------------------
// adjacency views
// ---------------------------------------------------------------------------

TEST_CASE("edges_in/edges_out expose the right sets", "[ograph][adjacency]") {
    graph_t g;
    auto a = g.add_node(1);
    auto b = g.add_node(2);
    auto c = g.add_node(3);
    g.add_edge(a, b, "ab");
    g.add_edge(a, c, "ac");
    g.add_edge(b, a, "ba");

    auto collect = [](auto range) {
        std::vector<std::string> out;
        for (auto e : range) out.push_back(e->data());
        std::sort(out.begin(), out.end());
        return out;
    };

    REQUIRE(collect(a->edges_out()) ==
            std::vector<std::string>{"ab", "ac"});
    REQUIRE(collect(a->edges_in()) ==
            std::vector<std::string>{"ba"});
    REQUIRE(collect(c->edges_in()) ==
            std::vector<std::string>{"ac"});
    REQUIRE(collect(c->edges_out()).empty());
}

// ---------------------------------------------------------------------------
// move semantics
// ---------------------------------------------------------------------------

TEST_CASE("graph move construction", "[ograph][move]") {
    graph_t g1;
    auto a = g1.add_node(1);
    auto b = g1.add_node(2);
    g1.add_edge(a, b, "ab");

    graph_t g2(std::move(g1));
    REQUIRE(std::distance(g2.begin(), g2.end()) == 2);
    REQUIRE_NOTHROW(g2.validate());
}

TEST_CASE("graph move assignment", "[ograph][move]") {
    graph_t g1;
    auto a = g1.add_node(1);
    auto b = g1.add_node(2);
    g1.add_edge(a, b, "ab");

    graph_t g2;
    g2.add_node(42);
    g2 = std::move(g1);

    REQUIRE(std::distance(g2.begin(), g2.end()) == 2);
    REQUIRE_NOTHROW(g2.validate());
}

// ---------------------------------------------------------------------------
// rvalue overloads
// ---------------------------------------------------------------------------

TEST_CASE("add_node/add_edge accept rvalue data", "[ograph][construction]") {
    graph_t g;
    auto a = g.add_node(int{1});
    auto b = g.add_node(int{2});
    auto e = g.add_edge(a, b, std::string{"ab"});

    REQUIRE(a->data() == 1);
    REQUIRE(e->data() == "ab");
    REQUIRE_NOTHROW(g.validate());
}

TEST_CASE("add_node/add_edge accept const char* for std::string",
          "[ograph][construction]") {
    ograph::ograph_t<std::string, std::string> g;
    auto a = g.add_node("a");
    auto b = g.add_node("b");
    auto e = g.add_edge(a, b, "ab");
    REQUIRE(a->data() == "a");
    REQUIRE(e->data() == "ab");
    REQUIRE_NOTHROW(g.validate());
}
