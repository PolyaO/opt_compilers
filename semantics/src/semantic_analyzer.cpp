#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "ast/ast.hpp"
#include "ast/types.hpp"
#include "semantics/semantic_analyzer.hpp"
#include "semantics/type_info.hpp"

namespace semantics {

using namespace ast::types;
using ast::source_location;
using semantics::type_info;

namespace {

bool is_comparison(std::string_view op) {
    return op == "==" || op == "!=" || op == "<" || op == ">" || op == "<="
        || op == ">=";
}

bool is_arithmetic(std::string_view op) {
    return op == "+" || op == "-" || op == "*" || op == "/" || op == "%";
}

bool is_bitwise(std::string_view op) {
    return op == "&" || op == "|" || op == "^";
}

bool is_shift(std::string_view op) { return op == "<<" || op == ">>"; }

bool is_logical(std::string_view op) { return op == "&&" || op == "||"; }

} // namespace

SemanticAnalyzer::SemanticAnalyzer(ast::Ast &ast) :
    ast_(ast), tb_(ast.type_table()) {}

std::optional<SemanticAnalyzer::node>
SemanticAnalyzer::find_child(node parent, int label) {
    for (auto edge : parent->edges_out()) {
        if (edge->data().label == label) return edge->end();
    }
    return std::nullopt;
}

SemanticAnalyzer::node SemanticAnalyzer::require_child(node parent, int label) {
    auto result = find_child(parent, label);
    if (!result.has_value())
        throw std::runtime_error("semantic: missing required child edge");
    return *result;
}

std::optional<SemanticAnalyzer::Symbol>
SemanticAnalyzer::lookup_symbol(const std::string &name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return found->second;
    }
    return std::nullopt;
}

bool SemanticAnalyzer::declare_symbol(
    const std::string &name, Symbol symbol, const source_location &loc
) {
    if (scopes_.empty()) scopes_.emplace_back();
    auto &scope = scopes_.back();
    if (scope.contains(name)) {
        add_error("redefinition of '" + name + "'", loc);
        return false;
    }
    scope.emplace(name, std::move(symbol));
    return true;
}

void SemanticAnalyzer::add_error(
    std::string message, const source_location &loc
) {
    for (const auto &error : errors_) {
        if (error.message == message
            && error.location.begin.line == loc.begin.line
            && error.location.begin.column == loc.begin.column)
            return;
    }
    errors_.push_back(SemanticError{std::move(message), loc});
}

bool SemanticAnalyzer::types_equal_exact(const Type &a, const Type &b) const {
    if (a.type_id != b.type_id) return false;
    if (a._is_const != b._is_const) return false;
    if (a.mods.size() != b.mods.size()) return false;
    for (size_t i = 0; i < a.mods.size(); ++i) {
        if (a.mods[i].kind != b.mods[i].kind) return false;
        if (a.mods[i].count != b.mods[i].count) return false;
        if (a.mods[i].is_const != b.mods[i].is_const) return false;
    }
    return true;
}

bool SemanticAnalyzer::types_equal_ignore_const(
    const Type &a, const Type &b
) const {
    if (a.type_id != b.type_id) return false;
    if (a.mods.size() != b.mods.size()) return false;
    for (size_t i = 0; i < a.mods.size(); ++i) {
        if (a.mods[i].kind != b.mods[i].kind) return false;
        if (a.mods[i].count != b.mods[i].count) return false;
    }
    return true;
}

bool SemanticAnalyzer::top_is_const(const Type &type) const {
    if (type.mods.empty()) {
        if (tb_.get(type.type_id).is_function) return true;
        return type._is_const;
    }
    if (type.mods.back().kind == Type::modifier::Kind::Array) {
        Type inner = type;
        inner.mods.pop_back();
        return top_is_const(inner);
    }
    return type.mods.back().is_const;
}

bool SemanticAnalyzer::struct_has_const_field(unsigned type_id) const {
    const type_info &info = tb_.get(type_id);
    for (const auto &field : info.fields) {
        if (has_writable_const(field.type)) return true;
    }
    return false;
}

bool SemanticAnalyzer::aggregate_has_const_field(const Type &type) const {
    if (type.mods.empty()) {
        if (!tb_.get(type.type_id).is_struct) return false;
        return struct_has_const_field(type.type_id);
    }
    if (type.mods.back().kind == Type::modifier::Kind::Array) {
        Type inner = type;
        inner.mods.pop_back();
        return aggregate_has_const_field(inner);
    }
    return false;
}

bool SemanticAnalyzer::has_writable_const(const Type &type) const {
    if (type.mods.empty()) {
        const type_info &info = tb_.get(type.type_id);
        if (info.is_function) return true;
        if (info.is_struct) {
            if (type._is_const) return true;
            return struct_has_const_field(type.type_id);
        }
        return type._is_const;
    }
    if (type.mods.back().kind == Type::modifier::Kind::Array) {
        Type inner = type;
        inner.mods.pop_back();
        return has_writable_const(inner);
    }
    return type.mods.back().is_const;
}

bool SemanticAnalyzer::is_void_pointer(const Type &type) const {
    return type.is_pointer(tb_) && type.pointee_type(tb_).is_void(tb_);
}

bool SemanticAnalyzer::is_array_pointer_like(const Type &type) const {
    return type.is_pointer(tb_) || type.is_array(tb_);
}

bool SemanticAnalyzer::const_safe(const Type &dest, const Type &src) const {
    if (dest.mods.size() != src.mods.size() || dest.type_id != src.type_id)
        return false;

    // The base object position. If the destination is not a pointer/array
    // (mods empty), a const RHS value is ignored for assignment.
    if (dest.mods.empty()) {
        // Top-level const on the source value is ignored.
    } else if (!dest._is_const && src._is_const) {
        return false;
    }

    for (size_t i = 0; i < dest.mods.size(); ++i) {
        const auto &d = dest.mods[i];
        const auto &s = src.mods[i];
        if (d.kind != s.kind) return false;
        if (d.kind == Type::modifier::Kind::Array) continue;
        bool is_top = (i + 1 == dest.mods.size());
        if (is_top) continue; // top-level const of the RHS is ignored
        if (!d.is_const && s.is_const) return false;
    }
    return true;
}

bool SemanticAnalyzer::assignment_compatible(
    const Type &dest_in,
    const Type &src_in,
    bool for_argument,
    std::optional<node> source_expr
) const {
    Type dest = dest_in;
    Type src = src_in;

    if (dest.is_pointer(tb_) && src.is_array(tb_)) src = decay_array(src);

    // void_t * is compatible with every pointer type in both directions.
    if (is_void_pointer(dest) || is_void_pointer(src)) {
        if (!dest.is_pointer(tb_) || !src.is_pointer(tb_)) return false;
        return true;
    }

    if (dest.is_integer(tb_) && src.is_integer(tb_)) {
        if (dest.type_id == src.type_id) return true;

        const type_info &di = tb_.get(dest.type_id);
        const type_info &si = tb_.get(src.type_id);

        // Widening integer conversions are permitted
        if (si.size < di.size) return true;

        // An unsuffixed literal (or a constant folded from one) may be
        // converted when its value is representable in the destination.
        if (source_expr && source_expr.value()->data().is<Literal>()) {
            const Literal &lit = source_expr.value()->data().get<Literal>();
            if (lit.out_of_range) return false;
            if (lit.unsuffixed || lit.is_char)
                return lit.is_safely_convertible(di.size, di.is_signed);
        }
        return false;
    }

    if (!types_equal_ignore_const(dest, src)) return false;

    if (aggregate_has_const_field(dest) || aggregate_has_const_field(src))
        return for_argument;

    return const_safe(dest, src);
}

