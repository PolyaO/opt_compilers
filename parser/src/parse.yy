%language "C++"
%require "3.8"
%skeleton "lalr1.cc"
%defines "parser.hpp"
%locations

%define api.namespace {yy}
%define api.parser.class {parse_impl}
%define api.value.type variant
%define api.token.constructor
%define parse.error custom
%expect 1

%parse-param {parser::Parser& parser}
%lex-param {parser::Parser& parser}

%code requires {
  #include "parse_driver/rules.hpp"
}

%code provides {
  namespace yy {
    using parse = parse_impl;
  }
}

%code {
  #include "parse_driver/parse_driver.hpp"
  namespace yy {
    using namespace parser;
    parse::symbol_type yylex(parser::Parser &parser);
  }
}

%start program

%token <std::string> IDENTIFIER "identifier"
%token <std::string> TYPE_ID "type name"
%token <std::string> NUMBER "number literal"
%token <std::string> CHAR_LITERAL "character literal"
%token <std::string> STRING_LITERAL "string literal"
%token INVALID "invalid token"

%token IF "if"
%token ELSE "else"
%token FOR "for"
%token RETURN "return"
%token CONST "const"
%token BREAK "break"
%token CONTINUE "continue"
%token STRUCT "struct"
%token NULLPTR "nullptr"
%token SIZEOF "sizeof"

%token ASSIGN "="
%token PLUS_ASSIGN "+="
%token MINUS_ASSIGN "-="
%token STAR_ASSIGN "*="
%token SLASH_ASSIGN "/="
%token PERCENT_ASSIGN "%="
%token AMP_ASSIGN "&="
%token CARET_ASSIGN "^="
%token PIPE_ASSIGN "|="
%token SHL_ASSIGN "<<="
%token SHR_ASSIGN ">>="

%token OR_OR "||"
%token AND_AND "&&"
%token PIPE "|"
%token CARET "^"
%token AMP "&"
%token EQ_EQ "=="
%token NOT_EQ "!="
%token LT "<"
%token GT ">"
%token LE "<="
%token GE ">="
%token SHL "<<"
%token SHR ">>"
%token PLUS "+"
%token MINUS "-"
%token STAR "*"
%token SLASH "/"
%token PERCENT "%"
%token TILDE "~"
%token BANG "!"
%token ARROW "->"
%token DOT "."
%token LPAREN "("
%token RPAREN ")"
%token LBRACKET "["
%token RBRACKET "]"
%token LBRACE "{"
%token RBRACE "}"
%token COMMA ","
%token SEMICOLON ";"
%token HASH "#"

%right ASSIGN PLUS_ASSIGN MINUS_ASSIGN STAR_ASSIGN SLASH_ASSIGN
       PERCENT_ASSIGN AMP_ASSIGN CARET_ASSIGN PIPE_ASSIGN
       SHL_ASSIGN SHR_ASSIGN
%left OR_OR
%left AND_AND
%left PIPE
%left CARET
%left AMP
%left EQ_EQ NOT_EQ
%left LT GT LE GE
%left SHL SHR
%left PLUS MINUS
%left STAR SLASH PERCENT
%precedence UNARY
%precedence LBRACKET DOT ARROW LPAREN

%type <ast::Ast::node_iterator> program global_stmt stmt block
%type <ast::Ast::node_iterator> expr expr1
%type <ast::Ast::node_iterator> type_spec decl decl_assign initializer init_item
%type <ast::Ast::node_iterator> decl_function decl_struct
%type <std::vector<ast::Ast::node_iterator>> call_args call_args_ne
%type <std::vector<ast::Ast::node_iterator>> decl_list decl_list_ne
%type <std::vector<ast::Ast::node_iterator>> stmt_list
%type <std::vector<ast::Ast::node_iterator>> expr_list expr_list_ne
%type <std::vector<ast::Ast::node_iterator>> type_list type_list_ne
%type <std::vector<ast::Ast::node_iterator>> for_init for_init_ne
%type <std::vector<ast::Ast::node_iterator>> for_step for_step_ne
%type <std::vector<ast::Ast::node_iterator>> struct_fields
%type <std::optional<ast::Ast::node_iterator>> for_cond
%type <bool> const_prefix

