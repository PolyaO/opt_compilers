#include "parse_driver/parse_driver.hpp"

#include <format>
#include <string>

#include "parser.hpp"

namespace yy {

void parse_impl::error(const location_type &loc, const std::string &message) {
    parser.add_error(message, loc);
}

void parse::report_syntax_error(const context &ctx) const {
    if (ctx.token() == symbol_kind::S_INVALID) return;

    if (ctx.token() == symbol_kind::S_YYEOF) {
        parser.add_error(
            "syntax error: unexpected end of file", ctx.location()
        );
        return;
    }

    std::string message = "syntax error: unexpected token ";
    const char *name = symbol_name(ctx.token());
    if (name != nullptr && *name != '\0') {
        message += std::format("`{}`", name);
    } else {
        message += std::to_string(static_cast<int>(ctx.token()));
    }
    parser.add_error(std::move(message), ctx.location());
}

} // namespace yy