bool SemanticAnalyzer::is_object_complete_by_value(const Type &type) const {
    Type cur = type;
    while (!cur.mods.empty()) {
        if (cur.mods.back().kind == Type::modifier::Kind::Pointer) return true;
        cur.mods.pop_back();
    }
    const type_info &info = tb_.get(cur.type_id);
    if (info.is_function) return true;
    if (info.is_struct) return info.is_defined;
    return true;
}

bool SemanticAnalyzer::validate_object_type(
    const Type &type,
    bool allow_bare_void,
    bool allow_bare_function,
    const std::string &what,
    const source_location &loc
) {
    if (type.is_void(tb_) && !allow_bare_void) {
        add_error(what + " cannot have type void_t", loc);
        return false;
    }
    if (type.is_function(tb_) && !allow_bare_function) {
        add_error(what + " cannot have a function type", loc);
        return false;
    }
    if (!is_object_complete_by_value(type)) {
        add_error(what + " has an incomplete type", loc);
        return false;
    }
    return true;
}

SemanticAnalyzer::Type
SemanticAnalyzer::builtin_named(std::string_view name) const {
    return Type{.type_id = tb_.get_id(name)};
}

SemanticAnalyzer::Type
SemanticAnalyzer::builtin_integer(uint8_t size, bool is_signed) const {
    const char *name = "int32_t";
    if (size == 1) name = is_signed ? "int8_t" : "uint8_t";
    else if (size == 2) name = is_signed ? "int16_t" : "uint16_t";
    else if (size == 4) name = is_signed ? "int32_t" : "uint32_t";
    else name = is_signed ? "int64_t" : "uint64_t";
    return builtin_named(name);
}

SemanticAnalyzer::Type SemanticAnalyzer::int32_type() const {
    return builtin_named("int32_t");
}

SemanticAnalyzer::Type SemanticAnalyzer::uint64_type() const {
    return builtin_named("uint64_t");
}

SemanticAnalyzer::Type SemanticAnalyzer::string_type() const {
    Type t = builtin_named("int8_t");
    t._is_const = true;
    return t;
}

SemanticAnalyzer::Type SemanticAnalyzer::decay_array(const Type &type) const {
    if (!type.is_array(tb_)) return type;
    Type result = type.pointee_type(tb_);
    result.insert_pointer(false);
    return result;
}

SemanticAnalyzer::Type SemanticAnalyzer::make_function_type(
    const Type &return_type, const std::vector<Type> &params
) {
    for (unsigned i = 0; i < tb_.size(); ++i) {
        const type_info &info = tb_.get(i);
        if (!info.is_function) continue;
        if (!types_equal_exact(info.return_type, return_type)) continue;
        if (info.fields.size() != params.size()) continue;
        bool same = true;
        for (size_t j = 0; j < params.size(); ++j) {
            if (!types_equal_exact(info.fields[j].type, params[j])) {
                same = false;
                break;
            }
        }
        if (same) return Type{.type_id = i};
    }

    std::string fn_name = "$fn_" + std::to_string(tb_.size());
    type_info info;
    info.name = fn_name;
    info.return_type = return_type;
    info.is_function = true;
    info.is_defined = true;
    info.size = 0;
    info.align = 1;
    for (const Type &param : params) {
        type_info::field f;
        f.type = param;
        f.name = "";
        info.fields.push_back(std::move(f));
    }
    unsigned id = tb_.insert_type(std::move(info));
    return Type{.type_id = id};
}

uint8_t SemanticAnalyzer::pointer_size() const { return sizeof(void *); }

std::optional<SemanticAnalyzer::Type>
SemanticAnalyzer::resolve_type_node(node type_spec, bool allow_bare_function) {
    if (!type_spec->data().is<TypeSpec>()) return std::nullopt;
    auto &spec = type_spec->data().get<TypeSpec>();

    if (!tb_.has_type(spec.name)) {
        add_error("unknown type '" + spec.name + "'", type_spec->data().loc);
        return std::nullopt;
    }

    Type current = builtin_named(spec.name);
    current._is_const = spec.is_const;

    auto modifier_edges = [&]() {
        std::vector<node> mods;
        for (auto edge : type_spec->edges_out()) mods.push_back(edge->end());
        return mods;
    };

    for (node mod : modifier_edges()) {
        if (mod->data().is<Ptr>()) {
            const auto &ptr = mod->data().get<Ptr>();
            current.insert_pointer(ptr.is_const);
            mod->data().type = current;
        } else if (mod->data().is<Arr>()) {
            if (current.is_void(tb_)) {
                add_error(
                    "array element cannot have type void_t", mod->data().loc
                );
                return std::nullopt;
            }
            if (current.is_function(tb_)) {
                add_error(
                    "array of function types is not allowed", mod->data().loc
                );
                return std::nullopt;
            }

            auto size_node = find_child(mod, Arr::SIZE);
            if (!size_node.has_value()) {
                add_error("array size is missing", mod->data().loc);
                return std::nullopt;
            }

            auto size_type = check_expr(*size_node);
            if (!size_type.has_value()) return std::nullopt;
            if (!size_type->is_integer(tb_)) {
                add_error(
                    "array size must have an integer type",
                    (*size_node)->data().loc
                );
                return std::nullopt;
            }

            ConstEval value = eval_const(*size_node);
            if (value.status == ConstStatus::Error) return std::nullopt;
            if (value.status != ConstStatus::Value
                || !value.value.has_value()) {
                add_error(
                    "array size must be a constant expression",
                    (*size_node)->data().loc
                );
                return std::nullopt;
            }

            const Literal &lit = *value.value;
            bool positive = true;
            uint64_t count = lit.value & Literal::mask_for_size(lit.size);
            if (lit.is_signed) {
                int64_t sv = Literal::sign_extend(lit.value, lit.size);
                if (sv <= 0) {
                    positive = false;
                } else {
                    count = sv;
                }
            } else if (count == 0) {
                positive = false;
            }
            if (!positive) {
                add_error(
                    "array size must be a positive constant",
                    (*size_node)->data().loc
                );
                return std::nullopt;
            }

            size_t base_size = current.size_of(tb_);
            if ((base_size != 0
                 && count > std::numeric_limits<size_t>::max() / base_size)
                || count > (1ULL << 48)) {
                add_error(
                    "array size does not fit into memory",
                    (*size_node)->data().loc
                );
                return std::nullopt;
            }

            current.insert_array(count);
            mod->data().type = current;
        } else if (mod->data().is<CallSign>()) {
            if (current.is_function(tb_)) {
                add_error(
                    "a function type cannot return a function type",
                    mod->data().loc
                );
                return std::nullopt;
            }
            std::vector<Type> params;
            for (auto edge : mod->edges_out()) {
                node param_spec = edge->end();
                if (!param_spec->data().is<TypeSpec>()) continue;
                auto param_type = check_type_spec(param_spec);
                if (!param_type.has_value()) return std::nullopt;
                Type pt = *param_type;
                if (pt.is_void(tb_)) {
                    add_error(
                        "parameter cannot have type void_t",
                        param_spec->data().loc
                    );
                    return std::nullopt;
                }
                if (pt.is_function(tb_)) {
                    add_error(
                        "parameter cannot have a function type",
                        param_spec->data().loc
                    );
                    return std::nullopt;
                }
                if (!is_object_complete_by_value(pt)) {
                    add_error(
                        "parameter has an incomplete type",
                        param_spec->data().loc
                    );
                    return std::nullopt;
                }
                if (pt.is_array(tb_)) pt = decay_array(pt);
                params.push_back(pt);
            }
            current = make_function_type(current, params);
            mod->data().type = current;
        }
    }

    type_spec->data().type = current;
    (void)allow_bare_function;
    return current;
}

