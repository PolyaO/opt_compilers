#pragma once

#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "ast/types.hpp"
#include "location.hh"
#include "semantics/type_info.hpp"
#include "tools/otree.hpp"

namespace ast {

using source_location = yy::location;

struct node_t {
    using value_type = std::variant<
        types::Root,
        types::StringLiteral,
        types::Literal,
        types::ID,
        types::Subscript,
        types::Deref,
        types::Addr,
        types::Get,
        types::SizeOf,
        types::Initializer,
        types::BinaryOp,
        types::UnaryOp,
        types::TypeSpec,
        types::CallSign,
        types::Ptr,
        types::Arr,
        types::Cast,
        types::Declare,
        types::Assign,
        types::Function,
        types::Structure,
        types::Block,
        types::If,
        types::For,
        types::ForInit,
        types::ForStep,
        types::Return,
        types::Call,
        types::Macro,
        types::Break,
        types::Continue>;

    value_type value;
    source_location loc;
    std::optional<semantics::object_type> type = std::nullopt;

    template <typename T>
    explicit node_t(T &&node_value, const source_location &location) :
        value(std::forward<T>(node_value)), loc(location) {}

    template <typename T> bool is() const noexcept {
        return std::holds_alternative<T>(value);
    }

    template <typename T> T &get() {
        T *ptr = std::get_if<T>(&value);
        if (ptr == nullptr) throw std::runtime_error("ast: wrong node type");
        return *ptr;
    }

    template <typename T> const T &get() const {
        const T *ptr = std::get_if<T>(&value);
        if (ptr == nullptr) throw std::runtime_error("ast: wrong node type");
        return *ptr;
    }

    bool is_expr() const {
        return std::visit(
            [](const auto &v) {
                return types::is_expr_v<std::decay_t<decltype(v)>>;
            },
            value
        );
    }

    std::string repr() const {
        return std::visit([](const auto &v) { return v.repr(); }, value);
    }

    std::string edge_name(int data) const {
        return std::visit(
            [data](const auto &v) { return v.edge_name(data); }, value
        );
    }
};

struct edge_t {
    int label = 0;
    std::string name;

    edge_t() = default;
    edge_t(int value, std::string edge_name) :
        label(value), name(std::move(edge_name)) {}
};

using AstNode = node_t;
using AstEdge = edge_t;

class Ast : public otree::otree_t<AstNode, AstEdge> {
  public:
    using base_t = otree::otree_t<AstNode, AstEdge>;
    using node_iterator = base_t::node_iterator;
    using node_const_iterator = base_t::node_const_iterator;
    using edge_iterator = base_t::edge_iterator;
    using edge_const_iterator = base_t::edge_const_iterator;

    template <typename T>
    node_iterator make_node(const source_location &loc, T node_value) {
        return base_t::add_node(AstNode(std::move(node_value), loc));
    }

    edge_iterator connect(node_iterator from, node_iterator to, int label) {
        std::string name = from->data().edge_name(label);
        return base_t::add_edge(from, to, AstEdge(label, std::move(name)));
    }

    edge_iterator connect_back(node_iterator from, node_iterator to) {
        int label = 0;
        for ([[maybe_unused]] auto edge : from->edges_out()) ++label;
        return connect(from, to, label);
    }

    void erase_edge(edge_iterator edge) noexcept {
        using graph_t = ograph::ograph_t<AstNode, AstEdge>;
        static_cast<graph_t &>(*this).erase(edge);
    }

    node_iterator duplicate_subtree(node_iterator subtree_root) {
        node_iterator copy = base_t::add_node(subtree_root->data());
        for (auto edge : subtree_root->edges_out()) {
            node_iterator child_copy = duplicate_subtree(edge->end());
            base_t::add_edge(copy, child_copy, edge->data());
        }
        return copy;
    }

    semantics::TypeTable &type_table() noexcept { return type_table_; }
    const semantics::TypeTable &type_table() const noexcept {
        return type_table_;
    }

    void write_dot(std::ostream &out) const {
        base_t::write_dot(
            out,
            [this](const AstNode &node) {
                if (node.type)
                    return base_t::graphviz_node_descriptor_t{
                        {"shape", "record"},
                        {"label", node.type->repr(type_table_) + "|" + node.repr()}
                    };
                else
                    return base_t::graphviz_node_descriptor_t{
                        {"shape", "record"}, {"label", node.repr()}
                    };
            },
            [](const AstEdge &edge) {
                return base_t::graphviz_edge_descriptor_t{{"label", edge.name}};
            }
        );
    }

  private:
    semantics::TypeTable type_table_;
    bool has_includes_ = false;
};

} // namespace ast
