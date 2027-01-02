#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "literal.hpp"

namespace sat {

struct GeneratedInstance {
  int nvars = 0;
  std::vector<std::vector<Lit>> clauses;
  std::vector<std::string> comments;
};

GeneratedInstance generateRandom3Sat(int nvars, double ratio, uint64_t seed);
GeneratedInstance generatePigeonhole(int pigeons, int holes);
GeneratedInstance generateColoring(int vertices, int colors, double edge_prob,
                                   uint64_t seed, bool planted);

// A multiplier whose result is the number and whose factors are not 1, so the
// formula is satisfiable if the number is composite. The first variables are
// the bits of a factor that is at most its square root, and the next ones those
// of the other factor, both from the lowest bit.
GeneratedInstance generateFactoring(uint64_t number);
struct FactorBits {
  int small = 0;
  int large = 0;
};
FactorBits factorBits(uint64_t number);

}  // namespace sat
