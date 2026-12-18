#include "semantics/semantic_analyzer.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "ast/types.hpp"

namespace semantics {

using namespace ast::types;

SemanticAnalyzer::SemanticAnalyzer(ast::Ast &ast) : ast_(ast) {}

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

std::vector<SemanticAnalyzer::node> SemanticAnalyzer::children(node parent) {
    std::vector<node> result;
    for (auto edge : parent->edges_out()) result.push_back(edge->end());
    return result;
}

bool SemanticAnalyzer::is_declared(const std::string &name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        if (it->contains(name)) return true;
    }
    return false;
}

void SemanticAnalyzer::add_error(
    std::string message, const ast::source_location &loc
) {
    for (const auto &error : errors_) {
        if (error.message == message
            && error.location.begin.line == loc.begin.line
            && error.location.begin.column == loc.begin.column)
            return;
    }
    errors_.push_back(SemanticError{std::move(message), loc});
}

void SemanticAnalyzer::declare(
    const std::string &name, const ast::source_location &loc
) {
    if (scopes_.empty()) scopes_.emplace_back();
    if (!scopes_.back().insert(name).second) {
        add_error("redefinition of '" + name + "'", loc);
    }
}

void SemanticAnalyzer::erase_subtree(node current) {
    std::vector<node> kids = children(current);
    for (node child : kids) erase_subtree(child);
    ast_.erase(current);
}

void SemanticAnalyzer::fold_node(node current) {
    std::vector<node> kids = children(current);
    for (node child : kids) fold_node(child);

    auto replace_with_literal = [&](Literal folded) {
        std::vector<node> old_children = children(current);
        std::vector<ast::Ast::edge_iterator> old_edges;
        for (auto edge : current->edges_out()) old_edges.push_back(edge);
        for (auto edge : old_edges) ast_.erase_edge(edge);

        current->data().value = std::move(folded);
        changed_ = true;

        for (node child : old_children) erase_subtree(child);
    };

    if (current->data().is<BinaryOp>()) {
        auto left = find_child(current, BinaryOp::LEFT);
        auto right = find_child(current, BinaryOp::RIGHT);
        if (!left.has_value() || !right.has_value()) return;
        if (!(*left)->data().is<Literal>() || !(*right)->data().is<Literal>())
            return;

        std::string op = current->data().get<BinaryOp>().op;
        const Literal &lhs = (*left)->data().get<Literal>();
        const Literal &rhs = (*right)->data().get<Literal>();
        try {
            Literal folded = lhs.apply(op, rhs);
            replace_with_literal(std::move(folded));
        } catch (const std::exception &error) {
            std::string what = error.what();
            if (what == "division by zero")
                add_error("division by zero", current->data().loc);
            else
                add_error(
                    "constant folding error: " + what, current->data().loc
                );
        }
    } else if (current->data().is<UnaryOp>()) {
        auto arg = find_child(current, UnaryOp::ARG);
        if (!arg.has_value() || !(*arg)->data().is<Literal>()) return;

        std::string op = current->data().get<UnaryOp>().op;
        const Literal &value = (*arg)->data().get<Literal>();
        try {
            Literal folded = value.apply(op);
            replace_with_literal(std::move(folded));
        } catch (const std::exception &error) {
            add_error(
                std::string("constant folding error: ") + error.what(),
                current->data().loc
            );
        }
    }
}

bool SemanticAnalyzer::fold_constants() {
    errors_.clear();
    changed_ = false;
    if (ast_.empty()) return false;
    fold_node(ast_.root());
    return changed_;
}

