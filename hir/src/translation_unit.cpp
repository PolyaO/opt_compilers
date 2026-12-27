#include "hir/translation_unit.hpp"

#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace hir {

namespace {

std::string format_type(
    const semantics::object_type &type,
    const semantics::TypeTable *type_table
) {
    if (type_table != nullptr && type.type_id < type_table->size())
        return type.repr(*type_table);

    std::string result = "type#" + std::to_string(type.type_id);
    if (type._is_const) result += " const";
    for (const auto &mod : type.mods) {
        if (mod.kind == semantics::object_type::modifier::Kind::Pointer) {
            result += " *";
        } else {
            result += " [" + std::to_string(mod.count) + "]";
        }
        if (mod.is_const) result += " const";
    }
    return result;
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
        case '\n':
            result += "\\n";
            break;
        case '\r':
            result += "\\r";
            break;
        case '\t':
            result += "\\t";
            break;
        default:
            result += c;
            break;
        }
    }
    result += '"';
    return result;
}

std::string format_constant_payload(const Constant &constant) {
    switch (constant.kind()) {
    case Constant::Kind::Integer:
        return std::to_string(constant.as_integer());
    case Constant::Kind::String:
        return quote_string(constant.as_string());
    case Constant::Kind::GlobalAddress: {
        const Object *object = constant.as_global_address().object;
        if (object == nullptr) return "&<null>";
        return "&\"" + object->name + "\"";
    }
    }
    return "?";
}

ValueId find_object_value(const TranslationUnit &unit, const Object *object) {
    if (object == nullptr) return invalid_id;
    for (const Value &value : unit.values) {
        if (value.is_object() && &value.as_object() == object)
            return value.id();
    }
    return invalid_id;
}

ValueId find_function_value(
    const TranslationUnit &unit, const Function *function
) {
    if (function == nullptr) return invalid_id;
    for (const Value &value : unit.values) {
        if (value.is_function() && &value.as_function() == function)
            return value.id();
    }
    return invalid_id;
}

