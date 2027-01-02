#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "literal.hpp"

namespace sat {

enum class HeuristicKind { Vsids, Vmtf, Random };

bool parseHeuristic(const std::string& text, HeuristicKind& out);
const char* heuristicName(HeuristicKind kind);

// The order in which the search tries the variables. The values of the solver
// come by literal: 0 means that the variable is not assigned.
class DecisionHeuristic {
public:
  virtual ~DecisionHeuristic() = default;

  virtual void assign(int var) = 0;
  virtual void unassign(int var) = 0;
  virtual void bump(int var) = 0;
  virtual void onConflict() {}
  // An unassigned variable, or -1 if there is none.
  virtual int pick(const std::vector<int8_t>& values) = 0;

  // Whether it needs the calls to assign, which are most of the calls.
  virtual bool followsAssignments() const { return false; }

protected:
  static bool assigned(const std::vector<int8_t>& values, int var) {
    return values[static_cast<size_t>(mkLit(var))] != 0;
  }
};

std::unique_ptr<DecisionHeuristic> makeDecisionHeuristic(HeuristicKind kind,
                                                        int nvars,
                                                        uint64_t seed);

}  // namespace sat
