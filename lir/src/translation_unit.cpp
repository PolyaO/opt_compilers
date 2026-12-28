#include "lir/translation_unit.hpp"

#include <map>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace lir {

namespace {

std::string_view symbol_kind_name(Symbol::Kind kind) noexcept {
    switch (kind) {
    case Symbol::Kind::GlobalObject: return "global_object";
    case Symbol::Kind::StringConstant: return "string_constant";
    case Symbol::Kind::Function: return "function";
    }
    return "unknown";
}

std::string quote_string(const std::string &value) {
    std::string result = "\"";
    for (char c : value) {
        switch (c) {
        case '"':
        case '\\':
            result += '\\';
            result += c;
            break;
        case '\0': result += "\\0"; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default: result += c; break;
        }
    }
    result += '"';
    return result;
}

std::string format_operand(const Operand &operand) {
    switch (operand.kind()) {
    case Operand::Kind::Register: return operand.as_register().str();
    case Operand::Kind::Immediate:
        return std::to_string(operand.as_immediate());
    case Operand::Kind::Label: return operand.as_label().name();
    case Operand::Kind::Symbol: return operand.as_symbol().name();
    case Operand::Kind::Memory: {
        const auto &memory = operand.as_memory();
        std::string result = "[" + memory.base.str();
        if (memory.offset > 0) {
            result += " + " + std::to_string(memory.offset);
        } else if (memory.offset < 0) {
            uint64_t magnitude = uint64_t{0} - (uint64_t)memory.offset;
            result += " - " + std::to_string(magnitude);
        }
        result += ']';
        return result;
    }
    }
    return "?";
}

std::string format_instruction(const Instruction &instruction) {
    std::string result(instruction.mnemonic());
    auto operands = instruction.operands();
    for (size_t i = 0; i < operands.size(); ++i) {
        result += (i == 0 ? " " : ", ");
        result += format_operand(operands[i]);
    }
    return result;
}

std::string format_bytes(const std::vector<uint8_t> &bytes) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string result = "[";
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) result += ' ';
        result += digits[bytes[i] >> 4];
        result += digits[bytes[i] & 0x0f];
    }
    result += ']';
    return result;
}

} // namespace

Register TranslationUnit::new_virtual_register() {
    Register result = Register::virtual_register(next_virtual_index_);
    ++next_virtual_index_;
    return result;
}

Function *TranslationUnit::add_function(std::string name) {
    if (symbols.contains(name))
        throw std::invalid_argument(
            "lir::TranslationUnit: duplicate symbol '" + name + "'"
        );

    Symbol symbol(name, Symbol::Kind::Function);
    Function function(std::move(name), symbol, this);
    symbols.add(symbol);
    functions.push_back(std::move(function));
    return &functions.back();
}

GlobalObject *TranslationUnit::add_global_object(
    std::string name,
    size_t size,
    size_t alignment,
    std::vector<uint8_t> initial_data
) {
    if (symbols.contains(name))
        throw std::invalid_argument(
            "lir::TranslationUnit: duplicate symbol '" + name + "'"
        );

    Symbol symbol(name, Symbol::Kind::GlobalObject);
    GlobalObject object(
        std::move(name), size, alignment, std::move(initial_data), symbol
    );
    symbols.add(symbol);
    global_objects.push_back(std::move(object));
    return &global_objects.back();
}

StringConstant *
TranslationUnit::add_string_constant(std::string value, std::string name) {
    if (name.empty()) {
        do {
            name = ".str." + std::to_string(next_string_index_++);
        } while (symbols.contains(name));
    } else if (symbols.contains(name)) {
        throw std::invalid_argument(
            "lir::TranslationUnit: duplicate symbol '" + name + "'"
        );
    }

    Symbol symbol(name, Symbol::Kind::StringConstant);
    StringConstant constant(name, std::move(value), symbol);
    symbols.add(symbol);
    string_constants.push_back(std::move(constant));
    return &string_constants.back();
}

Function *TranslationUnit::find_function(std::string_view name) {
    for (auto &function : functions) {
        if (function.name == name) return &function;
    }
    return nullptr;
}

const Function *TranslationUnit::find_function(std::string_view name) const {
    for (const auto &function : functions) {
        if (function.name == name) return &function;
    }
    return nullptr;
}

GlobalObject *TranslationUnit::find_global_object(std::string_view name) {
    for (auto &object : global_objects) {
        if (object.name() == name) return &object;
    }
    return nullptr;
}

const GlobalObject *
TranslationUnit::find_global_object(std::string_view name) const {
    for (const auto &object : global_objects) {
        if (object.name() == name) return &object;
    }
    return nullptr;
}

StringConstant *TranslationUnit::find_string_constant(std::string_view name) {
    for (auto &constant : string_constants) {
        if (constant.name() == name) return &constant;
    }
    return nullptr;
}

const StringConstant *
TranslationUnit::find_string_constant(std::string_view name) const {
    for (const auto &constant : string_constants) {
        if (constant.name() == name) return &constant;
    }
    return nullptr;
}

Symbol *TranslationUnit::find_symbol(std::string_view name) {
    return symbols.find(name);
}

const Symbol *TranslationUnit::find_symbol(std::string_view name) const {
    return symbols.find(name);
}

void TranslationUnit::dump(std::ostream &out) const {
    out << "=== LIR Translation Unit ===\n";

    out << "## Symbols\n";
    if (symbols.empty()) {
        out << "    (none)\n";
    } else {
        for (const auto &[name, symbol] : symbols) {
            out << "    " << name << " : " << symbol_kind_name(symbol.kind())
                << '\n';
        }
    }

    out << "## Global objects\n";
    if (global_objects.empty()) {
        out << "    (none)\n";
    } else {
        for (const auto &object : global_objects) {
            out << "    global \"" << object.name()
                << "\" size=" << object.size()
                << " align=" << object.alignment();
            if (!object.initial_data().empty())
                out << " data=" << format_bytes(object.initial_data());
            out << '\n';
        }
    }

    out << "## String constants\n";
    if (string_constants.empty()) {
        out << "    (none)\n";
    } else {
        for (const auto &constant : string_constants) {
            out << "    string \"" << constant.name()
                << "\" = " << quote_string(constant.value()) << '\n';
        }
    }

    out << "## Functions\n";
    for (const auto &function : functions) {
        out << "function \"" << function.name << "\"\n";

        std::map<size_t, std::vector<const Label *>> labels_at;
        for (const auto &placement : function.labels)
            labels_at[placement.instruction_index].push_back(&placement.label);

        for (size_t index = 0; index <= function.instructions.size(); ++index) {
            auto found = labels_at.find(index);
            if (found != labels_at.end()) {
                for (const Label *label : found->second)
                    out << "    " << label->name() << ":\n";
            }
            if (index < function.instructions.size()) {
                out << "    "
                    << format_instruction(function.instructions[index]) << '\n';
            }
        }
    }
}

} // namespace lir
