#include "lir/function.hpp"

#include <stdexcept>
#include <utility>

#include "lir/translation_unit.hpp"

namespace lir {

Function::Function(std::string name, Symbol symbol, TranslationUnit *owner) :
    name(std::move(name)), symbol(std::move(symbol)), owner_(owner) {}

void Function::emit(Instruction instruction) {
    instructions.push_back(std::move(instruction));
}

void Function::emit(Opcode opcode) { instructions.emplace_back(opcode); }

void Function::emit(Opcode opcode, std::initializer_list<Operand> operands) {
    instructions.emplace_back(opcode, operands);
}

void Function::emit(Opcode opcode, std::vector<Operand> operands) {
    instructions.emplace_back(opcode, std::move(operands));
}

Instruction &Function::instruction(size_t index) {
    if (index >= instructions.size())
        throw std::out_of_range(
            "lir::Function: instruction index out of range"
        );
    return instructions[index];
}

const Instruction &Function::instruction(size_t index) const {
    if (index >= instructions.size())
        throw std::out_of_range(
            "lir::Function: instruction index out of range"
        );
    return instructions[index];
}

Register Function::new_virtual_register() {
    if (owner_ == nullptr)
        throw std::logic_error(
            "lir::Function: function does not belong to a translation unit"
        );
    return owner_->new_virtual_register();
}

Label Function::new_label() {
    while (true) {
        Label candidate("L" + std::to_string(next_label_index_++));
        if (!has_label(candidate)) return candidate;
    }
}

void Function::bind_label(Label label) {
    if (!label.valid())
        throw std::invalid_argument("lir::Function: invalid label");
    if (has_label(label))
        throw std::logic_error(
            "lir::Function: label '" + label.name() + "' is already bound"
        );
    labels.push_back(LabelPlacement{std::move(label), instructions.size()});
}

bool Function::has_label(const Label &label) const noexcept {
    for (const auto &placement : labels) {
        if (placement.label == label) return true;
    }
    return false;
}

std::optional<size_t>
Function::label_position(const Label &label) const noexcept {
    for (const auto &placement : labels) {
        if (placement.label == label) return placement.instruction_index;
    }
    return std::nullopt;
}

} // namespace lir
