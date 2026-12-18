#pragma once
#include <algorithm>
#include <concepts>
#include <deque>
#include <list>
#include <map>
#include <ostream>
#include <ranges>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <vector>

namespace ograph {

// поддержка void: пустая «обёртка» для пользовательских данных
struct empty_data_t {
    empty_data_t() noexcept = default;
    empty_data_t(const empty_data_t &) noexcept = default;
    empty_data_t(empty_data_t &&) noexcept = default;
    empty_data_t &operator=(const empty_data_t &) noexcept = default;
    empty_data_t &operator=(empty_data_t &&) noexcept = default;

    // глотает любые аргументы, чтобы add_node()/add_edge() без данных работали
    template <class... Args>
    empty_data_t(Args &&...) noexcept {}

    // чтобы node_t::operator== работал и для void
    bool operator==(const empty_data_t &) const noexcept = default;
};

template <class T>
using data_storage_t = std::conditional_t<std::is_void_v<T>, empty_data_t, T>;

// ограничение на шаблонные параметры: copyable ИЛИ void
template <class T>
concept data_type = std::copyable<T> || std::is_void_v<T>;
template <data_type TnodeData, data_type TedgeData>
class ograph_t {
   public:
    class node_t;
    class edge_t;

    using graphviz_node_descriptor_t =
        std::vector<std::pair<std::string, std::string>>;
    using graphviz_edge_descriptor_t =
        std::vector<std::pair<std::string, std::string>>;

    using nodes_container_t = std::list<node_t>;
    using edges_container_t = std::list<edge_t>;

    using node_iterator = nodes_container_t::iterator;
    using node_const_iterator = nodes_container_t::const_iterator;

    using edge_iterator = edges_container_t::iterator;
    using edge_const_iterator = edges_container_t::const_iterator;

    ograph_t() = default;
    ograph_t(const ograph_t &) = delete;
    ograph_t(ograph_t &&) = default;

    ograph_t &operator=(const ograph_t &) = delete;
    ograph_t &operator=(ograph_t &&) = default;
    bool operator==(const ograph_t &) const noexcept;

    virtual ~ograph_t() = default;

    node_iterator begin() noexcept;
    node_iterator end() noexcept;

    size_t edges_size() const noexcept { return _edges.size();}
    size_t nodes_size() const noexcept { return _nodes.size();}
    bool empty() const noexcept {return this->begin() == this->end();}

    node_const_iterator begin() const noexcept;
    node_const_iterator end() const noexcept;

    template <class... Args>
        requires std::constructible_from<data_storage_t<TnodeData>, Args...>
    node_iterator add_node(Args &&...args) noexcept;

    template <class... Args>
        requires std::constructible_from<data_storage_t<TedgeData>, Args...>
    edge_iterator add_edge(node_iterator, node_iterator,
                           Args &&...args) noexcept;

    template <class NodeFormatter, class EdgeFormatter>
        requires(!std::is_void_v<TnodeData>) && (!std::is_void_v<TedgeData>) &&
                std::invocable<NodeFormatter, const TnodeData &> &&
                std::convertible_to<
                    std::invoke_result_t<NodeFormatter, const TnodeData &>,
                    graphviz_node_descriptor_t> &&
                std::invocable<EdgeFormatter, const TedgeData &> &&
                std::convertible_to<
                    std::invoke_result_t<EdgeFormatter, const TedgeData &>,
                    graphviz_edge_descriptor_t>
    void write_dot(std::ostream &os, NodeFormatter, EdgeFormatter) const;

    template <class Strategy, class Direction, class Visitor>
    void traverse(node_iterator start, Visitor &&v);

    template <class Strategy, class Direction, class Visitor>
    void traverse(node_const_iterator start, Visitor &&v) const;

    void validate() const;

    template <class Visitor>
        requires(!std::is_void_v<TnodeData>) &&
                std::is_void_v<std::invoke_result_t<Visitor, TnodeData &>>
    void visit_nodes(Visitor &&);

