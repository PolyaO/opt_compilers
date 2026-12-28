#pragma once

namespace lir {

class TranslationUnit;

/**
 * Expand all LIR pseudo-instructions into base instructions of the target
 * machine.
 *
 * This pass is intentionally separate from HIR -> LIR construction.  It may
 * create new virtual registers and local labels while expanding
 * pseudo-instructions.  After the pass, every instruction in every function
 * is a base target instruction.
 */
void expand_pseudo_instructions(TranslationUnit &unit);

/** Convenience alias for expand_pseudo_instructions(). */
inline void expand_pseudos(TranslationUnit &unit) {
    expand_pseudo_instructions(unit);
}

} // namespace lir