void SemanticAnalyzer::collect_globals(node root) {
    for (node statement : children(root)) {
        if (statement->data().is<Declare>()) {
            const auto &decl = statement->data().get<Declare>();
            declare(decl.name, statement->data().loc);
        } else if (statement->data().is<Assign>()) {
            auto left = find_child(statement, Assign::LEFT);
            if (left.has_value() && (*left)->data().is<Declare>()) {
                const auto &decl = (*left)->data().get<Declare>();
                declare(decl.name, (*left)->data().loc);
            }
        } else if (statement->data().is<Function>()) {
            auto decl = find_child(statement, Function::DECL);
            if (decl.has_value() && (*decl)->data().is<Declare>()) {
                const auto &declaration = (*decl)->data().get<Declare>();
                if (scopes_.empty()) scopes_.emplace_back();
                // A prototype and its definition may share a name.
                scopes_.back().insert(declaration.name);

                std::size_t arity = 0;
                for (auto edge : statement->edges_out()) {
                    if (edge->data().label >= Function::ARG0) ++arity;
                }
                function_arities_[declaration.name] = arity;
            }
        }
    }
}

void SemanticAnalyzer::check_global(node statement) {
    if (statement->data().is<Declare>()) {
        check_expr(statement, 0);
        return;
    }

    if (statement->data().is<Assign>()) {
        auto left = find_child(statement, Assign::LEFT);
        if (left.has_value() && (*left)->data().is<Declare>()) {
            check_expr(*left, 0);
            auto right = find_child(statement, Assign::RIGHT);
            if (right.has_value()) check_expr(*right, 0);
        } else {
            check_assign(statement, 0, true);
        }
        return;
    }

    if (statement->data().is<Function>()) {
        auto decl = find_child(statement, Function::DECL);
        if (decl.has_value()) check_expr(*decl, 0);

        scopes_.emplace_back();
        for (auto edge : statement->edges_out()) {
            if (edge->data().label < Function::ARG0) continue;
            node argument = edge->end();
            if (argument->data().is<Declare>()) {
                const auto &arg = argument->data().get<Declare>();
                declare(arg.name, argument->data().loc);
            }
            check_expr(argument, 0);
        }

        auto body = find_child(statement, Function::BODY);
        if (body.has_value()) check_stmt(*body, 0);
        scopes_.pop_back();
        return;
    }

    if (statement->data().is<Structure>()) {
        check_expr(statement, 0);
        return;
    }

    check_expr(statement, 0);
}

void SemanticAnalyzer::check_stmt(node statement, int loop_depth) {
    if (statement->data().is<Block>()) {
        scopes_.emplace_back();
        for (node child : children(statement)) {
            check_stmt(child, loop_depth);
        }
        scopes_.pop_back();
        return;
    }

    if (statement->data().is<Declare>()) {
        const auto &decl = statement->data().get<Declare>();
        declare(decl.name, statement->data().loc);
        check_expr(statement, loop_depth);
        return;
    }

    if (statement->data().is<Assign>()) {
        check_assign(statement, loop_depth, false);
        return;
    }

    if (statement->data().is<If>()) {
        auto cond = find_child(statement, If::COND);
        auto then_branch = find_child(statement, If::IF_STMT);
        auto else_branch = find_child(statement, If::ELSE_STMT);
        if (cond.has_value()) check_expr(*cond, loop_depth);
        if (then_branch.has_value()) check_stmt(*then_branch, loop_depth);
        if (else_branch.has_value()) check_stmt(*else_branch, loop_depth);
        return;
    }

    if (statement->data().is<For>()) {
        scopes_.emplace_back();
        auto init = find_child(statement, For::INIT);
        if (init.has_value()) {
            for (node child : children(*init)) {
                check_stmt(child, loop_depth);
            }
        }
        auto cond = find_child(statement, For::COND);
        if (cond.has_value()) check_expr(*cond, loop_depth);
        auto step = find_child(statement, For::STEP);
        if (step.has_value()) {
            for (node child : children(*step)) {
                check_stmt(child, loop_depth);
            }
        }
        auto body = find_child(statement, For::STMT);
        if (body.has_value()) check_stmt(*body, loop_depth + 1);
        scopes_.pop_back();
        return;
    }

    if (statement->data().is<Return>()) {
        auto value = find_child(statement, 0);
        if (value.has_value()) check_expr(*value, loop_depth);
        return;
    }

    if (statement->data().is<Break>()) {
        if (loop_depth == 0)
            add_error(
                "break statement outside of a loop", statement->data().loc
            );
        return;
    }

    if (statement->data().is<Continue>()) {
        if (loop_depth == 0)
            add_error(
                "continue statement outside of a loop", statement->data().loc
            );
        return;
    }

    check_expr(statement, loop_depth);
}

