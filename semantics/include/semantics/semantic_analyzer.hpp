#pragma once

#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "ast/ast.hpp"

namespace semantics {

struct SemanticError {
    std::string message;
    ast::source_location location;
};

class SemanticAnalyzer {
  public:
    explicit SemanticAnalyzer(ast::Ast &ast);

    bool analyze();

    // Folds constant unary/binary expressions in place. Returns true
    // when the tree was changed.
    bool fold_constants();

    const std::vector<SemanticError> &errors() const noexcept {
        return errors_;
    }

  private:
    using node = ast::Ast::node_iterator;

    static std::optional<node> find_child(node parent, int label);
    static node require_child(node parent, int label);
    static std::vector<node> children(node parent);

    bool is_declared(const std::string &name) const;
    void declare(const std::string &name, const ast::source_location &loc);
    void add_error(std::string message, const ast::source_location &loc);

    void fold_node(node current);
    void erase_subtree(node current);

    void check_semantics();
    void collect_globals(node root);
    void check_global(node statement);
    void check_stmt(node statement, int loop_depth);
    void check_expr(node expression, int loop_depth);
    void check_assign(node assignment, int loop_depth, bool declaration);
    bool is_lvalue(node expression) const;

    ast::Ast &ast_;
    std::vector<SemanticError> errors_;
    std::vector<std::unordered_set<std::string>> scopes_;
    std::unordered_map<std::string, std::size_t> function_arities_;
    bool changed_ = false;
};

} // namespace semantics
