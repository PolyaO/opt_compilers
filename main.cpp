#include <iostream>
#include <string>

#include "compiler/compiler.hpp"

namespace {

std::string display_filename(
    const ast::source_location &location, const std::string &fallback
) {
    if (location.begin.filename != nullptr) return *location.begin.filename;
    return fallback;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " <source-file>\n";
        return 1;
    }

    const std::string path = argv[1];
    compiler::Compiler compiler;

    if (!compiler.parse_file(path) || compiler.has_errors()) {
        for (const auto &error : compiler.errors()) {
            const auto &loc = error.location;
            const std::string file = display_filename(loc, path);
            if (loc.begin.line > 0) {
                std::cerr << file << ':' << loc.begin.line << ':'
                          << loc.begin.column << ": error: " << error.message
                          << '\n';
            } else {
                std::cerr << "error: " << error.message << '\n';
            }
        }
        return 1;
    }

    compiler.emit_dot(std::cout);
    return 0;
}