std::string format_instruction(
    const Instruction &instruction, const semantics::TypeTable *type_table
) {
    using Kind = Instruction::Kind;

    auto vid = [](ValueId id) { return "v" + std::to_string(id); };
    auto operand = [&](size_t index) -> std::string {
        if (index >= instruction.operand_count()) return "v?";
        return vid(instruction.operand(index));
    };

    std::string line;
    if (instruction.has_result())
        line += vid(instruction.result_id()) + " = ";

    switch (instruction.kind()) {
    case Kind::PtrTo:
        line += "ptrTo " + operand(0);
        break;
    case Kind::PtrToElm:
        line += "ptrToElm " + operand(0) + ", " + operand(1);
        break;
    case Kind::PtrToFld:
        line += "ptrToFld " + operand(0) + ", field="
            + std::to_string(instruction.field_index());
        break;
    case Kind::Load:
        line += "load " + operand(0);
        break;
    case Kind::Store:
        line += "store " + operand(0) + ", " + operand(1);
        break;
    case Kind::Assign:
        line += "assign " + operand(0) + ", " + operand(1);
        break;
    case Kind::Add:
        line += "add " + operand(0) + ", " + operand(1);
        break;
    case Kind::Sub:
        line += "sub " + operand(0) + ", " + operand(1);
        break;
    case Kind::Mul:
        line += "mul " + operand(0) + ", " + operand(1);
        break;
    case Kind::Div:
        line += "div " + operand(0) + ", " + operand(1);
        break;
    case Kind::Mod:
        line += "mod " + operand(0) + ", " + operand(1);
        break;
    case Kind::And:
        line += "and " + operand(0) + ", " + operand(1);
        break;
    case Kind::Or:
        line += "or " + operand(0) + ", " + operand(1);
        break;
    case Kind::Xor:
        line += "xor " + operand(0) + ", " + operand(1);
        break;
    case Kind::Shl:
        line += "shl " + operand(0) + ", " + operand(1);
        break;
    case Kind::Shr:
        line += "shr " + operand(0) + ", " + operand(1);
        break;
    case Kind::LogicalAnd:
        line += "land " + operand(0) + ", " + operand(1);
        break;
    case Kind::LogicalOr:
        line += "lor " + operand(0) + ", " + operand(1);
        break;
    case Kind::Neg:
        line += "neg " + operand(0);
        break;
    case Kind::BitNot:
        line += "bnot " + operand(0);
        break;
    case Kind::LogicalNot:
        line += "lnot " + operand(0);
        break;
    case Kind::Eq:
        line += "cmp.eq " + operand(0) + ", " + operand(1);
        break;
    case Kind::Ne:
        line += "cmp.ne " + operand(0) + ", " + operand(1);
        break;
    case Kind::Lt:
        line += "cmp.lt " + operand(0) + ", " + operand(1);
        break;
    case Kind::Le:
        line += "cmp.le " + operand(0) + ", " + operand(1);
        break;
    case Kind::Gt:
        line += "cmp.gt " + operand(0) + ", " + operand(1);
        break;
    case Kind::Ge:
        line += "cmp.ge " + operand(0) + ", " + operand(1);
        break;
    case Kind::Call: {
        line += "call " + operand(0) + "(";
        auto arguments = instruction.arguments();
        for (size_t i = 0; i < arguments.size(); ++i) {
            if (i) line += ", ";
            line += vid(arguments[i]);
        }
        line += ")";
        break;
    }
    case Kind::Return: {
        line += "ret";
        auto value = instruction.return_value();
        if (value.has_value()) line += " " + vid(*value);
        break;
    }
    case Kind::Syscall: {
        line += "syscall";
        auto arguments = instruction.arguments();
        for (size_t i = 0; i < arguments.size(); ++i) {
            line += (i ? ", " : " ");
            line += vid(arguments[i]);
        }
        break;
    }
    case Kind::Cast:
        line += "cast " + operand(0) + " to "
            + format_type(instruction.cast_type(), type_table);
        break;
    case Kind::Label:
        line += "label L" + std::to_string(instruction.label_index());
        break;
    case Kind::Jump:
        line += "jump L" + std::to_string(instruction.label_index());
        break;
    case Kind::Branch:
        line += "branch " + operand(0) + ", ";
        if (instruction.operand_count() >= 3) {
            line += "L" + std::to_string(instruction.zero_label()) + ", L"
                + std::to_string(instruction.nonzero_label());
        } else {
            line += "L?, L?";
        }
        break;
    }
    return line;
}

} // namespace


Object *TranslationUnit::add_object(
    const semantics::object_type &type, std::string name, bool is_global
) {
    objects.push_back(Object(type, std::move(name), is_global));
    return &objects.back();
}

ValueId TranslationUnit::create_object(
    const semantics::object_type &type, std::string name, bool is_global
) {
    Object *object = add_object(type, std::move(name), is_global);
    ValueId id = (ValueId)values.size();
    values.push_back(Value(id, object));
    return id;
}

Object *TranslationUnit::add_global_object(
    const semantics::object_type &type, std::string name
) {
    return add_object(type, std::move(name), true);
}

ValueId TranslationUnit::create_global_object(
    const semantics::object_type &type, std::string name
) {
    return create_object(type, std::move(name), true);
}

Constant *TranslationUnit::add_constant(
    const semantics::object_type &type,
    Constant::Payload payload,
    std::string name
) {
    constants.push_back(Constant(type, std::move(payload), std::move(name)));
    return &constants.back();
}

ValueId TranslationUnit::create_constant(
    const semantics::object_type &type,
    Constant::Payload payload,
    std::string name
) {
    Constant *constant =
        add_constant(type, std::move(payload), std::move(name));
    ValueId id = (ValueId)values.size();
    values.push_back(Value(id, constant));
    return id;
}

ValueId TranslationUnit::create_integer_constant(
    const semantics::object_type &type,
    uint64_t value,
    std::string name
) {
    return create_constant(
        type, Constant::Payload{std::in_place_index<0>, value}, std::move(name)
    );
}

