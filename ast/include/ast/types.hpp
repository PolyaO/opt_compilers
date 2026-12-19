#pragma once

#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ast::types {

enum class NodeCategory { Expr, Stmt };

namespace detail {

template <std::size_t N>
inline std::string
edge_name_from(int data, const std::array<std::string_view, N> &names) {
    auto invalid = [data]() -> std::string {
        throw std::runtime_error(std::format("invalid edge index {}", data));
    };

    if (data < 0) return invalid();

    if constexpr (N == 0) {
        if (data == 0) return {};
        return invalid();
    } else {
        const std::string_view last = names[N - 1];
        const bool has_prefix = !last.empty() && last.back() == '0';
        const int total = names.size();
        const int n_fixed = has_prefix ? total - 1 : total;

        if (data < n_fixed) return std::string(names[data]);
        if (!has_prefix) return invalid();

        const std::string_view prefix = last.substr(0, last.size() - 1);
        return std::string(prefix) + std::to_string(data - n_fixed);
    }
}

} // namespace detail

template <typename Derived> struct node_with_edges {
    std::string edge_name(int data) const {
        return detail::edge_name_from(data, Derived::edge_names);
    }
};

template <typename T>
inline constexpr bool is_expr_v =
    requires { T::category; } && T::category == NodeCategory::Expr;

struct Root : node_with_edges<Root> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 1> edge_names{"stmt0"};

    std::string repr() const { return "root_node"; }
};

struct StringLiteral : node_with_edges<StringLiteral> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 0> edge_names{};

    std::string value;
    explicit StringLiteral(std::string_view sv);

    std::string repr() const { return "\"" + value + "\""; }
};

struct Literal : node_with_edges<Literal> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 0> edge_names{};

    uint64_t value = 0;
    uint8_t size = 4;
    bool is_signed = true;

    // Source literal metadata used by semantic analysis.
    bool unsuffixed = false;
    bool out_of_range = false;
    bool is_char = false;
    uint64_t raw_value = 0;

    explicit Literal(std::string_view sv);
    Literal(uint64_t val, uint8_t sz, bool s) :
        value(val), size(sz), is_signed(s) {}

    Literal apply(std::string_view op, const Literal &other) const;
    Literal apply(std::string_view op) const;

    static uint64_t mask_for_size(uint8_t sz);
    static int64_t sign_extend(uint64_t v, uint8_t sz);
    static uint64_t convert_to(
        uint64_t val,
        uint8_t from_size,
        bool from_signed,
        uint8_t to_size,
        bool to_signed
    );
    Literal convert_to(uint8_t to_size, bool to_signed) const;
    bool is_safely_convertible(uint8_t size, bool is_signed) const;

    template <typename IntT> operator IntT() const { return value; }

    std::string repr() const {
        return std::format(
            "{}: {}[{}]",
            is_signed ? "signed" : "unsigned",
            is_signed ? (int64_t)value : (uint64_t)value,
            size
        );
    }
};

struct ID : node_with_edges<ID> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 0> edge_names{};

    std::string name;
    explicit ID(std::string_view sv) : name(sv) {}

    std::string repr() const { return "id: " + name; }
};

struct Subscript : node_with_edges<Subscript> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 2> edge_names{"value", "idx"};
    enum Edge : int { VALUE = 0, IDX = 1 };

    std::string repr() const { return "subscript"; }
};

struct Deref : node_with_edges<Deref> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 1> edge_names{"base"};
    enum Edge : int { BASE = 0 };

    std::string repr() const { return "deref"; }
};

struct Addr : node_with_edges<Addr> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 0> edge_names{};

    std::string repr() const { return "addr"; }
};

struct Get : node_with_edges<Get> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 1> edge_names{"base"};
    enum Edge : int { BASE = 0 };

    std::string name;
    explicit Get(std::string_view sv) : name(sv) {}

    std::string repr() const { return "get: " + name; }
};

struct SizeOf : node_with_edges<SizeOf> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 1> edge_names{"of"};
    enum Edge : int { OF = 0 };

    std::string repr() const { return "sizeof"; }
};

struct Initializer : node_with_edges<Initializer> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 1> edge_names{"expr0"};

    std::string repr() const { return "init_list"; }
};

struct BinaryOp : node_with_edges<BinaryOp> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 2> edge_names{
        "left", "right"
    };
    enum Edge : int { LEFT = 0, RIGHT = 1 };

    std::string op;
    explicit BinaryOp(std::string_view sv) : op(sv) {}

    std::string repr() const { return "binary " + op; }
};

