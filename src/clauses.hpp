#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "literal.hpp"

namespace sat {

// Position of a clause in the arena.
using ClauseRef = uint32_t;
constexpr ClauseRef kNoClause = std::numeric_limits<uint32_t>::max();

// Every clause, one after another in a single block: a word with the size, a
// word with the LBD, and the literals. Older clauses have smaller references.
class ClauseArena {
public:
  ClauseRef add(const std::vector<Lit>& lits, uint32_t lbd) {
    assert(!lits.empty());
    if (lits.size() > kMaxWords - kHeader || words_.size() > kMaxWords - kHeader - lits.size()) {
      throw std::length_error("the clauses do not fit in the arena");
    }
    auto ref = static_cast<ClauseRef>(words_.size());
    words_.push_back(static_cast<uint32_t>(lits.size()));
    words_.push_back(lbd);
    for (Lit p : lits) {
      words_.push_back(static_cast<uint32_t>(p));
    }
    return ref;
  }

  uint32_t size(ClauseRef ref) const { return words_[ref]; }
  uint32_t lbd(ClauseRef ref) const { return words_[ref + 1]; }
  // Signed and unsigned versions of a type may share storage.
  Lit* lits(ClauseRef ref) { return reinterpret_cast<Lit*>(&words_[ref + kHeader]); }
  const Lit* lits(ClauseRef ref) const {
    return reinterpret_cast<const Lit*>(&words_[ref + kHeader]);
  }

  // The space comes back with moveTo.
  void remove(ClauseRef ref) { wasted_ += kHeader + size(ref); }
  bool worthCompacting() const { return wasted_ > words_.size() / 5; }
  size_t used() const { return words_.size() - wasted_; }
  void reserve(size_t words) { words_.reserve(words); }

  // Copies a clause to another arena and leaves its new position here.
  ClauseRef moveTo(ClauseArena& target, ClauseRef ref) {
    auto moved = static_cast<ClauseRef>(target.words_.size());
    auto first = words_.begin() + static_cast<std::ptrdiff_t>(ref);
    target.words_.insert(target.words_.end(), first, first + kHeader + words_[ref]);
    words_[ref + 1] = moved;
    return moved;
  }
  ClauseRef movedTo(ClauseRef ref) const { return words_[ref + 1]; }

private:
  static constexpr size_t kHeader = 2;
  // One bit less than a reference has: Watcher needs it.
  static constexpr size_t kMaxWords = std::numeric_limits<uint32_t>::max() / 2;

  std::vector<uint32_t> words_;
  size_t wasted_ = 0;
};

// An entry in the list of a watched literal. If the blocker is true, the clause
// is satisfied and there is no need to read it. In a binary clause the blocker
// is the whole rest of the clause, so it is never read.
class Watcher {
public:
  Watcher(ClauseRef clause, Lit other, bool binary)
      : blocker(other), packed_((clause << 1) | (binary ? 1u : 0u)) {}

  ClauseRef clause() const { return packed_ >> 1; }
  bool binary() const { return (packed_ & 1u) != 0; }

  Lit blocker;

private:
  uint32_t packed_;
};

}  // namespace sat
