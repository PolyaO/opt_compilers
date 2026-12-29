#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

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
    std::vector<std::string> positional;
    std::string output_c;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-o") {
            if (i + 1 >= argc || !output_c.empty()) {
                std::cerr << "usage: " << argv[0]
                          << " [-o <out.c>] <source-file> "
                             "[<outp_file_tree1> <outp_file_tree2> "
                             "<outp_file_hir> <outp_file_lir>]\n";
                return 1;
            }
            output_c = argv[++i];
        } else if (arg.size() > 1 && arg[0] == '-') {
            std::cerr << "error: unknown option: " << arg << '\n';
            return 1;
        } else {
            positional.push_back(arg);
        }
    }

    if ((output_c.empty() && positional.size() != 5)
        || (!output_c.empty() && positional.size() != 1
            && positional.size() != 5)) {
        std::cerr << "usage: " << argv[0]
                  << " [-o <out.c>] <source-file> "
                     "[<outp_file_tree1> <outp_file_tree2> "
                     "<outp_file_hir> <outp_file_lir>]\n";
        return 1;
    }

    const std::string path = positional[0];
    const bool write_dumps = positional.size() == 5;

    std::ofstream o1;
    std::ofstream o2;
    if (write_dumps) {
        o1.open(positional[1]);
        o2.open(positional[2]);
    }

    Compiler compiler;
    auto report_errors = [&]() {
        display_errors(compiler, path);
        o1.close();
        o2.close();
        return 1;
    };

    if (!compiler.parse_file(path)) return report_errors();
    if (write_dumps) compiler.emit_dot(o1);
    if (!compiler.analyze_semantics()) return report_errors();
    if (write_dumps) compiler.emit_dot(o2);
    if (!compiler.build_hir()) return report_errors();

    std::ofstream o3;
    if (write_dumps) {
        o3.open(positional[3]);
        if (!o3) {
            std::cerr << "error: can not open file: " << positional[3] << '\n';
            o1.close();
            o2.close();
            return 1;
        }
        compiler.emit_hir(o3);
    }

    if (!compiler.build_lir()) {
        display_errors(compiler, path);
        o1.close();
        o2.close();
        o3.close();
        return 1;
    }

    std::ofstream o4;
    if (write_dumps) {
        o4.open(positional[4]);
        if (!o4) {
            std::cerr << "error: can not open file: " << positional[4] << '\n';
            o1.close();
            o2.close();
            o3.close();
            return 1;
        }
        compiler.emit_lir(o4);
    }

    int result = 0;

    if (!output_c.empty()) {
        if (!compiler.expand_pseudos()) {
            result = report_errors();
        } else {
            try {
                std::string generated = compiler.emit_vm_c();
                std::ofstream out(output_c);
                if (!out) {
                    std::cerr << "error: can not open file: " << output_c
                              << '\n';
                    result = 1;
                } else {
                    out << generated;
                    out.close();
                    if (!out) {
                        std::cerr << "error: can not write file: " << output_c
                                  << '\n';
                        result = 1;
                    }
                }
            } catch (const std::exception &error) {
                std::cerr << path
                          << ": error: code generation failed: " << error.what()
                          << '\n';
                result = 1;
            }
        }
    }

    o1.close();
    o2.close();
    o3.close();
    o4.close();
    return result;
}
