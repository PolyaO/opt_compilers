#pragma once

#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <unordered_map>
#include <vector>

#include "ast/ast.hpp"
#include "semantics/type_info.hpp"

namespace semantics {

struct SemanticError {
    std::string message;
    ast::source_location location;
};

class SemanticAnalyzer {
  public:
    explicit SemanticAnalyzer(ast::Ast &ast);

    bool analyze();

    const std::vector<SemanticError> &errors() const noexcept {
        return errors_;
    }

  private:
    using node = ast::Ast::node_iterator;
    using edge = ast::Ast::edge_iterator;
    using Type = semantics::object_type;

    struct Symbol {
        enum class Kind { Variable, Function };
        Kind kind = Kind::Variable;
        Type type;
        bool is_global = false;
        bool is_defined = false;
    };

    struct FunctionState {
        Type return_type;
        bool is_main = false;
        bool is_void = false;
        bool saw_return = false;
    };

    enum class ConstStatus { NotConstant, Value, Error };

    struct ConstEval {
        ConstStatus status = ConstStatus::NotConstant;
        // Present for integer-valued constants. Constant expressions that
        // produce an address (e.g. a string literal) are valid constants but
        // have no integer value at the AST stage.
        std::optional<ast::types::Literal> value;
    };

    static std::optional<node> find_child(node parent, int label);
    static node require_child(node parent, int label);

    std::optional<Symbol> lookup_symbol(const std::string &name) const;

    bool declare_symbol(
        const std::string &name, Symbol symbol, const ast::source_location &loc
    );
    void add_error(std::string message, const ast::source_location &loc);

    void check_semantics();
    bool check_global(node statement);
    void check_structure(node structure);
    void check_function(node function);
    bool check_block(node block, bool reuse_scope);
    bool check_stmt(node statement);

    std::optional<Type> check_declaration(
        node declaration_node, std::optional<node> init_node, bool is_global
    );
    std::optional<Type> check_assignment(node assign_node);
    std::optional<Type> check_expr(node expression);
    std::optional<Type> check_type_spec(node type_spec);

    bool validate_object_type(
        const Type &type,
        bool allow_bare_void,
        bool allow_bare_function,
        const std::string &what,
        const ast::source_location &loc
    );

    bool validate_initializer(
        node initializer, const Type &destination, bool is_global
    );

    std::optional<Type>
    resolve_type_node(node type_spec, bool allow_bare_function);

    Type builtin_integer(uint8_t size, bool is_signed) const;
    Type builtin_named(std::string_view name) const;
    Type int32_type() const;
    Type string_type() const;
    Type uint64_type() const;
    Type make_function_type(
        const Type &return_type, const std::vector<Type> &params
    );
    Type decay_array(const Type &type) const;

    bool types_equal_exact(const Type &a, const Type &b) const;
    bool types_equal_ignore_const(const Type &a, const Type &b) const;
    bool top_is_const(const Type &type) const;
    bool has_writable_const(const Type &type) const;
    bool struct_has_const_field(unsigned type_id) const;
    bool aggregate_has_const_field(const Type &type) const;
    bool is_void_pointer(const Type &type) const;
    bool is_array_pointer_like(const Type &type) const;
    bool is_lvalue(node expression) const;
    bool assignment_compatible(
        const Type &dest,
        const Type &src,
        bool for_argument,
        std::optional<node> source_expr = std::nullopt
    ) const;
    bool const_safe(const Type &dest, const Type &src) const;
    bool is_object_complete_by_value(const Type &type) const;

    ConstEval eval_const(node expression);
    uint8_t pointer_size() const;

    ast::Ast &ast_;
    semantics::TypeTable &tb_;
    std::vector<SemanticError> errors_;
    std::vector<std::unordered_map<std::string, Symbol>> scopes_;
    std::vector<FunctionState> functions_;
    int loop_depth_ = 0;
    bool changed_ = false;
    bool main_defined_ = false;
    bool main_missing_reported_ = false;
};

} // namespace semantics
