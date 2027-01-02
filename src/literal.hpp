#pragma once

#include <cstdint>

namespace sat {

// 2 * variable, plus one if it is negated.
using Lit = int32_t;
constexpr Lit kLitUndef = -1;

inline int var(Lit p) { return p >> 1; }
inline bool sign(Lit p) { return (p & 1) != 0; }
inline Lit mkLit(int v, bool negative = false) {
  return static_cast<Lit>((v << 1) | (negative ? 1 : 0));
}
inline Lit neg(Lit p) { return p ^ 1; }

}  // namespace sat