    template <class Visitor>
        requires(!std::is_void_v<TnodeData>) &&
                std::is_void_v<std::invoke_result_t<Visitor, const TnodeData &>>
    void visit_nodes(Visitor &&) const;

    template <class Visitor>
        requires(!std::is_void_v<TedgeData>) &&
                std::is_void_v<std::invoke_result_t<Visitor, TedgeData &>>
    void visit_edges(Visitor &&);

    template <class Visitor>
        requires(!std::is_void_v<TedgeData>) &&
                std::is_void_v<std::invoke_result_t<Visitor, const TedgeData &>>
    void visit_edges(Visitor &&) const;

    void erase(node_iterator) noexcept;
    void erase(edge_iterator) noexcept;
    void set_start(edge_iterator, node_iterator) noexcept;
    void set_end(edge_iterator, node_iterator) noexcept;

   private:
    template <class Strategy, class Direction, class Visitor, class NodeIt>
    static void traverse_impl(NodeIt start, Visitor &&v);
    template <class Dir>
    void erase_edges(std::vector<edge_iterator> &);
    std::list<node_t> _nodes;
    std::list<edge_t> _edges;
};

template <data_type TnodeData, data_type TedgeData>
class ograph_t<TnodeData, TedgeData>::edge_t {
   public:
    template <class... Args>
        requires std::constructible_from<data_storage_t<TedgeData>, Args...>
    edge_t(node_iterator, node_iterator, Args &&...args);

    // одиночный rvalue-ctor только для не-void
    edge_t(node_iterator, node_iterator, data_storage_t<TedgeData> &&)
        requires(!std::is_void_v<TedgeData>);

    edge_t(const edge_t &) = default;
    edge_t(edge_t &&) = default;
    edge_t &operator=(const edge_t &) = default;
    edge_t &operator=(edge_t &&) = default;

    bool operator==(const edge_t &) const noexcept;
    node_iterator start() noexcept { return _start; }
    node_iterator end() noexcept { return _end; }

    node_const_iterator start() const noexcept { return _start; }
    node_const_iterator end() const noexcept { return _end; }

    data_storage_t<TedgeData> &data() noexcept
        requires(!std::is_void_v<TedgeData>)
    {
        return _data;
    }
    const data_storage_t<TedgeData> &data() const noexcept
        requires(!std::is_void_v<TedgeData>)
    {
        return _data;
    }

   private:
    friend class ograph_t;

    node_iterator _start;
    node_iterator _end;
    // для void — empty_data_t
    data_storage_t<TedgeData> _data;
};

template <data_type TnodeData, data_type TedgeData>
class ograph_t<TnodeData, TedgeData>::node_t {
   public:
    template <class... Args>
        requires std::constructible_from<data_storage_t<TnodeData>, Args...>
    node_t(Args &&...args) : _data(std::forward<Args>(args)...) {}

    // одиночный rvalue-ctor имеет смысл только для не-void
    node_t(data_storage_t<TnodeData> &&data)
        requires(!std::is_void_v<TnodeData>)
        : _data(std::move(data)) {}

    node_t(const node_t &) = default;
    node_t(node_t &&) = default;

    node_t &operator=(const node_t &) = default;
    node_t &operator=(node_t &&) = default;

    bool operator==(const node_t &) const noexcept;

    auto edges_out() {
        return _edges_out | std::views::transform([](edge_iterator e) {
                   return e;
               });  // views_transform для единства интерфейса с константной
                    // версией
    }

    auto edges_out() const {
        return _edges_out | std::views::transform([](edge_iterator e) {
                   return edge_const_iterator(e);
               });
    }

    auto edges_in() {
        return _edges_in | std::views::transform([](edge_iterator e) {
                   return e;
               });  // views_transform для единства интерфейса с константной
                    // версией
    }