std::optional<SemanticAnalyzer::Type>
SemanticAnalyzer::check_type_spec(node type_spec) {
    return resolve_type_node(type_spec, true);
}

SemanticAnalyzer::ConstEval SemanticAnalyzer::eval_const(node expression) {
    auto fail = [&](const std::string &message, const source_location &loc) {
        add_error(message, loc);
        return ConstEval{ConstStatus::Error, std::nullopt};
    };

    auto apply_error = [&](const std::exception &error,
                           const source_location &loc) {
        std::string what = error.what();
        if (what == "division by zero") return fail("division by zero", loc);
        if (what == "signed overflow")
            return fail("signed overflow in constant expression", loc);
        if (what == "shift overflow")
            return fail("shift overflow in constant expression", loc);
        return fail("constant expression error: " + what, loc);
    };

    if (expression->data().is<Literal>()) {
        const auto &lit = expression->data().get<Literal>();
        if (lit.out_of_range)
            return fail("integer literal out of range", expression->data().loc);

        std::optional<Literal> value;
        value.emplace(lit);
        return {ConstStatus::Value, value};
    }

    if (expression->data().is<StringLiteral>()) {
        // A string literal is a constant object, but its address is
        // materialized later, during IR lowering.
        return {ConstStatus::Value, std::nullopt};
    }

    if (expression->data().is<SizeOf>()) {
        auto of = find_child(expression, SizeOf::OF);
        if (!of.has_value()) return {};
        if (!(*of)->data().type.has_value()) return {};
        Type t = *(*of)->data().type;
        if (t.is_function(tb_))
            return fail(
                "sizeof cannot be applied to a function type",
                expression->data().loc
            );
        if (!is_object_complete_by_value(t))
            return fail(
                "sizeof cannot be applied to an incomplete type",
                expression->data().loc
            );
        return {ConstStatus::Value, Literal(t.size_of(tb_), 8, false)};
    }

    if (expression->data().is<Addr>()) {
        // Symbol addresses are not treated as constant expressions at the
        // semantic checking stage.
        return {};
    }

    if (expression->data().is<Cast>()) {
        auto value_node = find_child(expression, Cast::VALUE);
        if (!value_node.has_value()) return {};
        if (!expression->data().type.has_value()) return {};
        ConstEval operand = eval_const(*value_node);
        if (operand.status != ConstStatus::Value) return operand;
        if (!operand.value.has_value())
            return {ConstStatus::Value, std::nullopt};
        Type target = *expression->data().type;
        Literal v = *operand.value;
        if (target.is_integer(tb_)) {
            const type_info &ti = tb_.get(target.type_id);
            return {ConstStatus::Value, v.convert_to(ti.size, ti.is_signed)};
        }
        if (target.is_pointer(tb_))
            return {ConstStatus::Value, v.convert_to(pointer_size(), false)};
        return {ConstStatus::Value, std::nullopt};
    }

    if (expression->data().is<UnaryOp>()) {
        auto arg = find_child(expression, UnaryOp::ARG);
        if (!arg.has_value()) return {};
        ConstEval operand = eval_const(*arg);
        if (operand.status != ConstStatus::Value) return operand;
        if (!operand.value.has_value())
            return {ConstStatus::Value, std::nullopt};
        const auto &unary = expression->data().get<UnaryOp>();
        try {
            return {ConstStatus::Value, operand.value->apply(unary.op)};
        } catch (const std::exception &error) {
            return apply_error(error, expression->data().loc);
        }
    }

    if (expression->data().is<BinaryOp>()) {
        const auto &binary = expression->data().get<BinaryOp>();
        auto left = find_child(expression, BinaryOp::LEFT);
        auto right = find_child(expression, BinaryOp::RIGHT);
        if (!left.has_value() || !right.has_value()) return {};

        ConstEval lv = eval_const(*left);
        if (lv.status != ConstStatus::Value) return lv;
        if (binary.op == "&&" || binary.op == "||") {
            if (!lv.value.has_value()) return {};
            uint64_t bits =
                lv.value->value & Literal::mask_for_size(lv.value->size);
            bool lhs_truth = bits != 0;
            bool determined = (binary.op == "&&" && !lhs_truth)
                           || (binary.op == "||" && lhs_truth);
            if (determined) {
                ConstEval rv = eval_const(*right);
                if (rv.status == ConstStatus::NotConstant) return {};
                if (rv.status == ConstStatus::Value && !rv.value.has_value())
                    return {};
                return {
                    ConstStatus::Value,
                    Literal(binary.op == "&&" ? 0ULL : 1ULL, 4, true)
                };
            }
        }

        ConstEval rv = eval_const(*right);
        if (rv.status != ConstStatus::Value) return rv;
        if (!lv.value.has_value() || !rv.value.has_value())
            return {ConstStatus::Value, std::nullopt};
        try {
            return {ConstStatus::Value, lv.value->apply(binary.op, *rv.value)};
        } catch (const std::exception &error) {
            return apply_error(error, expression->data().loc);
        }
    }

    return {};
}

// ---------------------------------------------------------------------------
// Initializers
// ---------------------------------------------------------------------------

bool SemanticAnalyzer::validate_initializer(
    node initializer, const Type &destination, bool is_global
) {
    auto elements = initializer->nodes_out();
    if (!initializer->data().is<Initializer>()) return true;
    initializer->data().type = destination;

    auto validate_scalar_value = [&](node value, const Type &dest_type) {
        auto src = check_expr(value);
        if (!src.has_value()) return false;
        if (!assignment_compatible(dest_type, *src, false, value)) {
            add_error(
                "incompatible type in initializer list", value->data().loc
            );
            return false;
        }
        if (is_global) {
            ConstEval r = eval_const(value);
            if (r.status == ConstStatus::Error) return false;
            if (r.status == ConstStatus::NotConstant) {
                add_error(
                    "initializer element must be a constant expression",
                    value->data().loc
                );
                return false;
            }
        }
        return true;
    };

    if (destination.is_void(tb_) || destination.is_function(tb_)) {
        add_error(
            "cannot initialize an object of function or void type",
            initializer->data().loc
        );
        return false;
    }

    if (destination.is_array(tb_)) {
        std::vector<uint64_t> dims;
        Type base_element = destination;
        while (base_element.is_array(tb_)) {
            dims.push_back(base_element.mods.back().count);
            base_element = base_element.pointee_type(tb_);
        }
        const unsigned array_dims = static_cast<unsigned>(dims.size());

        uint64_t total_capacity = 1;
        for (uint64_t dim : dims) total_capacity *= dim;

        uint64_t consumed = 0;

        auto consume_base_element = [&](node child, bool child_is_init) {
            if (consumed >= total_capacity) {
                add_error("too many initializers for array", child->data().loc);
                return false;
            }
            ++consumed;

            if (child_is_init) {
                if (base_element.is_struct(tb_))
                    return validate_initializer(child, base_element, is_global);
                add_error(
                    "initializer list cannot be used for scalar type",
                    child->data().loc
                );
                return false;
            }
            return validate_scalar_value(child, base_element);
        };

        auto subarray_type = [&](unsigned remaining_dims) {
            Type current = destination;
            unsigned to_pop = array_dims - remaining_dims;
            while (to_pop-- > 0) current = current.pointee_type(tb_);
            return current;
        };

        auto consume_array_list =
            [&](auto &&self, node list_node, unsigned remaining_dims) -> bool {
            list_node->data().type = subarray_type(remaining_dims);

            bool has_initializer = false;
            bool has_expression = false;
            for (node child : list_node->nodes_out()) {
                if (child->data().is<Initializer>()) has_initializer = true;
                else has_expression = true;
            }
            if (remaining_dims > 1 && has_initializer && has_expression) {
                add_error(
                    "mixed flat and nested initializer lists",
                    list_node->data().loc
                );
                return false;
            }

            uint64_t max_children = 0;
            if (has_expression) {
                // Flat form: a list at this level initializes the whole
                // remaining subarray, so its length is bounded by the total
                // capacity of the remaining dimensions.
                uint64_t remaining_capacity = 1;
                size_t first_dim = dims.size() - remaining_dims;
                for (size_t i = first_dim; i < dims.size(); ++i)
                    remaining_capacity *= dims[i];
                max_children = remaining_capacity;
            } else {
                // Nested form: the list itself represents an array at this
                // level, so it cannot have more elements than this
                // dimension.
                max_children = dims[dims.size() - remaining_dims];
            }

            uint64_t list_consumed = 0;
            for (node child : list_node->nodes_out()) {
                if (list_consumed >= max_children) {
                    add_error(
                        "too many initializers for array", child->data().loc
                    );
                    return false;
                }
                ++list_consumed;

                if (child->data().is<Initializer>()) {
                    if (remaining_dims > 1) {
                        if (!self(self, child, remaining_dims - 1))
                            return false;
                    } else if (!consume_base_element(child, true)) {
                        return false;
                    }
                } else if (!consume_base_element(child, false)) {
                    return false;
                }
            }
            return true;
        };

        return consume_array_list(consume_array_list, initializer, array_dims);
    }

    if (destination.is_struct(tb_)) {
        const type_info &info = tb_.get(destination.type_id);
        if (!info.is_defined) {
            add_error(
                "cannot initialize an incomplete struct type",
                initializer->data().loc
            );
            return false;
        }
        if (elements.size() > info.fields.size()) {
            add_error(
                "too many initializers for struct", initializer->data().loc
            );
            return false;
        }
        for (size_t i = 0; i < elements.size() && i < info.fields.size(); ++i) {
            node child = elements[i];
            Type field_type = info.fields[i].type;
            if (child->data().is<Initializer>()) {
                if (field_type.is_array(tb_) || field_type.is_struct(tb_)) {
                    if (!validate_initializer(child, field_type, is_global))
                        return false;
                } else {
                    add_error(
                        "initializer list cannot be used for scalar type",
                        child->data().loc
                    );
                    return false;
                }
            } else if (!validate_scalar_value(child, field_type)) {
                return false;
            }
        }
        return true;
    }

    add_error(
        "initializer list cannot be used for scalar type",
        initializer->data().loc
    );
    return false;
}