struct UnaryOp : node_with_edges<UnaryOp> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 1> edge_names{"arg"};
    enum Edge : int { ARG = 0 };

    std::string op;
    explicit UnaryOp(std::string_view sv) : op(sv) {}

    std::string repr() const { return "unary: " + op; }
};

struct TypeSpec : node_with_edges<TypeSpec> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 1> edge_names{"dim0"};

    std::string name;
    bool is_const = false;

    explicit TypeSpec(std::string_view sv) : name(sv) {}

    constexpr void add_const() noexcept { is_const = true; }

    std::string repr() const {
        if (is_const) return "const " + name;
        return name;
    }
};

struct CallSign : node_with_edges<CallSign> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 1> edge_names{"arg0"};

    std::string repr() const { return "call_types"; }
};

struct Ptr : node_with_edges<Ptr> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 0> edge_names{};

    bool is_const = false;
    explicit Ptr(bool c = false) : is_const(c) {}

    std::string repr() const { return "ptr"; }
};

struct Arr : node_with_edges<Arr> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 1> edge_names{"size"};
    enum Edge : int { SIZE = 0 };

    std::string repr() const { return "arr"; }
};

struct Cast : node_with_edges<Cast> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 2> edge_names{
        "type", "value"
    };
    enum Edge : int { TYPE = 0, VALUE = 1 };

    std::string repr() const { return "cast"; }
};

struct Declare : node_with_edges<Declare> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 1> edge_names{"type"};
    enum Edge : int { TYPE = 0 };

    std::string name;
    explicit Declare(std::string_view sv) : name(sv) {}

    std::string repr() const { return "declare: " + name; }
};

struct Assign : node_with_edges<Assign> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 2> edge_names{
        "left", "right"
    };
    enum Edge : int { LEFT = 0, RIGHT = 1 };

    std::string op;

    Assign() = default;
    explicit Assign(std::string_view o) : op(o) {}

    std::string repr() const { return op.empty() ? "=" : op; }
};

struct Function : node_with_edges<Function> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 3> edge_names{
        "decl", "body", "arg0"
    };
    enum Edge : int { DECL = 0, BODY = 1, ARG0 = 2 };

    std::string repr() const { return "function"; }
};

struct Structure : node_with_edges<Structure> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 2> edge_names{
        "type", "field0"
    };
    enum Edge : int { TYPE = 0, FIELD0 = 1 };

    bool has_body = false;
    std::string repr() const { return "struct"; }
};

struct Block : node_with_edges<Block> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 1> edge_names{"stmt0"};

    std::string repr() const { return "block"; }
};

struct If : node_with_edges<If> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 3> edge_names{
        "cond", "if_stmt", "else_stmt"
    };
    enum Edge : int { COND = 0, IF_STMT = 1, ELSE_STMT = 2 };

    std::string repr() const { return "if"; }
};

struct For : node_with_edges<For> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 4> edge_names{
        "init", "cond", "step", "stmt"
    };
    enum Edge : int { INIT = 0, COND = 1, STEP = 2, STMT = 3 };

    std::string repr() const { return "for"; }
};

struct ForInit : node_with_edges<ForInit> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 1> edge_names{"stmt0"};

    std::string repr() const { return "init"; }
};

struct ForStep : node_with_edges<ForStep> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 1> edge_names{"stmt0"};

    std::string repr() const { return "step"; }
};

struct Return : node_with_edges<Return> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 0> edge_names{};

    std::string repr() const { return "return"; }
};

struct Call : node_with_edges<Call> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 2> edge_names{"expr", "arg0"};
    enum Edge : int { EXPR = 0, ARG0 = 1 };

    std::string repr() const { return "call"; }
};

struct Macro : node_with_edges<Macro> {
    static constexpr NodeCategory category = NodeCategory::Expr;
    static constexpr std::array<std::string_view, 1> edge_names{"arg0"};
    enum Edge : int { ARG0 = 0 };

    std::string name;
    explicit Macro(std::string_view sv) : name(sv) {}

    std::string repr() const { return "#" + name; }
};

struct Break : node_with_edges<Break> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 0> edge_names{};

    std::string repr() const { return "break"; }
};

struct Continue : node_with_edges<Continue> {
    static constexpr NodeCategory category = NodeCategory::Stmt;
    static constexpr std::array<std::string_view, 0> edge_names{};

    std::string repr() const { return "continue"; }
};

} // namespace ast::types
