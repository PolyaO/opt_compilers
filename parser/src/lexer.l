%option noyywrap nounput noinput 8bit

%{
#include <string>

#include "parse_driver/parse_driver.hpp"
#include "parser.hpp"

#define YY_DECL yy::parse_impl::symbol_type yylex_impl(parser::Parser &p)

namespace {

void advance_location(yy::location &loc, const char *text, int length) {
    for (int i = 0; i < length; ++i) {
        if (text[i] == '\n')
            loc.lines(1);
        else
            loc.columns(1);
    }
}

} // namespace

#define YY_USER_ACTION             \
    do {                           \
        loc.step();                \
        advance_location(loc, yytext, yyleng); \
    } while (false);
%}

%%

%{
    yy::location &loc = p.location;
    loc.step();
%}

"//"[^\n]*                    ;

[ \t\r\n]+                    ;

"if"                          return yy::parse::make_IF(loc);
"else"                        return yy::parse::make_ELSE(loc);
"for"                         return yy::parse::make_FOR(loc);
"return"                      return yy::parse::make_RETURN(loc);
"const"                       return yy::parse::make_CONST(loc);
"break"                       return yy::parse::make_BREAK(loc);
"continue"                    return yy::parse::make_CONTINUE(loc);
"struct"                      return yy::parse::make_STRUCT(loc);
"nullptr"                     return yy::parse::make_NULLPTR(loc);
"sizeof"                      return yy::parse::make_SIZEOF(loc);

[A-Za-z_][0-9A-Za-z_]*_t {
    return yy::parse::make_TYPE_ID(
        std::string(yytext, yyleng), loc
    );
}

[A-Za-z_][0-9A-Za-z_]* {
    return yy::parse::make_IDENTIFIER(
        std::string(yytext, yyleng), loc
    );
}

(?:[1-9][0-9]*|0[oO][0-7]+|0[xX][0-9a-fA-F]+|0[bB][01]+|0[0-7]*)[uU]?(?:[sS][sS]?|[lL]?) {
    return yy::parse::make_NUMBER(
        std::string(yytext, yyleng), loc
    );
}

[0-9][0-9A-Za-z_]* {
    p.add_error("invalid numeric literal", loc);
    return yy::parse::make_INVALID(loc);
}

\'\' {
    p.add_error("empty character literal", loc);
    return yy::parse::make_INVALID(loc);
}

\'((\\x[0-9a-fA-F]+)|(\\u[0-9a-fA-F]{4})|(\\U[0-9a-fA-F]{8})|(\\[0-7][0-7]?[0-7]?)|\\.|[^\'\\\n])\' {
    return yy::parse::make_CHAR_LITERAL(
        std::string(yytext, yyleng), loc
    );
}

\'([^\'\\\n]|\\.)*\'[A-Za-z0-9_]+ {
    p.add_error("unexpected character after character literal", loc);
    return yy::parse::make_INVALID(loc);
}

\'([^\'\\\n]|\\.)*\' {
    p.add_error("multi-character character literal", loc);
    return yy::parse::make_INVALID(loc);
}

\'([^\'\\\n]|\\.)* {
    p.add_error("unterminated character literal", loc);
    return yy::parse::make_INVALID(loc);
}

\"([^\"\\\n]|\\.)*\" {
    return yy::parse::make_STRING_LITERAL(
        std::string(yytext, yyleng), loc
    );
}

\"([^\"\\\n]|\\.)*\"[A-Za-z0-9_]+ {
    p.add_error("unexpected character after string literal", loc);
    return yy::parse::make_INVALID(loc);
}

\"([^\"\\\n]|\\.)* {
    p.add_error("unterminated string literal", loc);
    return yy::parse::make_INVALID(loc);
}

">>="   return yy::parse::make_SHR_ASSIGN(loc);
"<<="   return yy::parse::make_SHL_ASSIGN(loc);
"->"    return yy::parse::make_ARROW(loc);
"||"    return yy::parse::make_OR_OR(loc);
"&&"    return yy::parse::make_AND_AND(loc);
"=="    return yy::parse::make_EQ_EQ(loc);
"!="    return yy::parse::make_NOT_EQ(loc);
"<="    return yy::parse::make_LE(loc);
">="    return yy::parse::make_GE(loc);
"<<"    return yy::parse::make_SHL(loc);
">>"    return yy::parse::make_SHR(loc);
"+="    return yy::parse::make_PLUS_ASSIGN(loc);
"-="    return yy::parse::make_MINUS_ASSIGN(loc);
"*="    return yy::parse::make_STAR_ASSIGN(loc);
"/="    return yy::parse::make_SLASH_ASSIGN(loc);
"%="    return yy::parse::make_PERCENT_ASSIGN(loc);
"&="    return yy::parse::make_AMP_ASSIGN(loc);
"^="    return yy::parse::make_CARET_ASSIGN(loc);
"|="    return yy::parse::make_PIPE_ASSIGN(loc);
"="     return yy::parse::make_ASSIGN(loc);
"+"     return yy::parse::make_PLUS(loc);
"-"     return yy::parse::make_MINUS(loc);
"*"     return yy::parse::make_STAR(loc);
"/"     return yy::parse::make_SLASH(loc);
"%"     return yy::parse::make_PERCENT(loc);
"&"     return yy::parse::make_AMP(loc);
"|"     return yy::parse::make_PIPE(loc);
"^"     return yy::parse::make_CARET(loc);
"<"     return yy::parse::make_LT(loc);
">"     return yy::parse::make_GT(loc);
"~"     return yy::parse::make_TILDE(loc);
"!"     return yy::parse::make_BANG(loc);
"."     return yy::parse::make_DOT(loc);
"("     return yy::parse::make_LPAREN(loc);
")"     return yy::parse::make_RPAREN(loc);
"["     return yy::parse::make_LBRACKET(loc);
"]"     return yy::parse::make_RBRACKET(loc);
"{"     return yy::parse::make_LBRACE(loc);
"}"     return yy::parse::make_RBRACE(loc);
","     return yy::parse::make_COMMA(loc);
";"     return yy::parse::make_SEMICOLON(loc);
"#"     return yy::parse::make_HASH(loc);

. {
    std::string message = "unexpected character '";
    message += yytext[0];
    message += '\'';
    p.add_error(std::move(message), loc);
    return yy::parse::make_INVALID(loc);
}

<<EOF>> {
    loc.step();
    return yy::parse::make_YYEOF(loc);
}

%%

namespace yy {

parse_impl::symbol_type yylex(parser::Parser &p) {
    return ::yylex_impl(p);
}

} // namespace yy

namespace parser {

void lexer_begin(const std::string &source) {
    yy_scan_bytes(source.data(), source.size());
}

void lexer_end() {
    yylex_destroy();
}

} // namespace parser