void SemanticAnalyzer::check_assign(
    node assignment, int loop_depth, bool declaration
) {
    auto left = find_child(assignment, Assign::LEFT);
    auto right = find_child(assignment, Assign::RIGHT);
    if (left.has_value()) {
        if ((*left)->data().is<Declare>()) {
            if (!declaration) {
                const auto &decl = (*left)->data().get<Declare>();
                declare(decl.name, (*left)->data().loc);
            }
            check_expr(*left, loop_depth);
        } else {
            if (!is_lvalue(*left))
                add_error("assignment to non-lvalue", (*left)->data().loc);
            check_expr(*left, loop_depth);
        }
    }
    if (right.has_value()) check_expr(*right, loop_depth);
}

bool SemanticAnalyzer::is_lvalue(node expression) const {
    return expression->data().is<ID>() || expression->data().is<Subscript>()
        || expression->data().is<Deref>() || expression->data().is<Get>();
}

void SemanticAnalyzer::check_expr(node expression, int loop_depth) {
    if (expression->data().is<ID>()) {
        const auto &id = expression->data().get<ID>();
        if (!is_declared(id.name))
            add_error(
                "use of undeclared identifier '" + id.name + "'",
                expression->data().loc
            );
        return;
    }

    if (expression->data().is<Call>()) {
        auto callee = find_child(expression, Call::EXPR);
        if (callee.has_value()) {
            // External functions (for example from `#include`d files or
            // built-ins) are resolved later, so an unresolved callee name is
            // not reported here. Other callee expressions are checked.
            if ((*callee)->data().is<ID>()) {
                const auto &name = (*callee)->data().get<ID>().name;
                auto known = function_arities_.find(name);
                if (known != function_arities_.end()) {
                    std::size_t argument_count = 0;
                    for (auto edge : expression->edges_out()) {
                        if (edge->data().label >= Call::ARG0) ++argument_count;
                    }
                    if (argument_count != known->second) {
                        add_error(
                            "wrong number of arguments to '" + name
                                + "': expected " + std::to_string(known->second)
                                + ", got " + std::to_string(argument_count),
                            expression->data().loc
                        );
                    }
                }
            } else {
                check_expr(*callee, loop_depth);
            }
        }
        for (auto edge : expression->edges_out()) {
            if (edge->data().label >= Call::ARG0)
                check_expr(edge->end(), loop_depth);
        }
        return;
    }

    if (expression->data().is<Assign>()) {
        check_assign(expression, loop_depth, false);
        return;
    }

    if (expression->data().is<BinaryOp>()) {
        auto left = find_child(expression, BinaryOp::LEFT);
        auto right = find_child(expression, BinaryOp::RIGHT);
        if (left.has_value()) check_expr(*left, loop_depth);
        if (right.has_value()) check_expr(*right, loop_depth);
        const auto &op = expression->data().get<BinaryOp>().op;
        if ((op == "/" || op == "%") && right.has_value()
            && (*right)->data().is<Literal>()
            && (*right)->data().get<Literal>().value == 0) {
            add_error("division by zero", expression->data().loc);
        }
        return;
    }

    for (node child : children(expression)) { check_expr(child, loop_depth); }
}

void SemanticAnalyzer::check_semantics() {
    scopes_.clear();
    function_arities_.clear();
    scopes_.emplace_back();
    if (ast_.empty()) return;

    node root = ast_.root();
    collect_globals(root);
    for (node statement : children(root)) check_global(statement);
    scopes_.clear();
}

bool SemanticAnalyzer::analyze() {
    errors_.clear();
    fold_constants();
    check_semantics();
    return errors_.empty();
}

} // namespace semantics