// ---------------------------------------------------------------------------
// Declarations and assignments
// ---------------------------------------------------------------------------

std::optional<SemanticAnalyzer::Type> SemanticAnalyzer::check_declaration(
    node declaration_node, std::optional<node> init_node, bool is_global
) {
    if (!declaration_node->data().is<Declare>()) return std::nullopt;
    const auto &decl = declaration_node->data().get<Declare>();
    auto type_child = find_child(declaration_node, Declare::TYPE);
    if (!type_child.has_value()) return std::nullopt;

    auto dest_type = check_type_spec(*type_child);
    if (!dest_type.has_value()) return std::nullopt;

    if (!validate_object_type(
            *dest_type,
            false,
            false,
            "object '" + decl.name + "'",
            declaration_node->data().loc
        ))
        return std::nullopt;

    declaration_node->data().type = *dest_type;

    if (init_node.has_value()) {
        node init = *init_node;
        if (init->data().is<Initializer>()) {
            if (!validate_initializer(init, *dest_type, is_global))
                return std::nullopt;
        } else {
            auto src_type = check_expr(init);
            if (!src_type.has_value()) return std::nullopt;
            if (!assignment_compatible(*dest_type, *src_type, false, init)) {
                add_error(
                    "incompatible types in initialization", init->data().loc
                );
                return std::nullopt;
            }
            if (is_global) {
                ConstEval r = eval_const(init);
                if (r.status == ConstStatus::Error) return std::nullopt;
                if (r.status == ConstStatus::NotConstant) {
                    add_error(
                        "global initializer must be a constant expression",
                        init->data().loc
                    );
                    return std::nullopt;
                }
            }
        }
    }

    Symbol symbol;
    symbol.kind = Symbol::Kind::Variable;
    symbol.type = *dest_type;
    symbol.is_global = is_global;
    if (!declare_symbol(decl.name, symbol, declaration_node->data().loc))
        return std::nullopt;
    return dest_type;
}

std::optional<SemanticAnalyzer::Type>
SemanticAnalyzer::check_assignment(node assign_node) {
    auto left = find_child(assign_node, Assign::LEFT);
    auto right = find_child(assign_node, Assign::RIGHT);
    if (!left.has_value() || !right.has_value()) return std::nullopt;
    if ((*left)->data().is<Declare>()) {
        if (assign_node->data().is<Assign>()
            && !assign_node->data().get<Assign>().op.empty()) {
            add_error(
                "compound assignment cannot declare a variable",
                assign_node->data().loc
            );
            return std::nullopt;
        }
        auto dest = check_declaration(*left, *right, false);
        if (dest.has_value()) {
            assign_node->data().type = *dest;
            (*left)->data().type = *dest;
        }
        return dest;
    }

    const auto &assign = assign_node->data().get<Assign>();
    bool compound = !assign.op.empty();

    // Evaluation order for assignment: RHS first, then LHS.
    if (compound) {
        // Parser stores `lhs op= rhs` as RIGHT = BinaryOp(lhs op rhs).
        auto lhs_type = check_expr(*left);
        if (!lhs_type.has_value()) return std::nullopt;
        auto operation_type = check_expr(*right);
        if (!operation_type.has_value()) return std::nullopt;

        if (!is_lvalue(*left)) {
            add_error("assignment to non-lvalue", (*left)->data().loc);
            return std::nullopt;
        }
        if (has_writable_const(*lhs_type)) {
            add_error("assignment to const object", (*left)->data().loc);
            return std::nullopt;
        }

        if ((*right)->data().is<BinaryOp>()) {
            auto rhs_operand = find_child(*right, BinaryOp::RIGHT);
            if (rhs_operand.has_value()) {
                auto rhs_type = (*rhs_operand)->data().type;
                if (rhs_type.has_value()
                    && !assignment_compatible(
                        *lhs_type, *rhs_type, false, *rhs_operand
                    )) {
                    add_error(
                        "incompatible types in compound assignment",
                        (*left)->data().loc
                    );
                    return std::nullopt;
                }
            }
        }
        assign_node->data().type = *lhs_type;
        return lhs_type;
    }

    // Simple assignment.
    auto rhs_type = check_expr(*right);
    if (!rhs_type.has_value()) return std::nullopt;
    auto lhs_type = check_expr(*left);
    if (!lhs_type.has_value()) return std::nullopt;

    if (!is_lvalue(*left)) {
        add_error("assignment to non-lvalue", (*left)->data().loc);
        return std::nullopt;
    }
    if (has_writable_const(*lhs_type)) {
        add_error("assignment to const object", (*left)->data().loc);
        return std::nullopt;
    }

    node rhs_expr =
        find_child(assign_node, Assign::RIGHT).value_or(assign_node);
    if (!assignment_compatible(*lhs_type, *rhs_type, false, rhs_expr)) {
        add_error("incompatible types in assignment", assign_node->data().loc);
        return std::nullopt;
    }
    assign_node->data().type = *lhs_type;
    return lhs_type;
}

// ---------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------

