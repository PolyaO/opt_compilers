#include <catch2/catch_all.hpp>
#include <catch2/catch_test_macros.hpp>
#include <stdexcept>
#include <string>

#include "tools/otree.hpp"

namespace {

using tree_t  = otree::otree_t<int, std::string>;
using node_it = tree_t::node_iterator;
using edge_it = tree_t::edge_iterator;

//     a(1)
//    /    \
// b(2)    c(3)
//   |
// d(4)
struct fixture {
    tree_t  t;
    node_it a, b, c, d;

    fixture() {
        a = t.add_node(1);
        b = t.add_node(2);
        c = t.add_node(3);
        d = t.add_node(4);
        t.set_root(a);
        t.add_edge(a, b, "ab");
        t.add_edge(a, c, "ac");
        t.add_edge(b, d, "bd");
    }
};

} // namespace

// ---------------------------------------------------------------------------
// Valid states
// ---------------------------------------------------------------------------

TEST_CASE("empty tree validates", "[otree][validate]") {
    tree_t t;
    REQUIRE_NOTHROW(t.validate());
    REQUIRE_FALSE(t.has_unreachable_nodes());
}

TEST_CASE("single root validates", "[otree][validate]") {
    tree_t t;
    auto a = t.add_node(1);
    t.set_root(a);
    REQUIRE_NOTHROW(t.validate());
    REQUIRE_FALSE(t.has_unreachable_nodes());
}

TEST_CASE("well formed tree validates", "[otree][validate]") {
    fixture f;
    REQUIRE_NOTHROW(f.t.validate());
    REQUIRE_FALSE(f.t.has_unreachable_nodes());
    REQUIRE(f.t.root() == f.a);
}

TEST_CASE("void-typed tree builds", "[otree][void]") {
    otree::otree_t<void, void> t;
    auto a = t.add_node();
    auto b = t.add_node();
    t.set_root(a);
    t.add_edge(a, b);
    REQUIRE_NOTHROW(t.validate());
    REQUIRE_FALSE(t.has_unreachable_nodes());
}

TEST_CASE("move construction preserves the tree", "[otree][move]") {
    fixture f;
    tree_t moved(std::move(f.t));
    REQUIRE_NOTHROW(moved.validate());
    REQUIRE(moved.root()->data() == 1);
}

// ---------------------------------------------------------------------------
// root() / set_root()
// ---------------------------------------------------------------------------

TEST_CASE("root() throws when no root is set", "[otree][root]") {
    tree_t t;
    t.add_node(1);
    REQUIRE_THROWS_WITH(t.root(), "otree_t::root: no root set");
}

TEST_CASE("set_root rejects foreign node", "[otree][root]") {
    tree_t t;
    t.add_node(1);
    tree_t other;
    auto foreign = other.add_node(2);
    REQUIRE_THROWS_WITH(
        t.set_root(foreign),
        "otree_t::set_root: node is not part of this otree"
    );
}

TEST_CASE("set_root rejects node with incoming edges", "[otree][root]") {
    tree_t t;
    auto a = t.add_node(1);
    auto b = t.add_node(2);
    t.base_t::add_edge(b, a, "ba");    // bypass the otree guard
    REQUIRE_THROWS_WITH(
        t.set_root(a),
        "otree_t::set_root: node has incoming edges"
    );
}

// ---------------------------------------------------------------------------
// add_edge
// ---------------------------------------------------------------------------

TEST_CASE("add_edge rejects self loops", "[otree][add_edge]") {
    fixture f;
    REQUIRE_THROWS_WITH(
        f.t.add_edge(f.a, f.a),
        "otree_t::add_edge: self-loops are not allowed"
    );
}

TEST_CASE("add_edge rejects edges into the root", "[otree][add_edge]") {
    fixture f;
    REQUIRE_THROWS_WITH(
        f.t.add_edge(f.b, f.a),
        "otree_t::add_edge: cannot point an edge into the root"
    );
}

TEST_CASE("add_edge rejects a second incoming edge", "[otree][add_edge]") {
    fixture f;                              // b already has incoming
    REQUIRE_THROWS_WITH(
        f.t.add_edge(f.c, f.b),
        "otree_t::add_edge: target already has an incoming edge"
    );
}

// ---------------------------------------------------------------------------
// set_end
// ---------------------------------------------------------------------------

TEST_CASE("set_end rejects self loops", "[otree][set_end]") {
    fixture f;
    auto e = *f.a->edges_out().begin();     // a -> b
    REQUIRE_THROWS_WITH(
        f.t.set_end(e, f.a),                // target == e->start()
        "otree_t::set_end: self-loops are not allowed"
    );
}

TEST_CASE("set_end rejects retargeting into the root", "[otree][set_end]") {
    fixture f;
    auto e = *f.a->edges_out().begin();     // a -> b
    // target a is root → check_can_point_to_ first sees root
    REQUIRE_THROWS_WITH(
        f.t.set_end(e, f.a),
        "otree_t::set_end: self-loops are not allowed"
    );
}