ValueId TranslationUnit::create_string_constant(
    const semantics::object_type &type,
    std::string value,
    std::string name
) {
    return create_constant(
        type,
        Constant::Payload{std::in_place_index<1>, std::move(value)},
        std::move(name)
    );
}

ValueId TranslationUnit::create_address_constant(
    const semantics::object_type &type,
    Object *global_object,
    std::string name
) {
    return create_constant(
        type,
        Constant::Payload{
            std::in_place_index<2>, Constant::GlobalAddress{global_object}
        },
        std::move(name)
    );
}

ValueId TranslationUnit::create_address_constant(
    const semantics::object_type &type,
    ValueId global_object_value,
    std::string name
) {
    return create_address_constant(
        type,
        value(global_object_value).object_pointer(),
        std::move(name)
    );
}

Function *TranslationUnit::add_function(
    const semantics::object_type &type, std::string name
) {
    functions.push_back(Function(type, std::move(name), this));
    return &functions.back();
}

ValueId TranslationUnit::create_function(
    const semantics::object_type &type, std::string name
) {
    Function *function = add_function(type, std::move(name));
    ValueId id = (ValueId)values.size();
    values.push_back(Value(id, function));
    return id;
}

ValueId TranslationUnit::create_temporary(const semantics::object_type &type) {
    temporary_objects.push_back(Object(type, {}, false));
    Object *object = &temporary_objects.back();
    ValueId id = (ValueId)values.size();
    values.push_back(Value(id, object, true));
    return id;
}

Value &TranslationUnit::value(ValueId id) {
    if (id >= values.size())
        throw std::out_of_range("hir::TranslationUnit: invalid value id");
    return values[id];
}

const Value &TranslationUnit::value(ValueId id) const {
    if (id >= values.size())
        throw std::out_of_range("hir::TranslationUnit: invalid value id");
    return values[id];
}

void TranslationUnit::dump(std::ostream &out) const {
    out << "=== HIR Translation Unit ===\n";

    out << "## Values (bound)\n";
    for (const Value &value : values) {
        if (value.is_object()) {
            const Object &object = value.as_object();
            out << "v" << value.id() << ": object \"" << object.name << '"';
            if (object.is_global) out << " (global)";
            out << " : " << format_type(object.type, type_table_) << '\n';
        } else if (value.is_constant()) {
            const Constant &constant = value.as_constant();
            out << "v" << value.id() << ": constant : "
                << format_type(constant.type, type_table_) << " = "
                << format_constant_payload(constant) << '\n';
        } else if (value.is_function()) {
            const Function &function = value.as_function();
            out << "v" << value.id() << ": function \"" << function.name
                << "\" : " << format_type(function.type, type_table_)
                << '\n';
        }
    }

    out << "## Temporaries\n";
    for (const Value &value : values) {
        if (!value.is_temporary()) continue;
        const Object &object = value.as_temporary_object();
        out << "v" << value.id() << ": temporary : "
            << format_type(object.type, type_table_) << '\n';
    }

    out << "## Functions\n";
    for (const Function &function : functions) {
        out << "function \"" << function.name << '"';
        ValueId function_value = find_function_value(*this, &function);
        if (function_value != invalid_id)
            out << " (v" << function_value << ')';
        out << " : " << format_type(function.type, type_table_) << '\n';

        out << "parameters:";
        if (function.parameters.empty()) {
            out << " (none)";
        } else {
            for (size_t i = 0; i < function.parameters.size(); ++i) {
                ValueId parameter_value =
                    find_object_value(*this, function.parameters[i]);
                out << (i ? ", " : " ");
                if (parameter_value != invalid_id)
                    out << 'v' << parameter_value;
                else
                    out << "v?";
            }
        }
        out << '\n';

        out << "instructions:\n";
        for (const Instruction &instruction : function.instructions) {
            out << "    " << format_instruction(instruction, type_table_)
                << '\n';
        }
    }
}

} // namespace hir