std::optional<SemanticAnalyzer::Type>
SemanticAnalyzer::check_expr(node expression) {
    if (expression->data().is<Literal>()) {
        const auto &lit = expression->data().get<Literal>();
        if (lit.out_of_range) {
            add_error("integer literal out of range", expression->data().loc);
            return std::nullopt;
        }
        Type t = builtin_integer(lit.size, lit.is_signed);
        expression->data().type = t;
        return t;
    }

    if (expression->data().is<StringLiteral>()) {
        Type t = string_type();
        t.insert_pointer(true); // const int8_t * const
        expression->data().type = t;
        return t;
    }

    if (expression->data().is<ID>()) {
        const auto &id = expression->data().get<ID>();
        auto symbol = lookup_symbol(id.name);
        if (!symbol.has_value()) {
            add_error(
                "use of undeclared identifier '" + id.name + "'",
                expression->data().loc
            );
            return std::nullopt;
        }
        expression->data().type = symbol->type;
        return symbol->type;
    }

    if (expression->data().is<TypeSpec>()) {
        return check_type_spec(expression);
    }

    if (expression->data().is<Declare>()) {
        // A bare declaration without initializer used as an expression
        // (e.g. in statement position).
        auto type_child = find_child(expression, Declare::TYPE);
        if (!type_child.has_value()) return std::nullopt;
        auto t = check_type_spec(*type_child);
        if (!t.has_value()) return std::nullopt;
        const auto &decl = expression->data().get<Declare>();
        if (!validate_object_type(
                *t,
                false,
                false,
                "object '" + decl.name + "'",
                expression->data().loc
            ))
            return std::nullopt;
        expression->data().type = *t;
        Symbol symbol;
        symbol.kind = Symbol::Kind::Variable;
        symbol.type = *t;
        symbol.is_global = false;
        if (!declare_symbol(decl.name, symbol, expression->data().loc))
            return std::nullopt;
        return t;
    }

    if (expression->data().is<Subscript>()) {
        auto base_node = find_child(expression, Subscript::VALUE);
        auto index_node = find_child(expression, Subscript::IDX);
        if (!base_node.has_value() || !index_node.has_value())
            return std::nullopt;
        auto base_type = check_expr(*base_node);
        if (!base_type.has_value()) return std::nullopt;
        auto index_type = check_expr(*index_node);
        if (!index_type.has_value()) return std::nullopt;
        if (!index_type->is_integer(tb_)) {
            add_error(
                "subscript index must have an integer type",
                (*index_node)->data().loc
            );
            return std::nullopt;
        }
        if (!base_type->is_array(tb_) && !base_type->is_pointer(tb_)) {
            add_error(
                "subscripted value is neither an array nor a pointer",
                expression->data().loc
            );
            return std::nullopt;
        }
        Type result = base_type->pointee_type(tb_);
        if (result.is_void(tb_)) {
            add_error(
                "cannot subscript a pointer to void_t", expression->data().loc
            );
            return std::nullopt;
        }
        expression->data().type = result;
        return result;
    }

    if (expression->data().is<Deref>()) {
        auto base_node = find_child(expression, Deref::BASE);
        if (!base_node.has_value()) return std::nullopt;
        auto base_type = check_expr(*base_node);
        if (!base_type.has_value()) return std::nullopt;
        if (!base_type->is_pointer(tb_)) {
            add_error(
                "cannot dereference a non-pointer value", expression->data().loc
            );
            return std::nullopt;
        }
        Type result = base_type->pointee_type(tb_);
        if (result.is_void(tb_)) {
            add_error(
                "cannot dereference a pointer to void_t", expression->data().loc
            );
            return std::nullopt;
        }
        expression->data().type = result;
        return result;
    }

    if (expression->data().is<Addr>()) {
        auto value = find_child(expression, 0);
        if (!value.has_value()) return std::nullopt;
        auto value_type = check_expr(*value);
        if (!value_type.has_value()) return std::nullopt;
        if (!is_lvalue(*value)) {
            add_error(
                "address-of operator requires an lvalue", expression->data().loc
            );
            return std::nullopt;
        }
        Type result = *value_type;
        if (result.is_array(tb_)) {
            // Keep array modifiers and append pointer on the outside.
        }
        result.insert_pointer(false);
        expression->data().type = result;
        return result;
    }

    if (expression->data().is<Get>()) {
        auto base_node = find_child(expression, Get::BASE);
        if (!base_node.has_value()) return std::nullopt;
        auto base_type = check_expr(*base_node);
        if (!base_type.has_value()) return std::nullopt;
        if (!base_type->is_struct(tb_)) {
            add_error(
                "member access requires a struct value", expression->data().loc
            );
            return std::nullopt;
        }
        const type_info &info = tb_.get(base_type->type_id);
        if (!info.is_defined) {
            add_error(
                "member access on an incomplete struct type",
                expression->data().loc
            );
            return std::nullopt;
        }
        const auto &get = expression->data().get<Get>();
        const type_info::field *found = nullptr;
        for (const auto &field : info.fields) {
            if (field.name == get.name) {
                found = &field;
                break;
            }
        }
        if (found == nullptr) {
            add_error(
                "no member named '" + get.name + "' in struct",
                expression->data().loc
            );
            return std::nullopt;
        }
        Type field_type = found->type;
        if (top_is_const(*base_type)) field_type = field_type.as_const(tb_);
        expression->data().type = field_type;
        return field_type;
    }

    if (expression->data().is<SizeOf>()) {
        auto of = find_child(expression, SizeOf::OF);
        if (!of.has_value()) return std::nullopt;
        std::optional<Type> t;
        if ((*of)->data().is<TypeSpec>()) {
            t = check_type_spec(*of);
        } else {
            t = check_expr(*of);
        }
        if (!t.has_value()) return std::nullopt;
        const type_info &info = tb_.get(t->type_id);
        if (t->is_function(tb_)) {
            add_error(
                "sizeof cannot be applied to a function type",
                expression->data().loc
            );
            return std::nullopt;
        }
        if (!is_object_complete_by_value(*t)) {
            add_error(
                "sizeof cannot be applied to an incomplete type",
                expression->data().loc
            );
            return std::nullopt;
        }
        (void)info;
        Type result = uint64_type();
        expression->data().type = result;
        return result;
    }

    if (expression->data().is<Cast>()) {
        auto type_child = find_child(expression, Cast::TYPE);
        auto value = find_child(expression, Cast::VALUE);
        if (!type_child.has_value() || !value.has_value()) return std::nullopt;
        auto target = check_type_spec(*type_child);
        if (!target.has_value()) return std::nullopt;

        if (target->is_void(tb_)) {
            add_error("cast to void_t is not allowed", expression->data().loc);
            return std::nullopt;
        }
        if (target->is_function(tb_)) {
            add_error(
                "cast to a function type is not allowed", expression->data().loc
            );
            return std::nullopt;
        }
        auto source = check_expr(*value);
        if (!source.has_value()) return std::nullopt;

        if (source->is_function(tb_)) {
            add_error(
                "cast from a function type is not allowed",
                expression->data().loc
            );
            return std::nullopt;
        }
        bool target_int = target->is_integer(tb_);
        bool source_int = source->is_integer(tb_);
        bool target_ptr = target->is_pointer(tb_);
        bool source_ptr = source->is_pointer(tb_);
        bool target_arr = target->is_array(tb_);
        bool source_arr = source->is_array(tb_);
        bool target_struct = target->is_struct(tb_);
        bool source_struct = source->is_struct(tb_);

        bool valid = false;
        if (target_int && source_int) valid = true;
        else if (target_ptr && source_ptr) valid = true;
        else if ((target_int && source_ptr) || (target_ptr && source_int))
            valid = true;
        else if (
            target_struct && source_struct && target->type_id == source->type_id
        )
            valid = true;
        else if (target_arr && source_arr) {
            if (target->size_of(tb_) == source->size_of(tb_)) {
                valid = true;
            } else {
                add_error(
                    "cast between arrays must preserve total size",
                    expression->data().loc
                );
                return std::nullopt;
            }
        }
        if (!valid) {
            add_error("invalid cast", expression->data().loc);
            return std::nullopt;
        }

        expression->data().type = *target;
        return target;
    }

    if (expression->data().is<UnaryOp>()) {
        auto arg = find_child(expression, UnaryOp::ARG);
        if (!arg.has_value()) return std::nullopt;
        auto arg_type = check_expr(*arg);
        if (!arg_type.has_value()) return std::nullopt;
        const auto &unary = expression->data().get<UnaryOp>();
        if (!arg_type->is_integer(tb_)) {
            add_error(
                "unary operator '" + unary.op + "' requires an integer operand",
                expression->data().loc
            );
            return std::nullopt;
        }
        Type result = (unary.op == "!") ? int32_type() : *arg_type;
        expression->data().type = result;
        ConstEval folded = eval_const(expression);
        if (folded.status == ConstStatus::Error) return std::nullopt;
        return result;
    }

    if (expression->data().is<BinaryOp>()) {
        auto left = find_child(expression, BinaryOp::LEFT);
        auto right = find_child(expression, BinaryOp::RIGHT);
        if (!left.has_value() || !right.has_value()) return std::nullopt;
        const auto &binary = expression->data().get<BinaryOp>();
        auto lt = check_expr(*left);
        if (!lt.has_value()) return std::nullopt;
        bool short_circuit = false;
        if (is_logical(binary.op) && lt->is_integer(tb_)) {
            ConstEval lv = eval_const(*left);
            if (lv.status == ConstStatus::Value && lv.value.has_value()) {
                bool truth =
                    (lv.value->value & Literal::mask_for_size(lv.value->size))
                    != 0;
                if ((binary.op == "&&" && !truth)
                    || (binary.op == "||" && truth))
                    short_circuit = true;
            }
        }
        auto rt = check_expr(*right);
        if (!rt.has_value()) return std::nullopt;

        std::optional<Type> result;

        if (is_arithmetic(binary.op)) {
            bool left_ptr = is_array_pointer_like(*lt);
            bool right_ptr = is_array_pointer_like(*rt);
            if (binary.op == "+" || binary.op == "-") {
                if (left_ptr && rt->is_integer(tb_)) {
                    result = lt->is_array(tb_) ? decay_array(*lt) : *lt;
                    expression->data().type = *result;
                    ConstEval folded = eval_const(expression);
                    if (folded.status == ConstStatus::Error)
                        return std::nullopt;
                    return result;
                }
                if (binary.op == "+" && lt->is_integer(tb_) && right_ptr) {
                    result = rt->is_array(tb_) ? decay_array(*rt) : *rt;
                    expression->data().type = *result;
                    ConstEval folded = eval_const(expression);
                    if (folded.status == ConstStatus::Error)
                        return std::nullopt;
                    return result;
                }
            }
            if (!lt->is_integer(tb_) || !rt->is_integer(tb_)) {
                add_error(
                    "arithmetic operator '" + binary.op
                        + "' requires integer operands",
                    expression->data().loc
                );
                return std::nullopt;
            }
            const type_info &li = tb_.get(lt->type_id);
            const type_info &ri = tb_.get(rt->type_id);
            uint8_t lsize = li.size;
            uint8_t rsize = ri.size;
            uint8_t size = std::max(lsize, rsize);
            bool is_signed;
            if (lsize == rsize) is_signed = li.is_signed && ri.is_signed;
            else if (lsize > rsize) is_signed = li.is_signed;
            else is_signed = ri.is_signed;
            result = builtin_integer(size, is_signed);
        } else if (is_comparison(binary.op)) {
            bool both_int = lt->is_integer(tb_) && rt->is_integer(tb_);
            bool both_ptr =
                is_array_pointer_like(*lt) && is_array_pointer_like(*rt);
            if (!both_int && !both_ptr) {
                add_error(
                    "comparison requires both operands to be integers or "
                    "both pointers",
                    expression->data().loc
                );
                return std::nullopt;
            }
            if (both_ptr && binary.op != "==" && binary.op != "!=") {
                add_error(
                    "only == and != comparisons are supported on pointers",
                    expression->data().loc
                );
                return std::nullopt;
            }
            result = int32_type();
        } else if (is_logical(binary.op)) {
            if (!lt->is_integer(tb_) || !rt->is_integer(tb_)) {
                add_error(
                    "logical operator '" + binary.op
                        + "' requires integer operands",
                    expression->data().loc
                );
                return std::nullopt;
            }
            result = int32_type();
        } else if (is_bitwise(binary.op) || is_shift(binary.op)) {
            if (!lt->is_integer(tb_) || !rt->is_integer(tb_)) {
                add_error(
                    "operator '" + binary.op + "' requires integer operands",
                    expression->data().loc
                );
                return std::nullopt;
            }
            result = *lt;
        } else {
            add_error(
                "invalid binary operator '" + binary.op + "'",
                expression->data().loc
            );
            return std::nullopt;
        }

        expression->data().type = *result;
        ConstEval folded = eval_const(expression);
        if (folded.status == ConstStatus::Error) return std::nullopt;
        return result;
    }

    if (expression->data().is<Call>()) {
        auto callee = find_child(expression, Call::EXPR);
        std::optional<Type> callee_type;

        if (callee.has_value() && (*callee)->data().is<ID>()) {
            const auto &id = (*callee)->data().get<ID>();
            auto symbol = lookup_symbol(id.name);
            if (!symbol.has_value()) {
                add_error(
                    "use of undeclared identifier '" + id.name + "'",
                    (*callee)->data().loc
                );
                return std::nullopt;
            }
            if (symbol->kind == Symbol::Kind::Function
                || symbol->type.is_function(tb_)) {
                callee_type = symbol->type;
                (*callee)->data().type = symbol->type;
            } else {
                add_error(
                    "called object '" + id.name + "' is not a function",
                    expression->data().loc
                );
                return std::nullopt;
            }
        } else if (callee.has_value()) {
            callee_type = check_expr(*callee);
        }
        if (!callee.has_value()) return std::nullopt;
        if (!callee_type.has_value()) return std::nullopt;

        if (!callee_type->is_function(tb_)) {
            add_error(
                "called object is not a function", expression->data().loc
            );
            return std::nullopt;
        }

        std::vector<node> args;
        for (auto edge : expression->edges_out()) {
            if (edge->data().label >= Call::ARG0) args.push_back(edge->end());
        }

        const type_info &fn_info = tb_.get(callee_type->type_id);
        if (args.size() != fn_info.fields.size()) {
            std::string name;
            if (callee.has_value() && (*callee)->data().is<ID>())
                name = (*callee)->data().get<ID>().name;
            else name = "<function>";
            add_error(
                "wrong number of arguments to '" + name + "': expected "
                    + std::to_string(fn_info.fields.size()) + ", got "
                    + std::to_string(args.size()),
                expression->data().loc
            );
            return std::nullopt;
        }

        for (size_t i = 0; i < args.size(); ++i) {
            auto arg_type = check_expr(args[i]);
            if (!arg_type.has_value()) return std::nullopt;
            Type param = fn_info.fields[i].type;
            bool compatible =
                assignment_compatible(param, *arg_type, true, args[i]);
            if (!compatible) {
                // Arrays passed to pointer parameters decay above; this is
                // a hard mismatch.
                add_error(
                    "incompatible argument type for parameter "
                        + std::to_string(i + 1),
                    args[i]->data().loc
                );
                return std::nullopt;
            }
        }

        Type result = fn_info.return_type;
        expression->data().type = result;
        return result;
    }

    if (expression->data().is<Macro>()) {
        const auto &macro = expression->data().get<Macro>();
        if (macro.name != "syscall") {
            add_error(
                "unknown macro '#" + macro.name + "'", expression->data().loc
            );
            return std::nullopt;
        }
        for (auto edge : expression->edges_out()) {
            if (!check_expr(edge->end()).has_value()) return std::nullopt;
        }
        Type result = uint64_type();
        expression->data().type = result;
        return result;
    }

    if (expression->data().is<Assign>()) {
        return check_assignment(expression);
    }

    if (expression->data().is<Initializer>()) {
        add_error(
            "initializer list is not allowed in this context",
            expression->data().loc
        );
        return std::nullopt;
    }

    return std::nullopt;
}

