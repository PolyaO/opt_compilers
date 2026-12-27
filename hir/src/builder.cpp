#include "hir/builder.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ast/types.hpp"
#include "semantics/type_info.hpp"

namespace hir {

namespace {

using Node = ast::Ast::node_iterator;
using AstNode = ast::AstNode;
using semantics::object_type;

class Builder {
  public:
    explicit Builder(ast::Ast &ast) :
        ast_(ast), tb_(ast.type_table()),
        unit_(std::make_unique<TranslationUnit>(tb_)) {}

    std::unique_ptr<TranslationUnit> run();

  private:
    struct Storage {
        bool direct = false;
        ValueId value = invalid_id;
    };

    struct LValue {
        bool direct = false;
        ValueId value = invalid_id;
    };

    struct FunctionEntry {
        Function *function = nullptr;
        ValueId value = invalid_id;
        bool body_lowered = false;
    };

    struct LoopTarget {
        uint32_t break_label = 0;
        uint32_t continue_label = 0;
    };

    ast::Ast &ast_;
    semantics::TypeTable &tb_;
    std::unique_ptr<TranslationUnit> unit_;

    std::map<std::string, ValueId> global_values_;
    std::vector<std::map<std::string, ValueId>> scopes_;

    std::map<const AstNode *, ValueId> declare_values_;
    std::map<const AstNode *, ValueId> constant_values_;
    std::map<uint64_t, ValueId> index_constants_;

    std::map<std::string, FunctionEntry> functions_;
    std::vector<LoopTarget> loop_targets_;

    Function *current_function_ = nullptr;
    uint32_t next_label_ = 0;

    // ------------------------------------------------------------------
    // AST helpers
    // ------------------------------------------------------------------

    std::vector<Node> children(Node parent) const;
    std::vector<Node> children_from(Node parent, int min_label) const;
    std::optional<Node> find_child(Node parent, int label) const;
    Node require_child(Node parent, int label) const;

    const AstNode *key_of(Node node) const { return &node->data(); }
    const object_type &type_of(Node node) const;
    object_type builtin_type(std::string_view name) const;

    // ------------------------------------------------------------------
    // Values and symbols
    // ------------------------------------------------------------------

    ValueId index_constant(uint64_t value);
    ValueId literal_value(Node node);
    ValueId string_literal_value(Node node);
    ValueId sizeof_value(Node node);

    void push_scope() { scopes_.emplace_back(); }
    void pop_scope() { scopes_.pop_back(); }
    ValueId lookup(const std::string &name) const;

    ValueId create_decl_object(Node decl, bool is_global);
    ValueId local_declaration(Node decl, std::optional<Node> init);
    ValueId global_declaration_value(Node decl);

    Function *register_function(Node function_node);
    ValueId register_global_declaration(Node decl);
    void lower_function(Node function_node);
    void lower_global_initializer(Node decl, Node init);
    void lower_block(Node block, bool reuse_scope);
    void lower_stmt(Node statement);
    void lower_if(Node statement);
    void lower_for(Node statement);
    void lower_return(Node statement);

    // ------------------------------------------------------------------
    // Expressions and storage
    // ------------------------------------------------------------------

    Function &current_function();
    ValueId new_temporary(const object_type &type);
    uint32_t new_label() { return next_label_++; }

    const object_type &value_type(ValueId id) const;
    object_type pointer_to(const object_type &type) const;
    object_type decayed_type(const object_type &array_type) const;

    ValueId lower_expr(Node expression);
    ValueId lower_address(Node addr);
    LValue lower_lvalue(Node expression);
    ValueId lower_subscript_pointer(Node expression);
    ValueId lower_get_pointer(Node expression);
    ValueId lower_call(Node expression);
    ValueId lower_macro(Node expression);
    ValueId lower_cast(Node expression);
    ValueId lower_binary(Node expression);
    ValueId lower_unary(Node expression);
    ValueId lower_assignment(Node expression, bool need_value);

    ValueId read_lvalue(LValue lvalue, const object_type &type);
    ValueId write_lvalue(
        LValue lvalue, ValueId value, bool need_value, const object_type &type
    );
    ValueId decay_array(LValue lvalue, const object_type &array_type);

    void store_to(Storage target, ValueId value);
    Storage
    field_storage(Storage base, uint32_t field, const object_type &field_type);
    Storage element_storage(
        Storage base, uint64_t index, const object_type &array_type
    );
    Storage array_element_storage(
        Storage base,
        const std::vector<uint64_t> &dims,
        uint64_t offset,
        const object_type &array_type
    );
    void lower_initializer(
        Storage target, const object_type &type, Node initializer
    );

