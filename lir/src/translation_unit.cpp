#include "lir/translation_unit.hpp"

#include <ostream>
#include <string>

namespace lir {

namespace {

std::string escape_string(const std::string &value) {
    std::string result;
    for (unsigned char c : value) {
        switch (c) {
        case '\\': result += "\\\\"; break;
        case '"': result += "\\\""; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        case '\0': result += "\\0"; break;
        default:
            if (c < 0x20 || c >= 0x7f) {
                static constexpr char hex[] = "0123456789abcdef";
                result += "\\x";
                result += hex[(c >> 4) & 0xf];
                result += hex[c & 0xf];
            } else {
                result += static_cast<char>(c);
            }
            break;
        }
    }
    return result;
}

const char *symbol_kind_name(SymbolEntry::Kind kind) {
    switch (kind) {
    case SymbolEntry::Kind::Function: return "function";
    case SymbolEntry::Kind::GlobalObject: return "global";
    case SymbolEntry::Kind::StringConstant: return "string";
    }
    return "unknown";
}

} // namespace

void TranslationUnit::dump(std::ostream &out) const {
    out << "=== LIR Translation Unit ===\n";

    out << "## Global objects\n";
    if (globals.empty()) {
        out << "(none)\n";
    } else {
        for (const auto &global : globals) {
            out << "global \"" << global.name << "\" size=" << global.size
                << " align=" << global.alignment;
            if (global.initial_data.empty()) {
                out << " initial=zero\n";
            } else {
                out << " initial_size=" << global.initial_data.size() << '\n';
            }
        }
    }

    out << "## String constants\n";
    if (strings.empty()) {
        out << "(none)\n";
    } else {
        for (const auto &str : strings) {
            out << "string " << str.symbol << " size=" << str.size
                << " align=" << str.alignment << " value=\""
                << escape_string(str.value) << "\"\n";
        }
    }

    out << "## Symbols\n";
    if (symbols.empty()) {
        out << "(none)\n";
    } else {
        for (const auto &symbol : symbols) {
            out << "symbol " << symbol.name << " : "
                << symbol_kind_name(symbol.kind) << '\n';
        }
    }

    out << "## Functions\n";
    for (const auto &function : functions) {
        out << "function \"" << function.name << "\"\n";
        out << "  frame_size = " << function.frame_size << "\n";
        for (const auto &instruction : function.instructions) {
            if (instruction.opcode() == Opcode::Label)
                out << "  " << instruction.format() << "\n";
            else
                out << "    " << instruction.format() << "\n";
        }
    }
}

} // namespace lir