bool SemanticAnalyzer::is_lvalue(node expression) const {
    if (expression->data().is<ID>() || expression->data().is<Subscript>()
        || expression->data().is<Deref>())
        return true;
    if (expression->data().is<Get>()) {
        auto base = find_child(expression, Get::BASE);
        return base.has_value() && is_lvalue(*base);
    }
    if (expression->data().is<Cast>()) {
        auto value = find_child(expression, Cast::VALUE);
        return value.has_value() && is_lvalue(*value);
    }
    return false;
}

// ---------------------------------------------------------------------------
// Statements, functions, structs
// ---------------------------------------------------------------------------

bool SemanticAnalyzer::check_block(node block, bool reuse_scope) {
    if (!block->data().is<Block>()) return check_stmt(block);
    if (!reuse_scope) scopes_.emplace_back();
    bool ok = true;
    for (node child : block->nodes_out()) {
        if (!check_stmt(child)) ok = false;
    }
    if (!reuse_scope) scopes_.pop_back();
    return ok;
}
bool SemanticAnalyzer::check_stmt(node statement) {
    if (statement->data().is<Block>()) { return check_block(statement, false); }

    if (statement->data().is<Declare>()) {
        return check_declaration(statement, std::nullopt, false).has_value();
    }

    if (statement->data().is<Assign>()) {
        auto left = find_child(statement, Assign::LEFT);
        if (left.has_value() && (*left)->data().is<Declare>()) {
            auto dest = check_declaration(
                *left, find_child(statement, Assign::RIGHT), false
            );
            if (!dest.has_value()) return false;
            statement->data().type = *dest;
            (*left)->data().type = *dest;
            return true;
        }
        return check_assignment(statement).has_value();
    }

    if (statement->data().is<If>()) {
        auto cond = find_child(statement, If::COND);
        auto then_branch = find_child(statement, If::IF_STMT);
        auto else_branch = find_child(statement, If::ELSE_STMT);
        if (cond.has_value()) {
            auto cond_type = check_expr(*cond);
            if (!cond_type.has_value()) return false;
            if (!cond_type->is_integer(tb_)) {
                add_error(
                    "if condition must have an integer type",
                    (*cond)->data().loc
                );
                return false;
            }
        }
        if (then_branch.has_value() && !check_stmt(*then_branch)) return false;
        if (else_branch.has_value() && !check_stmt(*else_branch)) return false;
        return true;
    }

    if (statement->data().is<For>()) {
        scopes_.emplace_back();
        auto fail = [&]() {
            scopes_.pop_back();
            return false;
        };
        auto init = find_child(statement, For::INIT);
        if (init.has_value()) {
            for (node child : init.value()->nodes_out()) {
                if (!check_stmt(child)) return fail();
            }
        }
        auto cond = find_child(statement, For::COND);
        if (cond.has_value()) {
            auto cond_type = check_expr(*cond);
            if (!cond_type.has_value()) return fail();
            if (!cond_type->is_integer(tb_)) {
                add_error(
                    "for condition must have an integer type",
                    (*cond)->data().loc
                );
                return fail();
            }
        }
        auto step = find_child(statement, For::STEP);
        if (step.has_value()) {
            for (node child : step.value()->nodes_out()) {
                if (!check_stmt(child)) return fail();
            }
        }
        auto body = find_child(statement, For::STMT);
        if (body.has_value()) {
            ++loop_depth_;
            bool body_ok = check_stmt(*body);
            --loop_depth_;
            if (!body_ok) return fail();
        }
        scopes_.pop_back();
        return true;
    }

    if (statement->data().is<Return>()) {
        auto value = find_child(statement, 0);
        if (functions_.empty()) {
            add_error(
                "return statement outside of a function", statement->data().loc
            );
            return false;
        }
        FunctionState &state = functions_.back();
        if (state.is_main) state.saw_return = true;

        if (value.has_value()) {
            if (state.is_void) {
                add_error(
                    "return with a value in a void function",
                    statement->data().loc
                );
                return false;
            }
            auto value_type = check_expr(*value);
            if (!value_type.has_value()) return false;
            if (!assignment_compatible(
                    state.return_type, *value_type, false, *value
                )) {
                add_error(
                    "incompatible types in return statement",
                    statement->data().loc
                );
                return false;
            }
        } else {
            if (!state.is_void) {
                add_error(
                    "return without a value in a non-void function",
                    statement->data().loc
                );
                return false;
            }
        }
        return true;
    }

    if (statement->data().is<Break>()) {
        if (loop_depth_ == 0) {
            add_error(
                "break statement outside of a loop", statement->data().loc
            );
            return false;
        }
        return true;
    }

    if (statement->data().is<Continue>()) {
        if (loop_depth_ == 0) {
            add_error(
                "continue statement outside of a loop", statement->data().loc
            );
            return false;
        }
        return true;
    }

    if (statement->data().is<Function>() || statement->data().is<Structure>()) {
        return true;
    }

    return check_expr(statement).has_value();
}