TEST_CASE("set_end rejects retargeting into a node with incoming",
          "[otree][set_end]") {
    fixture f;
    auto e = *f.a->edges_out().begin();     // a -> b
    REQUIRE_THROWS_WITH(
        f.t.set_end(e, f.c),                // c already has a -> c
        "otree_t::set_end: target already has an incoming edge"
    );
}

TEST_CASE("set_end to the same node is a no-op", "[otree][set_end]") {
    fixture f;
    auto e = *f.a->edges_out().begin();
    REQUIRE_NOTHROW(f.t.set_end(e, f.b));
    REQUIRE_NOTHROW(f.t.validate());
}

TEST_CASE("set_end producing a headless node is caught by validate",
          "[otree][set_end]") {
    fixture f;
    auto e = *f.a->edges_out().begin();     // a -> b
    auto z = f.t.add_node(99);
    f.t.set_end(e, z);                      // a -> z; b now headless
    REQUIRE_THROWS_WITH(
        f.t.validate(),
        "otree_t::validate: non-root node must have exactly one incoming edge"
    );
}

// ---------------------------------------------------------------------------
// erase
// ---------------------------------------------------------------------------

TEST_CASE("erasing the root clears the stored root", "[otree][erase]") {
    fixture f;
    f.t.erase(f.a);
    REQUIRE_THROWS_WITH(
        f.t.root(),
        "otree_t::root: no root set"
    );
    // non-empty tree without a root
    REQUIRE_THROWS_WITH(
        f.t.validate(),
        "otree_t::validate: non-empty otree must have a root"
    );
}

TEST_CASE("erasing a non-root node keeps root", "[otree][erase]") {
    fixture f;
    f.t.erase(f.d);
    REQUIRE(f.t.root() == f.a);
    REQUIRE_NOTHROW(f.t.validate());
}

// ---------------------------------------------------------------------------
// validate — error paths
// ---------------------------------------------------------------------------

TEST_CASE("validate rejects non-empty tree without root",
          "[otree][validate]") {
    tree_t t;
    t.add_node(1);
    REQUIRE_THROWS_WITH(
        t.validate(),
        "otree_t::validate: non-empty otree must have a root"
    );
}

TEST_CASE("validate rejects a root with incoming edges",
          "[otree][validate]") {
    tree_t t;
    auto a = t.add_node(1);
    auto b = t.add_node(2);
    t.set_root(a);
    t.base_t::add_edge(b, a, "ba");         // bypass: adds incoming to root
    REQUIRE_THROWS_WITH(
        t.validate(),
        "otree_t::validate: root has incoming edges"
    );
}

TEST_CASE("validate rejects a non-root node with no incoming edges",
          "[otree][validate]") {
    fixture f;
    f.t.add_node(99);                       // 0 incoming, not root
    REQUIRE_THROWS_WITH(
        f.t.validate(),
        "otree_t::validate: non-root node must have exactly one incoming edge"
    );
}

TEST_CASE("validate rejects a non-root node with two incoming edges",
          "[otree][validate]") {
    tree_t t;
    auto a = t.add_node(1);
    auto b = t.add_node(2);
    auto c = t.add_node(3);
    t.set_root(a);
    t.add_edge(a, b, "ab");
    t.base_t::add_edge(c, b, "cb");         // b now has 2 incoming
    REQUIRE_THROWS_WITH(
        t.validate(),
        "otree_t::validate: non-root node must have exactly one incoming edge"
    );
}

TEST_CASE("validate rejects a disconnected component",
          "[otree][validate]") {
    // a -> b        (component attached to root)
    // c <-> d       (disconnected 2-cycle, structurally valid)
    tree_t t;
    auto a = t.add_node(1);
    auto b = t.add_node(2);
    auto c = t.add_node(3);
    auto d = t.add_node(4);
    t.set_root(a);
    t.add_edge(a, b, "ab");
    t.add_edge(c, d, "cd");
    t.add_edge(d, c, "dc");                 // c gains its only incoming
    REQUIRE_THROWS_WITH(
        t.validate(),
        "otree_t::validate: otree has unreachable nodes"   // ← adjust
    );
}

// ---------------------------------------------------------------------------
// has_unreachable_nodes (tested independently of validate)
// ---------------------------------------------------------------------------

TEST_CASE("has_unreachable_nodes: fully reachable tree",
          "[otree][reachability]") {
    fixture f;
    REQUIRE_FALSE(f.t.has_unreachable_nodes());
}

TEST_CASE("has_unreachable_nodes: isolated extra node",
          "[otree][reachability]") {
    fixture f;
    f.t.add_node(99);
    REQUIRE(f.t.has_unreachable_nodes());
}

TEST_CASE("has_unreachable_nodes: detached cycle",
          "[otree][reachability]") {
    tree_t t;
    auto a = t.add_node(1);
    auto b = t.add_node(2);
    auto c = t.add_node(3);
    auto d = t.add_node(4);
    t.set_root(a);
    t.add_edge(a, b, "ab");
    t.add_edge(c, d, "cd");
    t.add_edge(d, c, "dc");
    REQUIRE(t.has_unreachable_nodes());
}
