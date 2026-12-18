#include "parse_driver/parse_driver.hpp"

#include <exception>
#include <stdexcept>
#include <string>
#include <utility>

#include "parse_driver/lexer.hpp"
#include "parser.hpp"

namespace parser {

Parser::Parser(std::string source, std::string filename) :
    source_(std::move(source)),
    filename_(std::move(filename)),
    lines_(split_lines(source_)) {
    location.initialize(
        filename_.empty() ? nullptr : &filename_, 1, 1
    );
}

Parser::~Parser() = default;

std::vector<std::string> Parser::split_lines(const std::string &source) {
    std::vector<std::string> lines;
    std::string current;
    for (char c : source) {
        if (c == '\n') {
            if (!current.empty() && current.back() == '\r')
                current.pop_back();
            lines.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty() && current.back() == '\r') current.pop_back();
    lines.push_back(current);
    return lines;
}

void Parser::add_error(std::string message, const yy::location &loc) {
    errors_.push_back(ParseError{std::move(message), loc});
}

int Parser::yyparse() {
    if (parsing_)
        throw std::logic_error("Parser::yyparse: recursive parse call");
    parsing_ = true;

    lexer_begin(source_);
    int result = 0;
    try {
        yy::parse generated(*this);
        result = generated.parse();
    } catch (const std::exception &error) {
        add_error(
            std::string("parser exception: ") + error.what(),
            yy::location{}
        );
        result = 1;
    }
    lexer_end();

    if (result == 0) {
        try {
            ast_.validate();
        } catch (const std::exception &error) {
            add_error(
                std::string("invalid AST: ") + error.what(),
                yy::location{}
            );
            result = 1;
        }
    }

    parsing_ = false;
    return result;
}

} // namespace parser