void SemanticAnalyzer::check_structure(node structure) {
    auto type_node = find_child(structure, Structure::TYPE);
    if (!type_node.has_value() || !(*type_node)->data().is<TypeSpec>()) return;
    const std::string &name = (*type_node)->data().get<TypeSpec>().name;
    bool has_body = structure->data().get<Structure>().has_body;

    unsigned type_id = 0;
    if (!tb_.has_type(name)) {
        type_info info;
        std::string stored_name = name;
        info.name = stored_name;
        info.is_struct = true;
        info.is_defined = false;
        info.size = 0;
        info.align = 1;
        type_id = tb_.insert_type(std::move(info));
    } else {
        type_id = tb_.get_id(name);
        type_info &existing = tb_.get(type_id);
        if (!existing.is_struct) {
            add_error(
                "redefinition of type '" + name + "'", structure->data().loc
            );
            return;
        }
        if (has_body && existing.is_defined) {
            add_error(
                "redefinition of struct '" + name + "'", structure->data().loc
            );
            return;
        }
    }

    Type struct_type{.type_id = type_id};
    (*type_node)->data().type = struct_type;
    structure->data().type = struct_type;

    if (!has_body) return;

    std::vector<node> field_nodes;
    for (auto edge : structure->edges_out()) {
        if (edge->data().label >= Structure::FIELD0)
            field_nodes.push_back(edge->end());
    }

    for (node field : field_nodes) {
        if (!field->data().is<Declare>()) continue;
        const auto &decl = field->data().get<Declare>();
        auto type_child = find_child(field, Declare::TYPE);
        if (!type_child.has_value()) continue;
        auto field_type = check_type_spec(*type_child);
        if (!field_type.has_value()) continue;
        bool field_ok = validate_object_type(
            *field_type,
            false,
            false,
            "struct field '" + decl.name + "'",
            field->data().loc
        );
        if (!field_ok) continue;
        if (field_type->is_void(tb_) || field_type->is_function(tb_)) continue;
        field->data().type = *field_type;

        type_info &info = tb_.get(type_id);
        if (!info.add_field(decl.name, *field_type, tb_)) {
            add_error(
                "redefinition of field '" + decl.name + "'", field->data().loc
            );
        }
    }

    type_info &info = tb_.get(type_id);
    info.update_size();
    info.is_defined = true;
    structure->data().type = struct_type;
}