    auto edges_in() const {
        return _edges_in | std::views::transform([](edge_iterator e) {
                   return edge_const_iterator(e);
               });
    }
    void add_edge_in(edge_iterator it) noexcept { _edges_in.emplace_back(it); }
    void add_edge_out(edge_iterator it) noexcept {
        _edges_out.emplace_back(it);
    }

    data_storage_t<TnodeData> &data() noexcept
        requires(!std::is_void_v<TnodeData>)
    {
        return _data;
    }
    const data_storage_t<TnodeData> &data() const noexcept
        requires(!std::is_void_v<TnodeData>)
    {
        return _data;
    }

   private:
    friend class ograph_t;

    data_storage_t<TnodeData> _data;
    std::vector<edge_iterator> _edges_in;
    std::vector<edge_iterator> _edges_out;
};

struct BFS {};
struct DFS {};
struct Forward {};
struct Backward {};
enum ControlStatus { Stop, Continue };
// универсальный хешер итераторов по адресу элемента
struct iterator_address_hash {
    template <class It>
    std::size_t operator()(const It &it) const noexcept {
        return std::hash<const void *>{}(static_cast<const void *>(&*it));
    }
};

template <data_type TnodeData, data_type TedgeData>
template <class Strategy, class Direction, class Visitor, class NodeIt>
void ograph_t<TnodeData, TedgeData>::traverse_impl(NodeIt start, Visitor &&v) {
    std::deque<NodeIt> q;
    std::unordered_set<NodeIt, iterator_address_hash> processed_n;

    q.push_back(start);
    processed_n.emplace(start);

    while (!q.empty()) {
        NodeIt curr = q.front();
        q.pop_front();

        if constexpr (requires {
                          { v.visit_node(curr) } -> std::same_as<ControlStatus>;
                      }) {
            if (v.visit_node(curr) == ControlStatus::Stop) return;
        }

        if constexpr (std::is_same_v<Direction, Backward>) {
            auto edges = curr->edges_in();
            for (auto e : edges) {
                if constexpr (requires {
                                  {
                                      v.visit_edge(e)
                                  } -> std::same_as<ControlStatus>;
                              }) {
                    if (v.visit_edge(e) == ControlStatus::Stop) return;
                }

                auto next = e->start();  // предшественник
                if (!processed_n.contains(next)) {
                    processed_n.emplace(next);
                    if constexpr (std::is_same_v<Strategy, BFS>)
                        q.push_back(next);
                    else
                        q.push_front(next);
                }
            }
        } else {
            auto edges = curr->edges_out();
            for (auto e : edges) {
                if constexpr (requires {
                                  {
                                      v.visit_edge(e)
                                  } -> std::same_as<ControlStatus>;
                              }) {
                    if (v.visit_edge(e) == ControlStatus::Stop) return;
                }

                auto next = e->end();  // потомок
                if (!processed_n.contains(next)) {
                    processed_n.emplace(next);
                    if constexpr (std::is_same_v<Strategy, BFS>)
                        q.push_back(next);
                    else
                        q.push_front(next);
                }
            }
        }
    }
}
template <data_type TnodeData, data_type TedgeData>
template <class Strategy, class Direction, class Visitor>
void ograph_t<TnodeData, TedgeData>::traverse(node_iterator start,
                                              Visitor &&v) {
    traverse_impl<Strategy, Direction>(start, std::forward<Visitor>(v));
}

template <data_type TnodeData, data_type TedgeData>
template <class Strategy, class Direction, class Visitor>
void ograph_t<TnodeData, TedgeData>::traverse(node_const_iterator start,
                                              Visitor &&v) const {
    traverse_impl<Strategy, Direction>(start, std::forward<Visitor>(v));
}

template <data_type TnodeData, data_type TedgeData>
template <class... Args>
    requires std::constructible_from<data_storage_t<TedgeData>, Args...>
ograph_t<TnodeData, TedgeData>::edge_t::edge_t(node_iterator start,
                                               node_iterator end,
                                               Args &&...args)
    : _start(start), _end(end), _data(std::forward<Args>(args)...) {}

template <data_type TnodeData, data_type TedgeData>
ograph_t<TnodeData, TedgeData>::edge_t::edge_t(node_iterator start,
                                               node_iterator end,
                                               data_storage_t<TedgeData> &&data)
    requires(!std::is_void_v<TedgeData>)
    : _start(start), _end(end), _data(std::move(data)) {}

template <data_type TnodeData, data_type TedgeData>
bool ograph_t<TnodeData, TedgeData>::node_t::operator==(
    const node_t &oth) const noexcept {
    return _data == oth._data;
}

template <data_type TnodeData, data_type TedgeData>
bool ograph_t<TnodeData, TedgeData>::edge_t::operator==(
    const edge_t &oth) const noexcept {
    return _data == oth._data && *_start == *oth._start && *_end == *oth._end;
}

template <data_type TnodeData, data_type TedgeData>
bool ograph_t<TnodeData, TedgeData>::operator==(
    const ograph_t &oth) const noexcept {
    return _edges == oth._edges && _nodes == oth._nodes;
}
template <data_type TnodeData, data_type TedgeData>
ograph_t<TnodeData, TedgeData>::node_iterator
ograph_t<TnodeData, TedgeData>::begin() noexcept {
    return _nodes.begin();
}

template <data_type TnodeData, data_type TedgeData>
ograph_t<TnodeData, TedgeData>::node_iterator
ograph_t<TnodeData, TedgeData>::end() noexcept {
    return _nodes.end();
}

template <data_type TnodeData, data_type TedgeData>
ograph_t<TnodeData, TedgeData>::node_const_iterator
ograph_t<TnodeData, TedgeData>::begin() const noexcept {
    return _nodes.begin();
}

template <data_type TnodeData, data_type TedgeData>
ograph_t<TnodeData, TedgeData>::node_const_iterator
ograph_t<TnodeData, TedgeData>::end() const noexcept {
    return _nodes.end();
}

template <data_type TnodeData, data_type TedgeData>
template <class... Args>
    requires std::constructible_from<data_storage_t<TnodeData>, Args...>
ograph_t<TnodeData, TedgeData>::node_iterator
ograph_t<TnodeData, TedgeData>::add_node(Args &&...args) noexcept {
    return _nodes.emplace(_nodes.end(), std::forward<Args>(args)...);
}

template <data_type TnodeData, data_type TedgeData>
template <class... Args>
    requires std::constructible_from<data_storage_t<TedgeData>, Args...>
ograph_t<TnodeData, TedgeData>::edge_iterator
ograph_t<TnodeData, TedgeData>::add_edge(node_iterator start, node_iterator end,
                                         Args &&...args) noexcept {
    auto it = _edges.emplace(_edges.end(),
                             start, end, std::forward<Args>(args)...);
    start->add_edge_out(it);
    end->add_edge_in(it);
    return it;
}

template <data_type TnodeData, data_type TedgeData>
void ograph_t<TnodeData, TedgeData>::validate() const {
    std::unordered_set<edge_const_iterator, iterator_address_hash> real_edges;
    for (auto it = _edges.begin(); it != _edges.end(); ++it)
        real_edges.emplace(it);
    for (auto n_it = _nodes.begin(); n_it != _nodes.end(); n_it++) {
        std::unordered_set<edge_const_iterator, iterator_address_hash> marked;
        for (auto e_it :
             n_it->edges_in()) {  // цикл по входящим рёбрам. Проверяем что
                                  // ребро существует, не дублировано и реально
                                  // относится к этому узлу
            if (!real_edges.contains(e_it))
                throw std::runtime_error(
                    "Node contains invalid iterator. input Edge doesn't exist");
            if (e_it->end() != n_it)
                throw std::runtime_error(
                    "One of node's input edges doesn't refer to node as it's "
                    "end");
            if (marked.contains(e_it))
                throw std::runtime_error(
                    "One of node's edges is duplicated fisically (same "
                    "edge_iterator in input edges)");
            marked.emplace(e_it);
        }
        marked.clear();
        for (auto e_it : n_it->edges_out()) {
            if (!real_edges.contains(e_it))
                throw std::runtime_error(
                    "Node contains invalid iterator. output Edge doesn't "
                    "exist");
            if (e_it->start() != n_it)
                throw std::runtime_error(
                    "One of node's output edges doesn't refer to node as it's "
                    "start");
            if (marked.contains(e_it))
                throw std::runtime_error(
                    "One of node's edges is duplicated fisically (same "
                    "edge_iterator in output edges)");
            marked.emplace(e_it);
        }
    }

}

template <data_type TnodeData, data_type TedgeData>
template <class Visitor>
    requires(!std::is_void_v<TnodeData>) &&
            std::is_void_v<std::invoke_result_t<Visitor, TnodeData &>>
void ograph_t<TnodeData, TedgeData>::visit_nodes(Visitor &&visit) {
    for (auto &node : _nodes) visit(node._data);
}

template <data_type TnodeData, data_type TedgeData>
template <class Visitor>
    requires(!std::is_void_v<TedgeData>) &&
            std::is_void_v<std::invoke_result_t<Visitor, TedgeData &>>
void ograph_t<TnodeData, TedgeData>::visit_edges(Visitor &&visit) {
    for (auto &edge : _edges) visit(edge._data);
}

template <data_type TnodeData, data_type TedgeData>
template <class Visitor>
    requires(!std::is_void_v<TnodeData>) &&
            std::is_void_v<std::invoke_result_t<Visitor, const TnodeData &>>
void ograph_t<TnodeData, TedgeData>::visit_nodes(Visitor &&visit) const {
    for (const auto &node : _nodes) visit(node.data());
}

template <data_type TnodeData, data_type TedgeData>
template <class Visitor>
    requires(!std::is_void_v<TedgeData>) &&
            std::is_void_v<std::invoke_result_t<Visitor, const TedgeData &>>
void ograph_t<TnodeData, TedgeData>::visit_edges(Visitor &&visit) const {
    for (const auto &edge : _edges) visit(edge.data());
}

struct In {};
struct Out {};
template <data_type TnodeData, data_type TedgeData>
template <class Dir>
void ograph_t<TnodeData, TedgeData>::erase_edges(
    std::vector<edge_iterator> &edges) {
    for (auto e : edges) {
        if constexpr (std::is_same_v<Dir, In>) {
            auto &neighbor_outs = e->_start->_edges_out;
            neighbor_outs.erase(std::ranges::find(neighbor_outs, e));
        } else {
            auto &neighbor_ins = e->_end->_edges_in;
            neighbor_ins.erase(std::ranges::find(neighbor_ins, e));
        }
        _edges.erase(e);
    }
}

template <data_type TnodeData, data_type TedgeData>
void ograph_t<TnodeData, TedgeData>::erase(
    ograph_t<TnodeData, TedgeData>::node_iterator node_it) noexcept {
    erase_edges<Out>(node_it->_edges_out);
    erase_edges<In>(node_it->_edges_in);
    _nodes.erase(node_it);
}

template <data_type TnodeData, data_type TedgeData>
void ograph_t<TnodeData, TedgeData>::erase(
    ograph_t<TnodeData, TedgeData>::edge_iterator edge_it) noexcept {
    auto &out = edge_it->_start->_edges_out;
    auto &in = edge_it->_end->_edges_in;
    out.erase(std::ranges::find(out, edge_it));
    in.erase(std::ranges::find(in, edge_it));
    _edges.erase(edge_it);
}

template <data_type TnodeData, data_type TedgeData>
void ograph_t<TnodeData, TedgeData>::set_start(
    edge_iterator e, node_iterator new_start) noexcept {
    if (e->_start == new_start) {
        return;
    }
    // убрать дугу из списка исходящих у старого предка
    auto &old_out = e->_start->_edges_out;
    old_out.erase(std::ranges::find(old_out, e));

    // добавить дугу в список исходящих у нового предка
    new_start->add_edge_out(e);
    e->_start = new_start;
}

template <data_type TnodeData, data_type TedgeData>
void ograph_t<TnodeData, TedgeData>::set_end(edge_iterator e,
                                             node_iterator new_end) noexcept {
    if (e->_end == new_end) {
        return;
    }
    // убрать дугу из списка входящих у старого потомка
    auto &old_in = e->_end->_edges_in;
    old_in.erase(std::ranges::find(old_in, e));

    // добавить дугу в список входящих у нового потомка
    new_end->add_edge_in(e);
    e->_end = new_end;
}
template <data_type TnodeData, data_type TedgeData>
template <class NodeFormatter, class EdgeFormatter>
    requires(!std::is_void_v<TnodeData>) && (!std::is_void_v<TedgeData>) &&
            std::invocable<NodeFormatter, const TnodeData &> &&
            std::convertible_to<
                std::invoke_result_t<NodeFormatter, const TnodeData &>,
                typename ograph_t<TnodeData,
                                  TedgeData>::graphviz_node_descriptor_t> &&
            std::invocable<EdgeFormatter, const TedgeData &> &&
            std::convertible_to<
                std::invoke_result_t<EdgeFormatter, const TedgeData &>,
                typename ograph_t<TnodeData,
                                  TedgeData>::graphviz_edge_descriptor_t>
void ograph_t<TnodeData, TedgeData>::write_dot(std::ostream &os,
                                               NodeFormatter n_fmt,
                                               EdgeFormatter e_fmt) const {
    // Экранирование для DOT: слеши, кавычки, переводы строк/табов.
    auto escape = [](const std::string &s) {
        std::string r;
        r.reserve(s.size() + s.size() / 4);
        for (char c : s) {
            switch (c) {
                case '\\':
                    r += "\\\\";
                    break;
                case '"':
                    r += "\\\"";
                    break;
                case '\n':
                    r += "\\n";
                    break;
                case '\r':
                    r += "\\r";
                    break;
                case '\t':
                    r += "\\t";
                    break;
                default:
                    r += c;
                    break;
            }
        }
        return r;
    };

    // Печатает набор атрибутов в виде key1="v1", key2="v2", ...
    // Порядок сохраняется тем, каким его вернул пользовательский formatter.
    auto put_attrs = [&](const auto &attrs) {
        bool first = true;
        for (const auto &[key, value] : attrs) {
            if (!first) os << ", ";
            first = false;
            os << key << "=\"" << escape(value) << "\"";
        }
    };

    os << "digraph G {\n";

    // Итераторы std::list стабильны, поэтому &*it — надёжный ключ.
    std::map<const node_t *, std::size_t> ids;
    std::size_t next_id = 0;

    for (auto it = _nodes.begin(); it != _nodes.end(); ++it, ++next_id) {
        ids.emplace(&*it, next_id);
        os << "    n" << next_id << " [";
        put_attrs(n_fmt(it->data()));
        os << "];\n";
    }

    for (auto it = _edges.begin(); it != _edges.end(); ++it) {
        const node_t *from = &*it->start();
        const node_t *to = &*it->end();

        auto fit = ids.find(from);
        auto tit = ids.find(to);
        if (fit == ids.end() || tit == ids.end()) {
            throw std::runtime_error(
                "write_dot: edge endpoint is not present in this graph");
        }

        os << "    n" << fit->second << " -> n" << tit->second << " [";
        put_attrs(e_fmt(it->data()));
        os << "];\n";
    }

    os << "}\n";
}
}  // namespace ograph
