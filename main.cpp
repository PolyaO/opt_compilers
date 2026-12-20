#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

#include "compiler/compiler.hpp"

namespace {

std::string display_filename(
    const ast::source_location &location, const std::string &fallback
) {
    if (location.begin.filename != nullptr) return *location.begin.filename;
    return fallback;
}

} // namespace

void display_errors(const Compiler &compiler, const std::string &path) {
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
}

int main(int argc, char **argv) {
    if (argc != 4) {
        std::cerr << "usage: " << argv[0]
                  << " <source-file> <outp_file_tree1> <outp_file_tree2> \n";
        return 1;
    }

    const std::string path = argv[1];
    std::ofstream o1(argv[2]);
    std::ofstream o2(argv[3]);

    Compiler compiler;

    if (!compiler.parse_file(path)) {
        display_errors(compiler, path);
        o1.close();
        o2.close();
        std::cerr << "myau" << std::endl;
        return 1;
    }
    compiler.emit_dot(o1);
    if (!compiler.analyze_semantics()) {
        display_errors(compiler, path);
        o1.close();
        o2.close();
        std::cerr << "myau2222" << std::endl;
        return 1;
    }
    compiler.emit_dot(o2);
    return 0;
}