void SemanticAnalyzer::check_function(node function) {
    auto decl_node = find_child(function, Function::DECL);
    if (!decl_node.has_value() || !(*decl_node)->data().is<Declare>()) return;
    const auto &decl = (*decl_node)->data().get<Declare>();
    std::string name = decl.name;

    auto return_type_child = find_child(*decl_node, Declare::TYPE);
    std::optional<Type> return_type;
    if (return_type_child.has_value()) {
        return_type = check_type_spec(*return_type_child);
    }
    if (!return_type.has_value()) {
        // Still report params/body? Just return to avoid cascades.
        return;
    }

    if (return_type->is_function(tb_)) {
        add_error(
            "a function cannot return a function type", (*decl_node)->data().loc
        );
        return;
    }
    if (!return_type->is_void(tb_)
        && !is_object_complete_by_value(*return_type)) {
        add_error(
            "function return type is incomplete", (*decl_node)->data().loc
        );
        return;
    }
    (*decl_node)->data().type = *return_type;

    struct ParamInfo {
        node decl;
        std::string name;
        Type type;
    };
    std::vector<ParamInfo> params;
    std::unordered_set<std::string> seen_param_names;
    for (auto edge : function->edges_out()) {
        if (edge->data().label < Function::ARG0) continue;
        node param_decl = edge->end();
        if (!param_decl->data().is<Declare>()) continue;
        const auto &pdecl = param_decl->data().get<Declare>();
        auto ptype_child = find_child(param_decl, Declare::TYPE);
        Type ptype = int32_type();
        if (ptype_child.has_value()) {
            auto resolved = check_type_spec(*ptype_child);
            if (!resolved.has_value()) return;
            ptype = *resolved;
        }
        if (ptype.is_void(tb_)) {
            add_error(
                "parameter cannot have type void_t", param_decl->data().loc
            );
            return;
        }
        if (ptype.is_function(tb_)) {
            add_error(
                "parameter cannot have a function type", param_decl->data().loc
            );
            return;
        }
        if (!is_object_complete_by_value(ptype)) {
            add_error(
                "parameter has an incomplete type", param_decl->data().loc
            );
            return;
        }
        if (ptype.is_array(tb_)) ptype = decay_array(ptype);
        param_decl->data().type = ptype;
        if (!seen_param_names.insert(pdecl.name).second) {
            add_error(
                "redefinition of '" + pdecl.name + "'", param_decl->data().loc
            );
            return;
        }
        params.push_back({param_decl, pdecl.name, ptype});
    }

    Type fn_type = make_function_type(*return_type, [&]() {
        std::vector<Type> types;
        for (const auto &p : params) types.push_back(p.type);
        return types;
    }());
    function->data().type = fn_type;

    // Validate main's signature.
    bool is_main = name == "main";
    if (is_main) {
        Type i32 = int32_type();
        Type u64 = uint64_type();
        bool valid_return = types_equal_exact(*return_type, i32)
                         || types_equal_exact(*return_type, u64);
        bool valid_params = false;
        if (params.empty()) {
            valid_params = true;
        } else if (params.size() == 2) {
            Type argc = builtin_named("uint32_t");
            Type argv_base = builtin_named("uint8_t");
            argv_base._is_const = true;
            argv_base.insert_pointer(false);
            argv_base.insert_pointer(false);
            valid_params = types_equal_exact(params[0].type, argc)
                        && types_equal_exact(params[1].type, argv_base);
        }
        if (!valid_return || !valid_params) {
            add_error("invalid signature for 'main'", (*decl_node)->data().loc);
            return;
        }
    }

    bool has_body = find_child(function, Function::BODY).has_value();

    // Register/check the function in the global scope.
    if (scopes_.empty()) scopes_.emplace_back();
    auto &global_scope = scopes_.front();
    auto existing = global_scope.find(name);
    if (existing != global_scope.end()) {
        Symbol &symbol = existing->second;
        if (symbol.kind != Symbol::Kind::Function
            || !symbol.type.is_function(tb_)) {
            add_error(
                "redefinition of '" + name + "'", (*decl_node)->data().loc
            );
            return;
        }
        if (!types_equal_exact(symbol.type, fn_type)) {
            add_error(
                "conflicting types for function '" + name + "'",
                (*decl_node)->data().loc
            );
            return;
        }
        if (has_body && symbol.is_defined) {
            add_error(
                "redefinition of function '" + name + "'",
                (*decl_node)->data().loc
            );
            return;
        }
        if (has_body) symbol.is_defined = true;
    } else {
        Symbol symbol;
        symbol.kind = Symbol::Kind::Function;
        symbol.type = fn_type;
        symbol.is_global = true;
        symbol.is_defined = has_body;
        global_scope.emplace(name, symbol);
    }

    auto body = find_child(function, Function::BODY);
    if (!body.has_value()) return;

    if (is_main) main_defined_ = true;
    scopes_.emplace_back();
    for (const auto &p : params) {
        Symbol param_symbol;
        param_symbol.kind = Symbol::Kind::Variable;
        param_symbol.type = p.type;
        param_symbol.is_global = false;
        // Duplicates are already diagnosed above; only insert the first.
        if (!scopes_.back().contains(p.name))
            scopes_.back().emplace(p.name, param_symbol);
    }

    FunctionState state;
    state.return_type = *return_type;
    state.is_main = is_main;
    state.is_void = return_type->is_void(tb_);
    functions_.push_back(state);

    bool body_ok = check_block(*body, true);

    if (body_ok && state.is_main && !functions_.back().saw_return) {
        add_error(
            "main must contain an explicit return statement",
            function->data().loc
        );
    }

    functions_.pop_back();
    scopes_.pop_back();
}

bool SemanticAnalyzer::check_global(node statement) {
    size_t before = errors_.size();
    if (statement->data().is<Structure>()) {
        check_structure(statement);
    } else if (statement->data().is<Function>()) {
        check_function(statement);
    } else if (statement->data().is<Declare>()) {
        check_declaration(statement, std::nullopt, true);
    } else if (statement->data().is<Assign>()) {
        auto left = find_child(statement, Assign::LEFT);
        auto right = find_child(statement, Assign::RIGHT);
        if (left.has_value() && (*left)->data().is<Declare>()) {
            auto dest = check_declaration(*left, right, true);
            if (dest.has_value()) {
                statement->data().type = *dest;
                (*left)->data().type = *dest;
            }
        } else {
            check_expr(statement);
        }
    } else {
        check_expr(statement);
    }
    return errors_.size() == before;
}

void SemanticAnalyzer::check_semantics() {
    scopes_.clear();
    functions_.clear();
    errors_.clear();
    loop_depth_ = 0;
    main_defined_ = false;
    main_missing_reported_ = false;
    scopes_.emplace_back();
    if (ast_.empty()) return;

    node root = ast_.root();
    for (node statement : root->nodes_out()) {
        if (!check_global(statement)) break;
    }

    if (errors_.empty() && !main_defined_ && !main_missing_reported_) {
        main_missing_reported_ = true;
        add_error("program must define a 'main' function", root->data().loc);
    }
    scopes_.clear();
}

bool SemanticAnalyzer::analyze() {
    errors_.clear();
    check_semantics();
    return errors_.empty();
} // namespace semantics

} // namespace semantics