%%

  program
  : %empty { $$ = make_root(parser, @$); }
  | program global_stmt { $$ = add_global_stmt(parser, $1, $2); }
  | program HASH IDENTIFIER LPAREN STRING_LITERAL RPAREN { $$ = add_include(parser, $1, @3, $3); }
  ;

  global_stmt
  : decl_assign SEMICOLON { $$ = $1; }
  | decl_function SEMICOLON { $$ = $1; }
  | decl_struct SEMICOLON { $$ = $1; }
  | decl_function block { $$ = connect_with_body(parser, $1, $2); }
  ;

  stmt
  : block { $$ = $1; }
  | decl_assign SEMICOLON { $$ = $1; }
  | expr SEMICOLON { $$ = $1; }
  | RETURN expr SEMICOLON { $$ = make_return(parser, @1, $2); }
  | RETURN SEMICOLON { $$ = make_return_void(parser, @1); }
  | BREAK SEMICOLON { $$ = make_break(parser, @1); }
  | CONTINUE SEMICOLON { $$ = make_continue(parser, @1); }
  | IF LPAREN expr RPAREN stmt { $$ = make_if(parser, @1, $3, $5); }
  | IF LPAREN expr RPAREN stmt ELSE stmt { $$ = make_if_else(parser, @1, $3, $5, $7); }
  | FOR LPAREN for_init SEMICOLON for_cond SEMICOLON for_step RPAREN stmt { $$ = make_for(parser, @1, std::move($3), $5, std::move($7), $9); }
  ;

  block
  : LBRACE stmt_list RBRACE { $$ = make_block(parser, @1, std::move($2)); };

  stmt_list
  : %empty { $$ = {}; }
  | stmt_list stmt { $$ = append_node(std::move($1), $2); }
  ;

  for_init
  : %empty { $$ = {}; }
  | for_init_ne { $$ = std::move($1); }
  ;

  for_init_ne
  : decl_assign { $$ = make_list($1); }
  | for_init_ne COMMA decl_assign { $$ = append_node(std::move($1), $3); }
  ;

  for_cond
  : %empty { $$ = std::nullopt; }
  | expr { $$ = $1; }
  ;

  for_step
  : %empty { $$ = {}; }
  | for_step_ne { $$ = std::move($1); }
  ;

  for_step_ne
  : expr { $$ = make_list($1); }
  | for_step_ne COMMA expr { $$ = append_node(std::move($1), $3); }
  ;

  decl_assign
  : decl { $$ = $1; }
  | decl ASSIGN expr { $$ = make_assign(parser, $1, @2, $3); }
  | decl ASSIGN initializer { $$ = make_assign(parser, $1, @2, $3); }
  ;

  decl_function
  : decl LPAREN decl_list RPAREN { $$ = make_fn_decl(parser, $1, $1->data().loc, std::move($3)); }
  ;

  decl_struct
  : STRUCT TYPE_ID { $$ = make_struct_def(parser, @2, $2); }
  | STRUCT TYPE_ID LBRACE struct_fields RBRACE { $$ = make_struct_decl(parser, @2, $2, std::move($4)); }
  ;

  decl_list
  : %empty { $$ = {}; }
  | decl_list_ne { $$ = std::move($1); }
  ;

  decl_list_ne
  : decl { $$ = make_list($1); }
  | decl_list_ne COMMA decl { $$ = append_node(std::move($1), $3); }
  ;

  struct_fields
  : %empty { $$ = {}; }
  | struct_fields decl SEMICOLON { $$ = append_node(std::move($1), $2); }
  ;

  type_list
  : %empty { $$ = {}; }
  | type_list_ne { $$ = std::move($1); }
  ;

  type_list_ne
  : type_spec { $$ = make_list($1); }
  | type_list_ne COMMA type_spec { $$ = append_node(std::move($1), $3); }
  ;

  call_args
  : %empty { $$ = {}; }
  | call_args_ne { $$ = std::move($1); }
  ;

  call_args_ne
  : expr { $$ = make_list($1); }
  | call_args_ne COMMA expr { $$ = append_node(std::move($1), $3); }
  ;

  initializer
  : LBRACKET expr_list RBRACKET { $$ = make_initializer(parser, @1, std::move($2)); }
  ;

  init_item
  : expr { $$ = $1; }
  | initializer { $$ = $1; }
  ;

  expr_list
  : %empty { $$ = {}; }
  | expr_list_ne { $$ = std::move($1); }
  | expr_list_ne COMMA { $$ = std::move($1); }
  ;

  expr_list_ne
  : init_item { $$ = make_list($1); }
  | expr_list_ne COMMA init_item { $$ = append_node(std::move($1), $3); }
  ;

  const_prefix
  : %empty { $$ = false; }
  | CONST const_prefix { $$ = true; }
  ;

  type_spec
  : const_prefix TYPE_ID { $$ = make_type_spec(parser, @2, $2, $1); }
  | type_spec STAR { $$ = add_deref(parser, $1, @2); }
  | type_spec CONST STAR { $$ = add_const_deref(parser, $1, @3); }
  | type_spec LBRACKET expr RBRACKET { $$ = add_subscript(parser, $1, @2, $3); }
  | type_spec LPAREN type_list RPAREN { $$ = add_call_sign(parser, $1, std::move($3)); }
  ;

  decl
  : type_spec IDENTIFIER { $$ = make_decl(parser, $1, @2, $2); }
  ;

  expr
  : expr1 { $$ = $1; }
  | expr OR_OR expr { $$ = make_binary_op(parser, $1, @2, "||", $3); }
  | expr AND_AND expr { $$ = make_binary_op(parser, $1, @2, "&&", $3); }
  | expr PIPE expr { $$ = make_binary_op(parser, $1, @2, "|", $3); }
  | expr CARET expr { $$ = make_binary_op(parser, $1, @2, "^", $3); }
  | expr AMP expr { $$ = make_binary_op(parser, $1, @2, "&", $3); }
  | expr EQ_EQ expr { $$ = make_binary_op(parser, $1, @2, "==", $3); }
  | expr NOT_EQ expr { $$ = make_binary_op(parser, $1, @2, "!=", $3); }
  | expr LT expr { $$ = make_binary_op(parser, $1, @2, "<", $3); }
  | expr GT expr { $$ = make_binary_op(parser, $1, @2, ">", $3); }
  | expr LE expr { $$ = make_binary_op(parser, $1, @2, "<=", $3); }
  | expr GE expr { $$ = make_binary_op(parser, $1, @2, ">=", $3); }
  | expr SHL expr { $$ = make_binary_op(parser, $1, @2, "<<", $3); }
  | expr SHR expr { $$ = make_binary_op(parser, $1, @2, ">>", $3); }
  | expr PLUS expr { $$ = make_binary_op(parser, $1, @2, "+", $3); }
  | expr MINUS expr { $$ = make_binary_op(parser, $1, @2, "-", $3); }
  | expr STAR expr { $$ = make_binary_op(parser, $1, @2, "*", $3); }
  | expr SLASH expr { $$ = make_binary_op(parser, $1, @2, "/", $3); }
  | expr PERCENT expr { $$ = make_binary_op(parser, $1, @2, "%", $3); }
  | expr ASSIGN expr { $$ = make_assign(parser, $1, @2, $3); }
  | expr PLUS_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "+=", $3); }
  | expr MINUS_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "-=", $3); }
  | expr STAR_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "*=", $3); }
  | expr SLASH_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "/=", $3); }
  | expr PERCENT_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "%=", $3); }
  | expr AMP_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "&=", $3); }
  | expr CARET_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "^=", $3); }
  | expr PIPE_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "|=", $3); }
  | expr SHL_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, "<<=", $3); }
  | expr SHR_ASSIGN expr { $$ = make_binary_assign(parser, $1, @2, ">>=", $3); }
  ;

  expr1
  : NUMBER { $$ = make_literal(parser, @1, $1); }
  | CHAR_LITERAL { $$ = make_literal(parser, @1, $1); }
  | STRING_LITERAL { $$ = make_string_literal(parser, @1, $1); }
  | IDENTIFIER { $$ = make_id(parser, @1, $1); }
  | NULLPTR { $$ = make_nullptr(parser, @1); }
  | SIZEOF LPAREN expr RPAREN { $$ = make_sizeof(parser, @1, $3); }
  | SIZEOF LPAREN type_spec RPAREN { $$ = make_sizeof(parser, @1, $3); }
  | AMP expr1 %prec UNARY { $$ = make_address(parser, @1, $2); }
  | STAR expr1 %prec UNARY { $$ = make_dereference(parser, @1, $2); }
  | MINUS expr1 %prec UNARY { $$ = make_unary_op(parser, @1, "-", $2); }
  | TILDE expr1 %prec UNARY { $$ = make_unary_op(parser, @1, "~", $2); }
  | BANG expr1 %prec UNARY { $$ = make_unary_op(parser, @1, "!", $2); }
  | expr1 LBRACKET expr RBRACKET { $$ = make_subscript(parser, $1, @2, $3); }
  | expr1 DOT IDENTIFIER { $$ = make_dot_member(parser, $1, @3, $3); }
  | expr1 ARROW IDENTIFIER { $$ = make_edge_member(parser, $1, @3, $3); }
  | LPAREN expr RPAREN { $$ = $2; }
  | expr1 LPAREN call_args RPAREN { $$ = make_call(parser, $1, std::move($3)); }
  | HASH IDENTIFIER LPAREN call_args RPAREN { $$ = make_macro(parser, @2, $2, std::move($4)); }
  | LPAREN type_spec RPAREN expr1 %prec UNARY { $$ = make_cast(parser, $2, $4); }
  ;

%%
