#pragma once

#include <iosfwd>
#include <string>

namespace lir {

class TranslationUnit;

/**
 * Generate a C translation unit that implements the given LIR translation
 * unit using the macros and runtime from vm.h.
 *
 * The input LIR is expected to have its pseudo-instructions expanded (as done
 * by Compiler::expand_pseudos()).  Register allocation is not required: in
 * the test mode without register allocation the numeric register ids are
 * emitted as-is and the generated file defines NREGS to be large enough for
 * every used register id.
 *
 * Throws std::runtime_error on unsupported instructions, unsupported
 * Jal/Jalr forms, malformed operands, or if the unit has no function named
 * "main".
 */
std::string generate_vm_c(const TranslationUnit &unit);

/** Write the generated C translation unit to `out`. */
void emit_vm_c(const TranslationUnit &unit, std::ostream &out);

} // namespace lir
