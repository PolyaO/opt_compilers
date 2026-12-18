#pragma once

#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "parse_driver/parse_driver.hpp"

namespace parser {

using node = ast::Ast::node_iterator;
using list = std::vector<node>;
using str = std::string_view;
using ast::source_location;

template <typename T, typename... Args>
inline node
create_node(Parser &parser, const source_location &loc, Args &&...args) {
    source_location tagged = loc;
    if (tagged.begin.filename == nullptr) {
        const std::string *file = &parser.filename();
        tagged.begin.filename = file;
        tagged.end.filename = file;
    }
    return parser.ast().make_node<T>(tagged, T(std::forward<Args>(args)...));
}

inline node make_root(Parser &parser, const source_location &loc) {
    source_location tagged = loc;
    if (tagged.begin.filename == nullptr) {
        const std::string *file = &parser.filename();
        tagged.begin.filename = file;
        tagged.end.filename = file;
    }
    node root =
        parser.ast().make_node<ast::types::Root>(tagged, ast::types::Root{});
    parser.ast().set_root(root);
    return root;
}

inline list make_list(node value) { return list{value}; }

inline list append_node(list values, node value) {
    values.push_back(value);
    return values;
}

inline node
make_decl(Parser &parser, node type, const source_location &id_loc, str id) {
    node result = create_node<ast::types::Declare>(parser, id_loc, id);
    parser.ast().connect(result, type, ast::types::Declare::TYPE);
    return result;
}

inline node
make_fn_decl(Parser &parser, node decl, const source_location &loc, list args) {
    node result =
        create_node<ast::types::Function>(parser, loc, ast::types::Function{});
    parser.ast().connect(result, decl, ast::types::Function::DECL);
    int index = ast::types::Function::ARG0;
    for (node arg : args) { parser.ast().connect(result, arg, index++); }
    return result;
}

inline node
make_struct_def(Parser &parser, const source_location &id_loc, str id) {
    node type = create_node<ast::types::TypeSpec>(parser, id_loc, id);
    node result = create_node<ast::types::Structure>(
        parser, id_loc, ast::types::Structure{}
    );
    parser.ast().connect(result, type, ast::types::Structure::TYPE);
    return result;
}

inline node make_struct_decl(
    Parser &parser, const source_location &id_loc, str id, list fields
) {
    node result = make_struct_def(parser, id_loc, id);
    result->data().get<ast::types::Structure>().has_body = true;
    int index = ast::types::Structure::FIELD0;
    for (node field : fields) { parser.ast().connect(result, field, index++); }
    return result;
}

inline node make_block(Parser &parser, const source_location &loc, list stmts) {
    node result =
        create_node<ast::types::Block>(parser, loc, ast::types::Block{});
    for (node stmt : stmts) { parser.ast().connect_back(result, stmt); }
    return result;
}

inline node
make_address(Parser &parser, const source_location &loc, node value) {
    node result =
        create_node<ast::types::Addr>(parser, loc, ast::types::Addr{});
    parser.ast().connect(result, value, 0);
    return result;
}

inline node
make_dereference(Parser &parser, const source_location &loc, node value) {
    node result =
        create_node<ast::types::Deref>(parser, loc, ast::types::Deref{});
    parser.ast().connect(result, value, ast::types::Deref::BASE);
    return result;
}

inline node make_subscript(
    Parser &parser, node value, const source_location &loc, node index
) {
    node result = create_node<ast::types::Subscript>(
        parser, loc, ast::types::Subscript{}
    );
    parser.ast().connect(result, value, ast::types::Subscript::VALUE);
    parser.ast().connect(result, index, ast::types::Subscript::IDX);
    return result;
}

inline node make_edge_member(
    Parser &parser, node base, const source_location &id_loc, str id
) {
    node result = create_node<ast::types::Get>(parser, id_loc, id);
    node deref =
        create_node<ast::types::Deref>(parser, id_loc, ast::types::Deref{});
    parser.ast().connect(deref, base, ast::types::Deref::BASE);
    parser.ast().connect(result, deref, ast::types::Get::BASE);
    return result;
}

inline node make_dot_member(
    Parser &parser, node base, const source_location &id_loc, str id
) {
    node result = create_node<ast::types::Get>(parser, id_loc, id);
    parser.ast().connect(result, base, ast::types::Get::BASE);
    return result;
}

inline node make_cast(Parser &parser, node type, node expr) {
    source_location loc = type->data().loc;
    node result =
        create_node<ast::types::Cast>(parser, loc, ast::types::Cast{});
    parser.ast().connect(result, type, ast::types::Cast::TYPE);
    parser.ast().connect(result, expr, ast::types::Cast::VALUE);
    return result;
}

inline node make_if(
    Parser &parser, const source_location &loc, node cond, node then_branch
) {
    node result = create_node<ast::types::If>(parser, loc, ast::types::If{});
    parser.ast().connect(result, cond, ast::types::If::COND);
    parser.ast().connect(result, then_branch, ast::types::If::IF_STMT);
    return result;
}

inline node make_if_else(
    Parser &parser,
    const source_location &loc,
    node cond,
    node then_branch,
    node else_branch
) {
    node result = create_node<ast::types::If>(parser, loc, ast::types::If{});
    parser.ast().connect(result, cond, ast::types::If::COND);
    parser.ast().connect(result, then_branch, ast::types::If::IF_STMT);
    parser.ast().connect(result, else_branch, ast::types::If::ELSE_STMT);
    return result;
}

inline node
make_return(Parser &parser, const source_location &loc, node value) {
    node result =
        create_node<ast::types::Return>(parser, loc, ast::types::Return{});
    parser.ast().connect(result, value, 0);
    return result;
}

inline node make_call(Parser &parser, node callee, list args) {
    node result = create_node<ast::types::Call>(
        parser, callee->data().loc, ast::types::Call{}
    );
    parser.ast().connect(result, callee, ast::types::Call::EXPR);
    int index = ast::types::Call::ARG0;
    for (node arg : args) { parser.ast().connect(result, arg, index++); }
    return result;
}

inline node make_macro(
    Parser &parser, const source_location &name_loc, str name, list args
) {
    node result = create_node<ast::types::Macro>(parser, name_loc, name);
    int index = ast::types::Macro::ARG0;
    for (node arg : args) {
        node type = create_node<ast::types::TypeSpec>(
            parser, arg->data().loc, "uint64_t"
        );
        node cast = make_cast(parser, type, arg);
        parser.ast().connect(result, cast, index++);
    }
    return result;
}

inline node make_for(
    Parser &parser,
    const source_location &for_loc,
    list init,
    std::optional<node> cond,
    list step,
    node body
) {
    node result =
        create_node<ast::types::For>(parser, for_loc, ast::types::For{});
    node init_node = create_node<ast::types::ForInit>(
        parser, for_loc, ast::types::ForInit{}
    );
    node step_node = create_node<ast::types::ForStep>(
        parser, for_loc, ast::types::ForStep{}
    );
    parser.ast().connect(result, init_node, ast::types::For::INIT);
    if (cond.has_value()) {
        parser.ast().connect(result, cond.value(), ast::types::For::COND);
    }
    parser.ast().connect(result, step_node, ast::types::For::STEP);
    parser.ast().connect(result, body, ast::types::For::STMT);

    if (!init.empty()) {
        init_node->data().loc = init.front()->data().loc;
        for (node stmt : init) parser.ast().connect_back(init_node, stmt);
    }
    if (!step.empty()) {
        step_node->data().loc = step.front()->data().loc;
        for (node stmt : step) parser.ast().connect_back(step_node, stmt);
    }
    return result;
}

inline node make_type_spec(
    Parser &parser, const source_location &id_loc, str id, bool is_const
) {
    node result = create_node<ast::types::TypeSpec>(parser, id_loc, id);
    if (is_const) result->data().get<ast::types::TypeSpec>().add_const();
    return result;
}

inline node add_const_to_type(Parser &, node type) {
    type->data().get<ast::types::TypeSpec>().add_const();
    return type;
}

inline node
add_deref(Parser &parser, node type, const source_location &star_loc) {
    node child = create_node<ast::types::Ptr>(parser, star_loc, false);
    parser.ast().connect_back(type, child);
    return type;
}

inline node
add_const_deref(Parser &parser, node type, const source_location &star_loc) {
    node child = create_node<ast::types::Ptr>(parser, star_loc, true);
    parser.ast().connect_back(type, child);
    return type;
}

inline node add_call_sign(Parser &parser, node type, list args) {
    node child = create_node<ast::types::CallSign>(
        parser, type->data().loc, ast::types::CallSign{}
    );
    for (node arg : args) parser.ast().connect_back(child, arg);
    parser.ast().connect_back(type, child);
    return type;
}

inline node add_subscript(
    Parser &parser, node type, const source_location &lbracket_loc, node expr
) {
    node child =
        create_node<ast::types::Arr>(parser, lbracket_loc, ast::types::Arr{});
    parser.ast().connect(child, expr, ast::types::Arr::SIZE);
    parser.ast().connect_back(type, child);
    return type;
}

inline node add_global_stmt(Parser &parser, node root, node stmt) {
    parser.ast().connect_back(root, stmt);
    return root;
}

inline node add_include(
    Parser &parser, node root, const source_location &name_loc, str name
) {
    if (name != "include") {
        parser.add_error(
            std::format("`#{}` is not allowed at global scope", name), name_loc
        );
    }
    return root;
}

inline node connect_with_body(Parser &parser, node fn_decl, node block) {
    parser.ast().connect(fn_decl, block, ast::types::Function::BODY);
    return fn_decl;
}

inline node make_binary_op(
    Parser &parser, node left, const source_location &op_loc, str op, node right
) {
    node result = create_node<ast::types::BinaryOp>(parser, op_loc, op);
    parser.ast().connect(result, left, ast::types::BinaryOp::LEFT);
    parser.ast().connect(result, right, ast::types::BinaryOp::RIGHT);
    return result;
}

inline node make_assign(
    Parser &parser, node left, const source_location &op_loc, node right
) {
    node result =
        create_node<ast::types::Assign>(parser, op_loc, ast::types::Assign{});
    parser.ast().connect(result, left, ast::types::Assign::LEFT);
    parser.ast().connect(result, right, ast::types::Assign::RIGHT);
    return result;
}

inline node make_binary_assign(
    Parser &parser, node left, const source_location &op_loc, str op, node right
) {
    node operation = make_binary_op(
        parser, left, op_loc, op.substr(0, op.size() - 1), right
    );
    node lhs = parser.ast().duplicate_subtree(left);
    node result = create_node<ast::types::Assign>(parser, op_loc, op);
    parser.ast().connect(result, lhs, ast::types::Assign::LEFT);
    parser.ast().connect(result, operation, ast::types::Assign::RIGHT);
    return result;
}

inline node make_unary_op(
    Parser &parser, const source_location &op_loc, str op, node value
) {
    node result = create_node<ast::types::UnaryOp>(parser, op_loc, op);
    parser.ast().connect(result, value, ast::types::UnaryOp::ARG);
    return result;
}

inline node make_nullptr(Parser &parser, const source_location &loc) {
    node literal = create_node<ast::types::Literal>(parser, loc, "0uL");
    node type = create_node<ast::types::TypeSpec>(parser, loc, "void_t");
    add_deref(parser, type, loc);
    return make_cast(parser, type, literal);
}

inline node
make_sizeof(Parser &parser, const source_location &loc, node child) {
    node result =
        create_node<ast::types::SizeOf>(parser, loc, ast::types::SizeOf{});
    parser.ast().connect(result, child, ast::types::SizeOf::OF);
    return result;
}

inline node
make_initializer(Parser &parser, const source_location &loc, list values) {
    node result = create_node<ast::types::Initializer>(
        parser, loc, ast::types::Initializer{}
    );
    for (node value : values) parser.ast().connect_back(result, value);
    return result;
}

inline node make_literal(Parser &parser, const source_location &loc, str text) {
    return create_node<ast::types::Literal>(parser, loc, text);
}

inline node
make_string_literal(Parser &parser, const source_location &loc, str text) {
    return create_node<ast::types::StringLiteral>(parser, loc, text);
}

inline node make_id(Parser &parser, const source_location &loc, str text) {
    return create_node<ast::types::ID>(parser, loc, text);
}

inline node make_return_void(Parser &parser, const source_location &loc) {
    return create_node<ast::types::Return>(parser, loc, ast::types::Return{});
}

inline node make_break(Parser &parser, const source_location &loc) {
    return create_node<ast::types::Break>(parser, loc, ast::types::Break{});
}

inline node make_continue(Parser &parser, const source_location &loc) {
    return create_node<ast::types::Continue>(
        parser, loc, ast::types::Continue{}
    );
}

} // namespace parser