    ValueId emit_binary(
        std::string_view op,
        ValueId lhs,
        ValueId rhs,
        const object_type &result_type
    );
    ValueId emit_unary(
        std::string_view op, ValueId operand, const object_type &result_type
    );
    ValueId cast_value(ValueId value, const object_type &target_type);
    ValueId emit_offset_arithmetic(
        ValueId base,
        ValueId index,
        const object_type &index_type,
        size_t scale,
        bool subtract,
        const object_type &result_pointer_type
    );
    ValueId emit_pointer_arithmetic(
        ValueId pointer,
        const object_type &pointer_type,
        ValueId index,
        const object_type &index_type,
        bool subtract,
        const object_type &result_pointer_type
    );
    bool same_type(const object_type &a, const object_type &b) const;
};

const object_type &Builder::type_of(Node node) const {
    if (!node->data().type.has_value())
        throw std::runtime_error(
            "hir builder: node has no semantic type; run semantic analysis"
        );
    return *node->data().type;
}

object_type Builder::builtin_type(std::string_view name) const {
    object_type type;
    type.type_id = tb_.get_id(name);
    return type;
}

const object_type &Builder::value_type(ValueId id) const {
    const Value &value = unit_->value(id);
    if (value.is_object()) return value.as_object().type;
    if (value.is_constant()) return value.as_constant().type;
    if (value.is_function()) return value.as_function().type;
    if (value.is_temporary()) return value.as_temporary_object().type;
    throw std::runtime_error("hir builder: value has no associated type");
}

object_type Builder::pointer_to(const object_type &type) const {
    object_type result = type;
    result.insert_pointer(false);
    return result;
}

object_type Builder::decayed_type(const object_type &array_type) const {
    object_type result = array_type.pointee_type(tb_);
    result.insert_pointer(false);
    return result;
}

std::vector<Node> Builder::children(Node parent) const {
    std::vector<std::pair<int, Node>> result;
    for (auto edge : parent->edges_out()) {
        result.emplace_back(edge->data().label, edge->end());
    }
    std::sort(result.begin(), result.end(), [](const auto &a, const auto &b) {
        return a.first < b.first;
    });
    std::vector<Node> nodes;
    nodes.reserve(result.size());
    for (const auto &item : result) nodes.push_back(item.second);
    return nodes;
}

std::vector<Node> Builder::children_from(Node parent, int min_label) const {
    std::vector<std::pair<int, Node>> result;
    for (auto edge : parent->edges_out()) {
        if (edge->data().label < min_label) continue;
        result.emplace_back(edge->data().label, edge->end());
    }
    std::sort(result.begin(), result.end(), [](const auto &a, const auto &b) {
        return a.first < b.first;
    });
    std::vector<Node> nodes;
    nodes.reserve(result.size());
    for (const auto &item : result) nodes.push_back(item.second);
    return nodes;
}

std::optional<Node> Builder::find_child(Node parent, int label) const {
    for (auto edge : parent->edges_out()) {
        if (edge->data().label == label) return edge->end();
    }
    return std::nullopt;
}

Node Builder::require_child(Node parent, int label) const {
    auto child = find_child(parent, label);
    if (!child.has_value())
        throw std::runtime_error("hir builder: missing required AST child edge"
        );
    return *child;
}

// ------------------------------------------------------------------
// Values and symbols
// ------------------------------------------------------------------

ValueId Builder::index_constant(uint64_t value) {
    auto found = index_constants_.find(value);
    if (found != index_constants_.end()) return found->second;
    object_type type = builtin_type("uint64_t");
    ValueId id = unit_->create_integer_constant(type, value);
    index_constants_.emplace(value, id);
    return id;
}

ValueId Builder::literal_value(Node node) {
    const AstNode *key = key_of(node);
    auto found = constant_values_.find(key);
    if (found != constant_values_.end()) return found->second;
    const auto &literal = node->data().get<ast::types::Literal>();
    ValueId id = unit_->create_integer_constant(type_of(node), literal.value);
    constant_values_.emplace(key, id);
    return id;
}

ValueId Builder::string_literal_value(Node node) {
    const AstNode *key = key_of(node);
    auto found = constant_values_.find(key);
    if (found != constant_values_.end()) return found->second;
    const auto &literal = node->data().get<ast::types::StringLiteral>();
    ValueId id = unit_->create_string_constant(type_of(node), literal.value);
    constant_values_.emplace(key, id);
    return id;
}

ValueId Builder::sizeof_value(Node node) {
    const AstNode *key = key_of(node);
    auto found = constant_values_.find(key);
    if (found != constant_values_.end()) return found->second;
    Node operand = require_child(node, ast::types::SizeOf::OF);
    const object_type &operand_type = type_of(operand);
    uint64_t size = (uint64_t)operand_type.size_of(tb_);
    ValueId id = unit_->create_integer_constant(type_of(node), size);
    constant_values_.emplace(key, id);
    return id;
}

ValueId Builder::lookup(const std::string &name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return found->second;
    }
    auto global = global_values_.find(name);
    if (global != global_values_.end()) return global->second;
    throw std::runtime_error(
        "hir builder: unknown identifier '" + name
        + "'; semantic analysis must run before HIR construction"
    );
}

ValueId Builder::create_decl_object(Node decl, bool is_global) {
    const AstNode *key = key_of(decl);
    auto found = declare_values_.find(key);
    if (found != declare_values_.end()) return found->second;

    const auto &declaration = decl->data().get<ast::types::Declare>();
    ValueId id =
        unit_->create_object(type_of(decl), declaration.name, is_global);
    declare_values_.emplace(key, id);
    return id;
}

ValueId Builder::local_declaration(Node decl, std::optional<Node> init) {
    const AstNode *key = key_of(decl);
    bool existed = declare_values_.contains(key);
    ValueId object = create_decl_object(decl, false);
    const std::string &name = decl->data().get<ast::types::Declare>().name;

    if (init.has_value()) {
        Node init_node = *init;
        if (init_node->data().is<ast::types::Initializer>()) {
            lower_initializer(Storage{true, object}, type_of(decl), init_node);
        } else {
            ValueId value = lower_expr(init_node);
            current_function().assign(object, value);
        }
    }

    if (!existed && !scopes_.empty()) scopes_.back()[name] = object;
    return object;
}

ValueId Builder::global_declaration_value(Node decl) {
    return create_decl_object(decl, true);
}

Function *Builder::register_function(Node function_node) {
    Node decl_node = require_child(function_node, ast::types::Function::DECL);
    const auto &decl = decl_node->data().get<ast::types::Declare>();
    auto found = functions_.find(decl.name);
    if (found != functions_.end()) return found->second.function;

    ValueId value = unit_->create_function(type_of(function_node), decl.name);
    Function *function = unit_->value(value).function_pointer();
    functions_.emplace(decl.name, FunctionEntry{function, value, false});
    global_values_[decl.name] = value;
    return function;
}

ValueId Builder::register_global_declaration(Node decl) {
    ValueId value = global_declaration_value(decl);
    const std::string &name = decl->data().get<ast::types::Declare>().name;
    global_values_[name] = value;
    return value;
}

// ------------------------------------------------------------------
// Function / statement lowering
// ------------------------------------------------------------------

Function &Builder::current_function() {
    if (current_function_ == nullptr)
        throw std::runtime_error(
            "hir builder: instruction emitted outside of a function"
        );
    return *current_function_;
}

ValueId Builder::new_temporary(const object_type &type) {
    return current_function().new_temporary(type);
}

void Builder::lower_function(Node function_node) {
    auto body = find_child(function_node, ast::types::Function::BODY);
    if (!body.has_value()) return;

    Node decl_node = require_child(function_node, ast::types::Function::DECL);
    const std::string &name = decl_node->data().get<ast::types::Declare>().name;
    auto found = functions_.find(name);
    if (found == functions_.end())
        throw std::runtime_error(
            "hir builder: function was not registered before lowering"
        );
    if (found->second.body_lowered) return;
    found->second.body_lowered = true;

    Function *function = found->second.function;
    current_function_ = function;
    next_label_ = 0;
    loop_targets_.clear();
    scopes_.clear();
    push_scope();

    function->parameters.clear();
    for (Node param :
         children_from(function_node, ast::types::Function::ARG0)) {
        if (!param->data().is<ast::types::Declare>()) continue;
        ValueId object = create_decl_object(param, false);
        function->parameters.push_back(unit_->value(object).object_pointer());
        const std::string &param_name =
            param->data().get<ast::types::Declare>().name;
        scopes_.back()[param_name] = object;
    }

    lower_block(*body, true);

    pop_scope();
    scopes_.clear();
    loop_targets_.clear();
    current_function_ = nullptr;
}

void Builder::lower_block(Node block, bool reuse_scope) {
    if (!block->data().is<ast::types::Block>()) {
        lower_stmt(block);
        return;
    }
    if (!reuse_scope) push_scope();
    for (Node child : children(block)) lower_stmt(child);
    if (!reuse_scope) pop_scope();
}

void Builder::lower_stmt(Node statement) {
    if (statement->data().is<ast::types::Block>()) {
        lower_block(statement, false);
        return;
    }
    if (statement->data().is<ast::types::Declare>()) {
        local_declaration(statement, std::nullopt);
        return;
    }
    if (statement->data().is<ast::types::Assign>()) {
        auto left = find_child(statement, ast::types::Assign::LEFT);
        if (left.has_value() && (*left)->data().is<ast::types::Declare>()) {
            auto right = find_child(statement, ast::types::Assign::RIGHT);
            local_declaration(*left, right);
        } else {
            lower_assignment(statement, false);
        }
        return;
    }
    if (statement->data().is<ast::types::If>()) {
        lower_if(statement);
        return;
    }
    if (statement->data().is<ast::types::For>()) {
        lower_for(statement);
        return;
    }
    if (statement->data().is<ast::types::Return>()) {
        lower_return(statement);
        return;
    }
    if (statement->data().is<ast::types::Break>()) {
        if (loop_targets_.empty())
            throw std::runtime_error("hir builder: break outside of a loop");
        current_function().jump(loop_targets_.back().break_label);
        return;
    }
    if (statement->data().is<ast::types::Continue>()) {
        if (loop_targets_.empty())
            throw std::runtime_error("hir builder: continue outside of a loop");
        current_function().jump(loop_targets_.back().continue_label);
        return;
    }
    if (statement->data().is<ast::types::Function>()
        || statement->data().is<ast::types::Structure>()) {
        return;
    }
    lower_expr(statement);
}

void Builder::lower_if(Node statement) {
    Node cond = require_child(statement, ast::types::If::COND);
    ValueId condition = lower_expr(cond);

    uint32_t then_label = new_label();
    uint32_t else_label = new_label();
    current_function().branch(condition, else_label, then_label);
    current_function().label(then_label);

    Node then_stmt = require_child(statement, ast::types::If::IF_STMT);
    lower_stmt(then_stmt);

    auto else_stmt = find_child(statement, ast::types::If::ELSE_STMT);
    if (else_stmt.has_value()) {
        uint32_t end_label = new_label();
        current_function().jump(end_label);
        current_function().label(else_label);
        lower_stmt(*else_stmt);
        current_function().label(end_label);
    } else {
        current_function().label(else_label);
    }
}

void Builder::lower_for(Node statement) {
    push_scope();

    auto init = find_child(statement, ast::types::For::INIT);
    if (init.has_value()) {
        for (Node child : children(*init)) lower_stmt(child);
    }

    uint32_t cond_label = new_label();
    uint32_t body_label = new_label();
    uint32_t step_label = new_label();
    uint32_t break_label = new_label();

    current_function().label(cond_label);
    auto cond = find_child(statement, ast::types::For::COND);
    if (cond.has_value()) {
        ValueId condition = lower_expr(*cond);
        current_function().branch(condition, break_label, body_label);
    }
    current_function().label(body_label);

    loop_targets_.push_back(LoopTarget{break_label, step_label});
    auto body = find_child(statement, ast::types::For::STMT);
    if (body.has_value()) lower_stmt(*body);
    loop_targets_.pop_back();

    current_function().label(step_label);
    auto step = find_child(statement, ast::types::For::STEP);
    if (step.has_value()) {
        for (Node child : children(*step)) lower_stmt(child);
    }
    current_function().jump(cond_label);
    current_function().label(break_label);

    pop_scope();
}

void Builder::lower_return(Node statement) {
    auto value = find_child(statement, 0);
    if (value.has_value()) {
        ValueId result = lower_expr(*value);
        current_function().ret(result);
    } else {
        current_function().ret();
    }
}

void Builder::lower_global_initializer(Node decl, Node init) {
    ValueId object = create_decl_object(decl, true);
    if (init->data().is<ast::types::Initializer>()) {
        lower_initializer(Storage{true, object}, type_of(decl), init);
    } else {
        ValueId value = lower_expr(init);
        current_function().assign(object, value);
    }
}

// ------------------------------------------------------------------
// Expressions
// ------------------------------------------------------------------

ValueId Builder::read_lvalue(LValue lvalue, const object_type &type) {
    if (type.is_array(tb_)) return decay_array(lvalue, type);
    if (lvalue.direct) return lvalue.value;
    ValueId result = new_temporary(type);
    current_function().load(result, lvalue.value);
    return result;
}

ValueId Builder::write_lvalue(
    LValue lvalue, ValueId value, bool need_value, const object_type &type
) {
    if (lvalue.direct) {
        current_function().assign(lvalue.value, value);
        return lvalue.value;
    }
    current_function().store(lvalue.value, value);
    if (!need_value) return value;
    ValueId result = new_temporary(type);
    current_function().load(result, lvalue.value);
    return result;
}

ValueId Builder::decay_array(LValue lvalue, const object_type &array_type) {
    object_type result_type = decayed_type(array_type);
    if (!lvalue.direct) {
        if (same_type(value_type(lvalue.value), result_type))
            return lvalue.value;
        return cast_value(lvalue.value, result_type);
    }
    ValueId result = new_temporary(result_type);
    current_function().ptr_to_elem(result, lvalue.value, index_constant(0));
    return result;
}

ValueId Builder::lower_expr(Node expression) {
    if (expression->data().is<ast::types::Literal>()) {
        return literal_value(expression);
    }
    if (expression->data().is<ast::types::StringLiteral>()) {
        return string_literal_value(expression);
    }
    if (expression->data().is<ast::types::ID>()) {
        const auto &id = expression->data().get<ast::types::ID>();
        ValueId value = lookup(id.name);
        if (type_of(expression).is_array(tb_)) {
            return decay_array(LValue{true, value}, type_of(expression));
        }
        return value;
    }
    if (expression->data().is<ast::types::Subscript>()) {
        ValueId pointer = lower_subscript_pointer(expression);
        return read_lvalue(LValue{false, pointer}, type_of(expression));
    }
    if (expression->data().is<ast::types::Deref>()) {
        Node base = require_child(expression, ast::types::Deref::BASE);
        ValueId pointer = lower_expr(base);
        return read_lvalue(LValue{false, pointer}, type_of(expression));
    }
    if (expression->data().is<ast::types::Get>()) {
        ValueId pointer = lower_get_pointer(expression);
        return read_lvalue(LValue{false, pointer}, type_of(expression));
    }
    if (expression->data().is<ast::types::Addr>()) {
        return lower_address(expression);
    }
    if (expression->data().is<ast::types::BinaryOp>()) {
        return lower_binary(expression);
    }
    if (expression->data().is<ast::types::UnaryOp>()) {
        return lower_unary(expression);
    }
    if (expression->data().is<ast::types::Cast>()) {
        return lower_cast(expression);
    }
    if (expression->data().is<ast::types::SizeOf>()) {
        return sizeof_value(expression);
    }
    if (expression->data().is<ast::types::Call>()) {
        return lower_call(expression);
    }
    if (expression->data().is<ast::types::Macro>()) {
        return lower_macro(expression);
    }
    if (expression->data().is<ast::types::Assign>()) {
        return lower_assignment(expression, true);
    }
    if (expression->data().is<ast::types::Declare>()) {
        return local_declaration(expression, std::nullopt);
    }
    throw std::runtime_error("hir builder: unsupported expression kind");
}

ValueId Builder::lower_address(Node expression) {
    const AstNode *key = key_of(expression);
    auto cached = constant_values_.find(key);
    if (cached != constant_values_.end()) return cached->second;

    Node operand = require_child(expression, 0);
    if (operand->data().is<ast::types::ID>()) {
        const auto &id = operand->data().get<ast::types::ID>();
        ValueId object_value = lookup(id.name);
        if (unit_->value(object_value).is_object()
            && unit_->value(object_value).as_object().is_global) {
            ValueId constant = unit_->create_address_constant(
                type_of(expression), object_value
            );
            constant_values_.emplace(key, constant);
            return constant;
        }
    }

    LValue value = lower_lvalue(operand);
    if (!value.direct) return value.value;
    ValueId result = new_temporary(type_of(expression));
    current_function().ptr_to(result, value.value);
    return result;
}

Builder::LValue Builder::lower_lvalue(Node expression) {
    if (expression->data().is<ast::types::ID>()) {
        const auto &id = expression->data().get<ast::types::ID>();
        return LValue{true, lookup(id.name)};
    }
    if (expression->data().is<ast::types::Deref>()) {
        Node base = require_child(expression, ast::types::Deref::BASE);
        return LValue{false, lower_expr(base)};
    }
    if (expression->data().is<ast::types::Subscript>()) {
        return LValue{false, lower_subscript_pointer(expression)};
    }
    if (expression->data().is<ast::types::Get>()) {
        return LValue{false, lower_get_pointer(expression)};
    }
    if (expression->data().is<ast::types::Cast>()) {
        Node value = require_child(expression, ast::types::Cast::VALUE);
        return lower_lvalue(value);
    }
    throw std::runtime_error("hir builder: expression is not an lvalue");
}

ValueId Builder::lower_subscript_pointer(Node expression) {
    Node base = require_child(expression, ast::types::Subscript::VALUE);
    Node index = require_child(expression, ast::types::Subscript::IDX);

    const object_type &base_type = type_of(base);
    object_type result_pointer_type = pointer_to(type_of(expression));

    if (base_type.is_array(tb_)) {
        LValue base_lvalue = lower_lvalue(base);
        ValueId index_value = lower_expr(index);
        object_type element_type = base_type.pointee_type(tb_);
        if (base_lvalue.direct) {
            ValueId result = new_temporary(result_pointer_type);
            current_function().ptr_to_elem(
                result, base_lvalue.value, index_value
            );
            return result;
        }
        size_t scale = element_type.size_of(tb_);
        if (scale == 0) scale = 1;
        return emit_offset_arithmetic(
            base_lvalue.value,
            index_value,
            type_of(index),
            scale,
            false,
            result_pointer_type
        );
    }

    ValueId base_value = lower_expr(base);
    ValueId index_value = lower_expr(index);
    object_type element_type = base_type.pointee_type(tb_);
    size_t scale = element_type.size_of(tb_);
    if (scale == 0) scale = 1;
    return emit_offset_arithmetic(
        base_value,
        index_value,
        type_of(index),
        scale,
        false,
        result_pointer_type
    );
}

ValueId Builder::lower_get_pointer(Node expression) {
    Node base = require_child(expression, ast::types::Get::BASE);
    const auto &get = expression->data().get<ast::types::Get>();
    const object_type &base_type = type_of(base);
    const semantics::type_info &info = tb_.get(base_type.type_id);

    size_t field_index = info.fields.size();
    for (size_t i = 0; i < info.fields.size(); ++i) {
        if (info.fields[i].name == get.name) {
            field_index = i;
            break;
        }
    }
    if (field_index == info.fields.size())
        throw std::runtime_error(
            "hir builder: struct field not found in type table"
        );

    ValueId base_value = lower_lvalue(base).value;
    ValueId result = new_temporary(pointer_to(type_of(expression)));
    current_function().ptr_to_fld(result, base_value, (uint32_t)field_index);
    return result;
}

ValueId Builder::lower_binary(Node expression) {
    const auto &binary = expression->data().get<ast::types::BinaryOp>();
    Node left = require_child(expression, ast::types::BinaryOp::LEFT);
    Node right = require_child(expression, ast::types::BinaryOp::RIGHT);
    const object_type &left_type = type_of(left);
    const object_type &right_type = type_of(right);

    ValueId lhs = lower_expr(left);
    ValueId rhs = lower_expr(right);

    if (binary.op == "+" || binary.op == "-") {
        bool left_pointer =
            left_type.is_pointer(tb_) || left_type.is_array(tb_);
        bool right_pointer =
            right_type.is_pointer(tb_) || right_type.is_array(tb_);
        if (left_pointer && right_type.is_integer(tb_)) {
            object_type pointer_type =
                left_type.is_array(tb_) ? decayed_type(left_type) : left_type;
            return emit_pointer_arithmetic(
                lhs,
                pointer_type,
                rhs,
                right_type,
                binary.op == "-",
                type_of(expression)
            );
        }
        if (binary.op == "+" && left_type.is_integer(tb_) && right_pointer) {
            object_type pointer_type = right_type.is_array(tb_)
                                         ? decayed_type(right_type)
                                         : right_type;
            return emit_pointer_arithmetic(
                rhs, pointer_type, lhs, left_type, false, type_of(expression)
            );
        }
    }

    return emit_binary(binary.op, lhs, rhs, type_of(expression));
}

ValueId Builder::lower_unary(Node expression) {
    const auto &unary = expression->data().get<ast::types::UnaryOp>();
    Node arg = require_child(expression, ast::types::UnaryOp::ARG);
    ValueId value = lower_expr(arg);
    return emit_unary(unary.op, value, type_of(expression));
}

ValueId Builder::lower_cast(Node expression) {
    Node value_node = require_child(expression, ast::types::Cast::VALUE);
    const object_type &target = type_of(expression);
    const object_type &source = type_of(value_node);

    if (target.is_array(tb_) && source.is_array(tb_)) {
        LValue lvalue = lower_lvalue(value_node);
        return decay_array(lvalue, source);
    }

    ValueId value = lower_expr(value_node);
    if (same_type(source, target)) return value;
    ValueId result = new_temporary(target);
    current_function().cast(result, value, target);
    return result;
}

ValueId Builder::lower_call(Node expression) {
    Node callee_node = require_child(expression, ast::types::Call::EXPR);
    ValueId callee = lower_expr(callee_node);

    std::vector<ValueId> arguments;
    for (Node argument : children_from(expression, ast::types::Call::ARG0)) {
        arguments.push_back(lower_expr(argument));
    }

    ValueId result = new_temporary(type_of(expression));
    current_function().call(result, callee, arguments);
    return result;
}

ValueId Builder::lower_macro(Node expression) {
    const auto &macro = expression->data().get<ast::types::Macro>();
    if (macro.name != "syscall")
        throw std::runtime_error(
            "hir builder: unsupported macro '#" + macro.name + "'"
        );

    std::vector<ValueId> arguments;
    for (Node argument : children_from(expression, ast::types::Macro::ARG0)) {
        arguments.push_back(lower_expr(argument));
    }

    ValueId result = new_temporary(type_of(expression));
    if (arguments.empty()) {
        current_function().syscall(result);
    } else {
        current_function().syscall(result, arguments);
    }
    return result;
}

ValueId Builder::lower_assignment(Node expression, bool need_value) {
    Node left = require_child(expression, ast::types::Assign::LEFT);
    Node right = require_child(expression, ast::types::Assign::RIGHT);

    if (left->data().is<ast::types::Declare>()) {
        return local_declaration(left, right);
    }

    const auto &assign = expression->data().get<ast::types::Assign>();
    const object_type &left_type = type_of(left);
    if (assign.op.empty()) {
        ValueId rhs = lower_expr(right);
        LValue target = lower_lvalue(left);
        return write_lvalue(target, rhs, need_value, left_type);
    }

    std::string op = assign.op;
    if (!op.empty() && op.back() == '=') op.pop_back();

    Node rhs_operand = right;
    if (right->data().is<ast::types::BinaryOp>()) {
        const auto &binary = right->data().get<ast::types::BinaryOp>();
        if (!binary.op.empty()) op = binary.op;
        rhs_operand = require_child(right, ast::types::BinaryOp::RIGHT);
    }

    LValue target = lower_lvalue(left);
    ValueId current = read_lvalue(target, left_type);
    ValueId rhs = lower_expr(rhs_operand);
    const object_type &operation_type = type_of(right);
    ValueId result;
    if ((op == "+" || op == "-")
        && (left_type.is_pointer(tb_) || left_type.is_array(tb_))
        && type_of(rhs_operand).is_integer(tb_)) {
        object_type pointer_type =
            left_type.is_array(tb_) ? decayed_type(left_type) : left_type;
        result = emit_pointer_arithmetic(
            current,
            pointer_type,
            rhs,
            type_of(rhs_operand),
            op == "-",
            operation_type
        );
    } else {
        result = emit_binary(op, current, rhs, operation_type);
    }
    return write_lvalue(target, result, need_value, left_type);
}

// ------------------------------------------------------------------
// Initializers
// ------------------------------------------------------------------

void Builder::store_to(Storage target, ValueId value) {
    if (target.direct) {
        current_function().assign(target.value, value);
    } else {
        current_function().store(target.value, value);
    }
}

Builder::Storage Builder::field_storage(
    Storage base, uint32_t field, const object_type &field_type
) {
    ValueId pointer = new_temporary(pointer_to(field_type));
    current_function().ptr_to_fld(pointer, base.value, field);
    return Storage{false, pointer};
}

Builder::Storage Builder::element_storage(
    Storage base, uint64_t index, const object_type &array_type
) {
    object_type element_type = array_type.pointee_type(tb_);
    object_type pointer_type = pointer_to(element_type);
    ValueId index_value = index_constant(index);
    if (base.direct) {
        ValueId pointer = new_temporary(pointer_type);
        current_function().ptr_to_elem(pointer, base.value, index_value);
        return Storage{false, pointer};
    }
    size_t scale = element_type.size_of(tb_);
    if (scale == 0) scale = 1;
    ValueId pointer = emit_offset_arithmetic(
        base.value,
        index_value,
        value_type(index_value),
        scale,
        false,
        pointer_type
    );
    return Storage{false, pointer};
}

Builder::Storage Builder::array_element_storage(
    Storage base,
    const std::vector<uint64_t> &dims,
    uint64_t offset,
    const object_type &array_type
) {
    std::vector<uint64_t> indices(dims.size(), 0);
    uint64_t remaining = offset;
    for (size_t i = dims.size(); i > 0; --i) {
        size_t position = i - 1;
        if (dims[position] == 0)
            throw std::runtime_error("hir builder: zero-sized array dimension");
        indices[position] = remaining % dims[position];
        remaining /= dims[position];
    }

    ValueId current = base.value;
    object_type current_type = array_type;
    bool direct = base.direct;
    for (uint64_t index : indices) {
        object_type element_type = current_type.pointee_type(tb_);
        object_type pointer_type = pointer_to(element_type);
        ValueId index_value = index_constant(index);
        ValueId next;
        if (direct) {
            next = new_temporary(pointer_type);
            current_function().ptr_to_elem(next, current, index_value);
            direct = false;
        } else {
            size_t scale = element_type.size_of(tb_);
            if (scale == 0) scale = 1;
            next = emit_offset_arithmetic(
                current,
                index_value,
                value_type(index_value),
                scale,
                false,
                pointer_type
            );
        }
        current = next;
        current_type = element_type;
    }
    return Storage{false, current};
}

void Builder::lower_initializer(
    Storage target, const object_type &type, Node initializer
) {
    if (!initializer->data().is<ast::types::Initializer>()) {
        ValueId value = lower_expr(initializer);
        store_to(target, value);
        return;
    }

    if (type.is_array(tb_)) {
        std::vector<uint64_t> dims;
        object_type remaining_type = type;
        while (remaining_type.is_array(tb_)) {
            dims.push_back(remaining_type.mods.back().count);
            remaining_type = remaining_type.pointee_type(tb_);
        }

        std::vector<Node> elements = children(initializer);

        // Semantic analysis guarantees that a multi-dimensional list uses
        // either the nested form at every level or the flat form, and that
        // every nested list fits its dimension.  Nested lists are already
        // annotated with their subarray type, so we can recurse directly.
        bool nested = dims.size() > 1 && !elements.empty();
        if (nested) {
            for (Node child : elements) {
                if (!child->data().is<ast::types::Initializer>()) {
                    nested = false;
                    break;
                }
            }
        }

        if (nested) {
            for (size_t i = 0; i < elements.size(); ++i) {
                Node child = elements[i];
                Storage element_target =
                    element_storage(target, (uint64_t)i, type);
                lower_initializer(element_target, type_of(child), child);
            }
            return;
        }

        uint64_t capacity = 1;
        for (uint64_t dim : dims) capacity *= dim;
        uint64_t consumed = 0;
        for (Node child : elements) {
            if (consumed >= capacity)
                throw std::runtime_error(
                    "hir builder: too many initializers for array"
                );
            Storage element_target =
                array_element_storage(target, dims, consumed, type);
            ++consumed;
            if (child->data().is<ast::types::Initializer>()) {
                lower_initializer(element_target, type_of(child), child);
            } else {
                store_to(element_target, lower_expr(child));
            }
        }
        return;
    }

    if (type.is_struct(tb_)) {
        const semantics::type_info &info = tb_.get(type.type_id);
        std::vector<Node> elements = children(initializer);
        size_t count = std::min(elements.size(), info.fields.size());
        for (size_t i = 0; i < count; ++i) {
            Node child = elements[i];
            const object_type &field_type = info.fields[i].type;
            Storage field_target =
                field_storage(target, (uint32_t)i, field_type);
            if (child->data().is<ast::types::Initializer>()) {
                lower_initializer(field_target, field_type, child);
            } else {
                ValueId value = lower_expr(child);
                store_to(field_target, value);
            }
        }
        return;
    }

    throw std::runtime_error(
        "hir builder: initializer list cannot initialize scalar"
    );
}

// ------------------------------------------------------------------
// Operators
// ------------------------------------------------------------------

ValueId Builder::emit_binary(
    std::string_view op,
    ValueId lhs,
    ValueId rhs,
    const object_type &result_type
) {
    Instruction::Kind kind;
    if (op == "+") kind = Instruction::Kind::Add;
    else if (op == "-") kind = Instruction::Kind::Sub;
    else if (op == "*") kind = Instruction::Kind::Mul;
    else if (op == "/") kind = Instruction::Kind::Div;
    else if (op == "%") kind = Instruction::Kind::Mod;
    else if (op == "&") kind = Instruction::Kind::And;
    else if (op == "|") kind = Instruction::Kind::Or;
    else if (op == "^") kind = Instruction::Kind::Xor;
    else if (op == "<<") kind = Instruction::Kind::Shl;
    else if (op == ">>") kind = Instruction::Kind::Shr;
    else if (op == "&&") kind = Instruction::Kind::LogicalAnd;
    else if (op == "||") kind = Instruction::Kind::LogicalOr;
    else if (op == "==") kind = Instruction::Kind::Eq;
    else if (op == "!=") kind = Instruction::Kind::Ne;
    else if (op == "<") kind = Instruction::Kind::Lt;
    else if (op == "<=") kind = Instruction::Kind::Le;
    else if (op == ">") kind = Instruction::Kind::Gt;
    else if (op == ">=") kind = Instruction::Kind::Ge;
    else
        throw std::runtime_error(
            "hir builder: unsupported binary operator '" + std::string(op) + "'"
        );

    ValueId result = new_temporary(result_type);
    current_function().binary(kind, result, lhs, rhs);
    return result;
}

ValueId Builder::emit_unary(
    std::string_view op, ValueId operand, const object_type &result_type
) {
    Instruction::Kind kind;
    if (op == "-") kind = Instruction::Kind::Neg;
    else if (op == "~") kind = Instruction::Kind::BitNot;
    else if (op == "!") kind = Instruction::Kind::LogicalNot;
    else
        throw std::runtime_error(
            "hir builder: unsupported unary operator '" + std::string(op) + "'"
        );

    ValueId result = new_temporary(result_type);
    current_function().unary(kind, result, operand);
    return result;
}

ValueId Builder::cast_value(ValueId value, const object_type &target_type) {
    if (same_type(value_type(value), target_type)) return value;
    ValueId result = new_temporary(target_type);
    current_function().cast(result, value, target_type);
    return result;
}

ValueId Builder::emit_offset_arithmetic(
    ValueId base,
    ValueId index,
    const object_type &index_type,
    size_t scale,
    bool subtract,
    const object_type &result_pointer_type
) {
    const object_type uint64 = builtin_type("uint64_t");
    ValueId index_u64 = index;
    if (!same_type(index_type, uint64)) index_u64 = cast_value(index, uint64);

    ValueId offset = index_u64;
    if (scale != 1) {
        ValueId scaled = new_temporary(uint64);
        current_function().binary(
            Instruction::Kind::Mul, scaled, index_u64, index_constant(scale)
        );
        offset = scaled;
    }

    ValueId base_u64 = cast_value(base, uint64);
    ValueId sum = new_temporary(uint64);
    current_function().binary(
        subtract ? Instruction::Kind::Sub : Instruction::Kind::Add,
        sum,
        base_u64,
        offset
    );

    ValueId result = new_temporary(result_pointer_type);
    current_function().cast(result, sum, result_pointer_type);
    return result;
}

ValueId Builder::emit_pointer_arithmetic(
    ValueId pointer,
    const object_type &pointer_type,
    ValueId index,
    const object_type &index_type,
    bool subtract,
    const object_type &result_pointer_type
) {
    object_type element_type = pointer_type.pointee_type(tb_);
    size_t scale = element_type.size_of(tb_);
    if (scale == 0) scale = 1;
    return emit_offset_arithmetic(
        pointer, index, index_type, scale, subtract, result_pointer_type
    );
}

bool Builder::same_type(const object_type &a, const object_type &b) const {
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

// ------------------------------------------------------------------
// Top-level driver
// ------------------------------------------------------------------

std::unique_ptr<TranslationUnit> Builder::run() {
    if (ast_.empty()) return std::move(unit_);

    Node root = ast_.root();

    // First pass: register every function and every global object.  This
    // makes function values available to calls/address-taking and lets global
    // declarations refer to each other in the order accepted by semantics.
    for (Node statement : children(root)) {
        if (statement->data().is<ast::types::Structure>()) continue;
        if (statement->data().is<ast::types::Function>()) {
            register_function(statement);
            continue;
        }
        if (statement->data().is<ast::types::Declare>()) {
            register_global_declaration(statement);
            continue;
        }
        if (statement->data().is<ast::types::Assign>()) {
            auto left = find_child(statement, ast::types::Assign::LEFT);
            if (left.has_value() && (*left)->data().is<ast::types::Declare>()) {
                register_global_declaration(*left);
            }
        }
    }

    auto main_it = functions_.find("main");
    if (main_it == functions_.end())
        throw std::runtime_error(
            "hir builder: no 'main' function found; semantic analysis must "
            "run first"
        );

    // Global initializers are emitted into the prologue of main, in source
    // order.  Semantics guarantees they are constant expressions.
    current_function_ = main_it->second.function;
    scopes_.clear();
    loop_targets_.clear();
    for (Node statement : children(root)) {
        if (statement->data().is<ast::types::Structure>()
            || statement->data().is<ast::types::Function>()
            || statement->data().is<ast::types::Declare>()) {
            continue;
        }
        if (statement->data().is<ast::types::Assign>()) {
            auto left = find_child(statement, ast::types::Assign::LEFT);
            auto right = find_child(statement, ast::types::Assign::RIGHT);
            if (left.has_value() && (*left)->data().is<ast::types::Declare>()) {
                if (right.has_value()) {
                    lower_global_initializer(*left, *right);
                }
                continue;
            }
        }
        lower_stmt(statement);
    }
    current_function_ = nullptr;

    // Second pass: lower function bodies.
    for (Node statement : children(root)) {
        if (statement->data().is<ast::types::Function>()) {
            lower_function(statement);
        }
    }

    return std::move(unit_);
}

} // namespace

std::unique_ptr<TranslationUnit> build_hir(ast::Ast &ast) {
    Builder builder(ast);
    return builder.run();
}

} // namespace hir
