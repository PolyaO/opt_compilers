#pragma once

#include <limits>

namespace hir {

// Stable identifier of a HIR value.  Values are stored by TranslationUnit and
// addressed by their index in the values sequence.
using ValueId = unsigned;

inline constexpr ValueId invalid_id = std::numeric_limits<ValueId>::max();

} // namespace hir
