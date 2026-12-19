#pragma once
#include <optional>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>

#include "ograph.hpp"

namespace otree {

// Дерево — орграф с выделенным корнем, в котором каждый узел, кроме
// корня, имеет ровно одну входящую дугу, а корень — ни одной.
// В сочетании с отсутствием циклов это и есть классическое ордерево.
//
// Порядок сборки не важен: листья можно создавать раньше корня.
// Мутационные методы (add_edge, set_end, set_root) проверяют
// инварианты в момент вызова; validate() — финальная проверка.
template <ograph::data_type TnodeData, ograph::data_type TedgeData>
class otree_t : public ograph::ograph_t<TnodeData, TedgeData> {
  public:
    using base_t = ograph::ograph_t<TnodeData, TedgeData>;
    using node_iterator = typename base_t::node_iterator;
    using node_const_iterator = typename base_t::node_const_iterator;
    using edge_iterator = typename base_t::edge_iterator;
    using edge_const_iterator = typename base_t::edge_const_iterator;

    otree_t() = default;
    otree_t(otree_t &&) = default;
    otree_t &operator=(otree_t &&) = default;

    // add_edge с учётом инвариантов дерева
    template <class... Args>
        requires std::
            constructible_from<ograph::data_storage_t<TedgeData>, Args...>
        edge_iterator
        add_edge(node_iterator from, node_iterator to, Args &&...args) {
        check_can_point_to_(to, from, "otree_t::add_edge");
        return base_t::add_edge(from, to, std::forward<Args>(args)...);
    }

    // set_end: новый конец проверяется как в add_edge
    // Старый конец не проверяется: у него число входящих уменьшается на 1,
    // (0 входящих у не-корня ловится validate() в финале).
    void set_end(edge_iterator e, node_iterator new_end) {
        if (e->end() == new_end) return;
        check_can_point_to_(new_end, e->start(), "otree_t::set_end");
        base_t::set_end(e, new_end);
    }

    // геттер корня

    node_iterator root() {
        if (!_root) throw std::logic_error("otree_t::root: no root set");
        return *_root;
    }
    node_const_iterator root() const {
        if (!_root) throw std::logic_error("otree_t::root: no root set");
        return *_root;
    }

    // назначение корня
    void set_root(node_iterator n) {
        if (!contains_node_(n))
            throw std::invalid_argument(
                "otree_t::set_root: node is not part of this otree"
            );
        if (!std::ranges::empty(n->edges_in()))
            throw std::invalid_argument(
                "otree_t::set_root: node has incoming edges"
            );
        _root = n;
    }

    // erase: следим только за _root
    void erase(node_iterator n) noexcept {
        if (_root.has_value() && *_root == n) _root.reset();
        base_t::erase(n);
    }

    void erase_subtree(node_iterator n) noexcept {
        for (node_iterator child : n->nodes_out()) this->erase_subtree(child);
        this->erase(n);
    }

    // validate: инварианты графа + дерева + ацикличность
    void validate() const {
        base_t::validate();

        if (this->begin() == this->end()) {
            if (_root.has_value())
                throw std::runtime_error(
                    "otree_t::validate: empty otree must not have a root"
                );
            return;
        }
        if (!_root.has_value())
            throw std::runtime_error(
                "otree_t::validate: non-empty otree must have a root"
            );
        if (!contains_node_(*_root))
            throw std::runtime_error(
                "otree_t::validate: root is not a live node of this otree"
            );

        node_const_iterator r = *_root;
        if (!std::ranges::empty(r->edges_in()))
            throw std::runtime_error(
                "otree_t::validate: root has incoming edges"
            );

        for (auto it = this->begin(); it != this->end(); ++it) {
            if (it == r) continue;
            std::size_t in_cnt = 0;
            for ([[maybe_unused]] auto e : it->edges_in()) ++in_cnt;
            if (in_cnt != 1)
                throw std::runtime_error(
                    "otree_t::validate: non-root node must have exactly one "
                    "incoming edge"
                );
        }

        if (this->has_unreachable_nodes()) {
            throw std::runtime_error(
                "otree_t::validate: otree has unreachable nodes"
            );
        }
    }

    bool has_unreachable_nodes() const {
        if (this->empty()) return false;
        auto total = this->nodes_size();
        std::size_t reached = 0;

        struct visitor_t {
            std::size_t &reached;
            ograph::ControlStatus visit_node(node_const_iterator) {
                ++reached;
                return ograph::ControlStatus::Continue;
            }
        } visitor{reached};

        this->template traverse<ograph::BFS, ograph::Forward>(root(), visitor);
        return reached != total;
    }

  private:
    // Общие правила для add_edge и set_end: нельзя добаить во входящие дугу,
    // если там уже есть дуга
    void check_can_point_to_(
        node_iterator target, node_iterator source, const char *who
    ) const {
        if (target == source)
            throw std::invalid_argument(
                std::string(who) + ": self-loops are not allowed"
            );
        if (_root.has_value() && *_root == target)
            throw std::invalid_argument(
                std::string(who) + ": cannot point an edge into the root"
            );
        if (!std::ranges::empty(target->edges_in()))
            throw std::invalid_argument(
                std::string(who) + ": target already has an incoming edge"
            );
    }

    template <class It> bool contains_node_(It n) const {
        for (auto it = this->begin(); it != this->end(); ++it)
            if (it == n) return true;
        return false;
    }

    std::optional<node_iterator> _root;
};

} // namespace otree
