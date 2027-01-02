#include "solver.hpp"

#include <algorithm>
#include <cassert>
#include <charconv>
#include <limits>
#include <stdexcept>
#include <utility>

namespace sat {
namespace {

int checkedNvars(int nvars) {
  if (nvars < 0) {
    throw std::invalid_argument("nvars must be non-negative");
  }
  return nvars;
}

}  // namespace

const char* statusName(Status status) {
  switch (status) {
    case Status::Sat:
      return "SATISFIABLE";
    case Status::Unsat:
      return "UNSATISFIABLE";
    case Status::Unknown:
      return "UNKNOWN";
  }
  return "UNKNOWN";
}

Solver::Solver(int nvars, SolverOptions options)
    : nvars_(checkedNvars(nvars)),
      options_(std::move(options)),
      heuristic_(makeDecisionHeuristic(options_.heuristic, nvars_, options_.seed)),
      follows_assignments_(heuristic_->followsAssignments()),
      values_(static_cast<size_t>(2) * static_cast<size_t>(nvars_), 0),
      phase_(static_cast<size_t>(nvars_), 0),
      assignment_(static_cast<size_t>(nvars_)),
      watches_(static_cast<size_t>(2) * static_cast<size_t>(nvars_)),
      seen_(static_cast<size_t>(nvars_), 0),
      lbd_stamp_(static_cast<size_t>(nvars_) + 1, 0) {
  if (options_.trace_stride == 0) {
    options_.trace_stride = 1;
  }
  trail_.reserve(nvars_);
  trail_lim_.reserve(nvars_);
  analyze_toclear_.reserve(nvars_);
  analyze_stack_.reserve(nvars_);
  learnt_clause_.reserve(nvars_);
  if (options_.trace) {
    openTrace();
  }
  if (options_.proof) {
    openProof();
    proof_buffer_.reserve(1 << 20);
  }
}

Solver::~Solver() { flushProof(); }

bool Solver::enqueue(Lit p, ClauseRef reason) {
  if (value(p) != 0) {
    return value(p) == 1;
  }
  assign(p, reason);
  return true;
}

// The literal must be unassigned.
void Solver::assign(Lit p, ClauseRef reason) {
  values_[static_cast<size_t>(p)] = 1;
  values_[static_cast<size_t>(neg(p))] = -1;
  assignment_[static_cast<size_t>(var(p))] = {reason, decisionLevel()};
  trail_.push_back(p);
  if (follows_assignments_) {
    heuristic_->assign(var(p));
  }
}

bool Solver::addClause(std::vector<Lit> lits) {
  if (!ok_) {
    return false;
  }

  for (Lit p : lits) {
    if (var(p) < 0 || var(p) >= nvars_) {
      error_ = "literal out of range";
      ok_ = false;
      return false;
    }
  }

  // Removes repeated literals and keeps the order of the others. Bit 0 of the
  // mark is for the positive literal and bit 1 for the negative one.
  bool tautology = false;
  size_t kept = 0;
  for (Lit p : lits) {
    uint8_t& mark = seen_[static_cast<size_t>(var(p))];
    const auto bit = static_cast<uint8_t>(sign(p) ? 2 : 1);
    if ((mark & bit) == 0) {
      mark |= bit;
      tautology = tautology || mark == 3;
      lits[kept++] = p;
    }
  }
  lits.resize(kept);
  for (Lit p : lits) {
    seen_[static_cast<size_t>(var(p))] = 0;
  }
  if (tautology) {
    return true;
  }
  if (lits.empty()) {
    ok_ = false;
    return false;
  }

  const ClauseRef clause = clauses_.add(lits, 0);
  originals_.push_back(clause);
  if (lits.size() == 1) {
    ok_ = enqueue(lits[0], clause);
    return ok_;
  }
  attach(clause);
  return true;
}

void Solver::attach(ClauseRef clause) {
  assert(clauses_.size(clause) >= 2);
  const Lit* lits = clauses_.lits(clause);
  const bool binary = clauses_.size(clause) == 2;
  watches_[static_cast<size_t>(lits[0])].emplace_back(clause, lits[1], binary);
  watches_[static_cast<size_t>(lits[1])].emplace_back(clause, lits[0], binary);
}

void Solver::detach(ClauseRef clause) {
  for (int i = 0; i < 2; ++i) {
    auto& ws = watches_[static_cast<size_t>(clauses_.lits(clause)[i])];
    for (Watcher& watcher : ws) {
      if (watcher.clause() == clause) {
        watcher = ws.back();
        ws.pop_back();
        break;
      }
    }
  }
}

ClauseRef Solver::propagate() {
  while (qhead_ < trail_.size()) {
    const Lit false_lit = neg(trail_[qhead_++]);
    ++stats_.propagations;
    auto& ws = watches_[static_cast<size_t>(false_lit)];
    ClauseRef conflict = kNoClause;
    // Entries before keep stay in the list. A watch that moves goes to the list
    // of another literal, so this one never grows in the loop.
    Watcher* keep = ws.data();
    const Watcher* next = keep;
    const Watcher* const end = keep + ws.size();

    while (next != end) {
      const Watcher watcher = *next++;
      const int blocker_value = value(watcher.blocker);
      if (blocker_value == 1) {
        *keep++ = watcher;
        continue;
      }

      if (watcher.binary()) {
        *keep++ = watcher;
        if (blocker_value == 0) {
          assign(watcher.blocker, watcher.clause());
          continue;
        }
        Lit* lits = clauses_.lits(watcher.clause());
        lits[0] = watcher.blocker;
        lits[1] = false_lit;
        conflict = watcher.clause();
        break;
      }

      const ClauseRef clause = watcher.clause();
      Lit* lits = clauses_.lits(clause);
      if (lits[0] == false_lit) {
        std::swap(lits[0], lits[1]);
      }
      assert(lits[1] == false_lit);

      const Lit first = lits[0];
      const int first_value = value(first);
      if (first_value == 1) {
        *keep++ = Watcher(clause, first, false);
        continue;
      }

      const Lit* const last = lits + clauses_.size(clause);
      Lit* other = lits + 2;
      while (other != last && value(*other) == -1) {
        ++other;
      }
      if (other != last) {
        lits[1] = *other;
        *other = false_lit;
        watches_[static_cast<size_t>(lits[1])].emplace_back(clause, first, false);
        continue;
      }

      *keep++ = Watcher(clause, first, false);
      if (first_value == -1) {
        conflict = clause;
        break;
      }
      assign(first, clause);
    }

    keep = std::copy(next, end, keep);
    ws.erase(ws.begin() + (keep - ws.data()), ws.end());
    if (conflict != kNoClause) {
      return conflict;
    }
  }
  return kNoClause;
}

void Solver::analyze(ClauseRef conflict, std::vector<Lit>& out, int& backtrack_level) {
  out.clear();
  out.push_back(kLitUndef);
  analyze_toclear_.clear();

  int path_count = 0;
  Lit p = kLitUndef;
  int index = static_cast<int>(trail_.size()) - 1;

  do {
    if (conflict == kNoClause) {
      error_ = "conflict analysis reached a decision variable prematurely";
      break;
    }
    const Lit* lits = clauses_.lits(conflict);
    const uint32_t size = clauses_.size(conflict);
    for (uint32_t i = 0; i < size; ++i) {
      const Lit q = lits[i];
      if (q == p) {
        continue;
      }
      int v = var(q);
      const int level = assignment_[v].level;
      if (!seen_[v] && level > 0) {
        seen_[v] = 1;
        analyze_toclear_.push_back(q);
        heuristic_->bump(v);
        if (level == decisionLevel()) {
          ++path_count;
        } else {
          out.push_back(q);
        }
      }
    }

    while (index >= 0 && !seen_[var(trail_[index])]) {
      --index;
    }
    if (index < 0) {
      error_ = "conflict analysis ran out of trail literals";
      break;
    }

    p = trail_[index--];
    seen_[var(p)] = 0;
    --path_count;
    conflict = assignment_[var(p)].reason;
  } while (path_count > 0);

  if (!error_.empty()) {
    for (Lit q : analyze_toclear_) {
      seen_[var(q)] = 0;
    }
    return;
  }

  out[0] = neg(p);

  if (out.size() > 1) {
    uint32_t abstract_levels = 0;
    for (size_t i = 1; i < out.size(); ++i) {
      abstract_levels |= abstractLevel(var(out[i]));
    }

    size_t kept = 1;
    for (size_t i = 1; i < out.size(); ++i) {
      Lit q = out[i];
      if (assignment_[var(q)].reason == kNoClause || !litRedundant(q, abstract_levels)) {
        out[kept++] = q;
      }
    }
    out.resize(kept);

    size_t max_index = 1;
    for (size_t i = 2; i < out.size(); ++i) {
      if (assignment_[var(out[i])].level > assignment_[var(out[max_index])].level) {
        max_index = i;
      }
    }
    std::swap(out[1], out[max_index]);
    backtrack_level = assignment_[var(out[1])].level;
  } else {
    backtrack_level = 0;
  }

  ++lbd_epoch_;
  if (lbd_epoch_ == 0) {
    std::fill(lbd_stamp_.begin(), lbd_stamp_.end(), 0);
    lbd_epoch_ = 1;
  }
  uint32_t lbd = 0;
  for (Lit q : out) {
    const int l = assignment_[var(q)].level;
    if (lbd_stamp_[static_cast<size_t>(l)] != lbd_epoch_) {
      lbd_stamp_[static_cast<size_t>(l)] = lbd_epoch_;
      ++lbd;
    }
  }
  last_lbd_ = lbd;

  for (Lit q : analyze_toclear_) {
    seen_[var(q)] = 0;
  }
}

// Whether the other literals of the learned clause imply p. Everything visited
// on the way stays marked as seen if they do.
bool Solver::litRedundant(Lit p, uint32_t abstract_levels) {
  analyze_stack_.assign(1, p);
  const size_t top = analyze_toclear_.size();

  while (!analyze_stack_.empty()) {
    const Lit q = analyze_stack_.back();
    analyze_stack_.pop_back();
    const ClauseRef reason = assignment_[var(q)].reason;
    const Lit* lits = clauses_.lits(reason);
    const uint32_t size = clauses_.size(reason);
    for (uint32_t i = 0; i < size; ++i) {
      const Lit r = lits[i];
      const int v = var(r);
      if (v == var(q) || seen_[v] || assignment_[v].level == 0) {
        continue;
      }
      if (assignment_[v].reason == kNoClause ||
          (abstractLevel(v) & abstract_levels) == 0) {
        for (size_t k = top; k < analyze_toclear_.size(); ++k) {
          seen_[var(analyze_toclear_[k])] = 0;
        }
        analyze_toclear_.resize(top);
        return false;
      }
      seen_[v] = 1;
      analyze_toclear_.push_back(r);
      analyze_stack_.push_back(r);
    }
  }
  return true;
}

void Solver::cancelUntil(int level) {
  if (decisionLevel() <= level) {
    return;
  }
  int first = trail_lim_[static_cast<size_t>(level)];
  for (int c = static_cast<int>(trail_.size()) - 1; c >= first; --c) {
    const Lit p = trail_[static_cast<size_t>(c)];
    values_[static_cast<size_t>(p)] = 0;
    values_[static_cast<size_t>(neg(p))] = 0;
    phase_[static_cast<size_t>(var(p))] = sign(p) ? 0 : 1;
    heuristic_->unassign(var(p));
  }
  qhead_ = static_cast<size_t>(first);
  trail_.resize(static_cast<size_t>(first));
  trail_lim_.resize(static_cast<size_t>(level));
}

void Solver::addLearnt(std::vector<Lit>& lits, int backtrack_level, uint32_t lbd) {
  writeProofClause(lits);
  if (!error_.empty()) {
    return;
  }
  cancelUntil(backtrack_level);

  if (lits.size() == 1) {
    ++stats_.learnts;
    if (!enqueue(lits[0], kNoClause)) {
      ok_ = false;
    }
    return;
  }

  const ClauseRef clause = clauses_.add(lits, lbd);
  learnts_.push_back(clause);
  ++stats_.learnts;

  attach(clause);
  if (!enqueue(lits[0], clause)) {
    error_ = "asserting learned literal is already false";
    ok_ = false;
  }
  last_lbd_ = lbd;
}

// The literal that a clause implies is always the first one.
bool Solver::isLocked(ClauseRef clause) const {
  const Lit first = clauses_.lits(clause)[0];
  return value(first) == 1 && assignment_[var(first)].reason == clause;
}

void Solver::reduceDB() {
  ++stats_.reductions;

  std::vector<ClauseRef> candidates;
  candidates.reserve(learnts_.size());
  for (ClauseRef clause : learnts_) {
    if (clauses_.size(clause) > 2 && clauses_.lbd(clause) > 2 && !isLocked(clause)) {
      candidates.push_back(clause);
    }
  }
  const size_t remove_count = candidates.size() / 2;
  if (remove_count == 0) {
    return;
  }

  // The worst half: higher LBD, then longer, then older.
  std::sort(candidates.begin(), candidates.end(), [this](ClauseRef a, ClauseRef b) {
    if (clauses_.lbd(a) != clauses_.lbd(b)) {
      return clauses_.lbd(a) > clauses_.lbd(b);
    }
    if (clauses_.size(a) != clauses_.size(b)) {
      return clauses_.size(a) > clauses_.size(b);
    }
    return a < b;
  });
  candidates.resize(remove_count);

  // The references are in order, so a merge finds the ones to remove.
  std::sort(candidates.begin(), candidates.end());
  auto removed = candidates.begin();
  size_t kept = 0;
  for (ClauseRef clause : learnts_) {
    if (removed != candidates.end() && *removed == clause) {
      ++removed;
      writeProofDeletion(clause);
      detach(clause);
      clauses_.remove(clause);
      ++stats_.deleted;
    } else {
      learnts_[kept++] = clause;
    }
  }
  learnts_.resize(kept);
  if (clauses_.worthCompacting()) {
    compact();
  }
}

// Moves the clauses together and updates every reference to them.
void Solver::compact() {
  ClauseArena compacted;
  compacted.reserve(clauses_.used());
  for (std::vector<ClauseRef>* list : {&originals_, &learnts_}) {
    for (ClauseRef& clause : *list) {
      clause = clauses_.moveTo(compacted, clause);
    }
  }
  for (auto& ws : watches_) {
    for (Watcher& watcher : ws) {
      watcher = Watcher(clauses_.movedTo(watcher.clause()), watcher.blocker, watcher.binary());
    }
  }
  for (Lit p : trail_) {
    ClauseRef& reason = assignment_[static_cast<size_t>(var(p))].reason;
    if (reason != kNoClause) {
      reason = clauses_.movedTo(reason);
    }
  }
  clauses_ = std::move(compacted);
}

bool Solver::verifyModel() const {
  const auto satisfied = [this](ClauseRef clause) {
    const Lit* lits = clauses_.lits(clause);
    return std::any_of(lits, lits + clauses_.size(clause),
                       [this](Lit p) { return value(p) == 1; });
  };
  return std::all_of(originals_.begin(), originals_.end(), satisfied) &&
         std::all_of(learnts_.begin(), learnts_.end(), satisfied);
}

uint64_t Solver::luby(uint64_t index) {
  uint64_t size = 1;
  uint64_t seq = 0;
  while (size < index + 1) {
    if (size > (std::numeric_limits<uint64_t>::max() - 1) / 2) {
      break;
    }
    ++seq;
    size = 2 * size + 1;
  }
  while (size - 1 != index) {
    size = (size - 1) >> 1;
    if (size == 0) {
      return 1;
    }
    --seq;
    index %= size;
  }
  return 1ULL << seq;
}

void Solver::openTrace() {
  trace_.open(options_.trace_path, std::ios::out | std::ios::trunc);
  if (!trace_) {
    throw std::runtime_error("cannot open trace file: " + options_.trace_path);
  }
  trace_ << "conflicts,level,trail,learnts,time_ms\n";
}

void Solver::traceRow() {
  if (!trace_.is_open()) {
    return;
  }
  double ms = std::chrono::duration<double, std::milli>(
                  std::chrono::steady_clock::now() - solve_start_)
                  .count();
  trace_ << stats_.conflicts << ',' << decisionLevel() << ',' << trail_.size()
         << ',' << learnts_.size() << ',' << ms << '\n';
}

void Solver::openProof() {
  proof_.open(options_.proof_path, std::ios::out | std::ios::trunc);
  if (!proof_) {
    throw std::runtime_error("cannot open DRAT proof file: " + options_.proof_path);
  }
}

void Solver::writeProofLits(const Lit* lits, size_t size) {
  for (size_t i = 0; i < size; ++i) {
    const int value = sign(lits[i]) ? -(var(lits[i]) + 1) : (var(lits[i]) + 1);
    char buffer[16];
    auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    proof_buffer_.append(buffer, static_cast<size_t>(result.ptr - buffer));
    proof_buffer_.push_back(' ');
  }
  proof_buffer_ += "0\n";
  if (proof_buffer_.size() >= (1u << 20)) {
    flushProof();
  }
}

void Solver::writeProofClause(const std::vector<Lit>& lits) {
  if (proof_.is_open()) {
    ++stats_.proof_clauses;
    writeProofLits(lits.data(), lits.size());
  }
}

void Solver::writeProofDeletion(ClauseRef clause) {
  if (proof_.is_open()) {
    proof_buffer_ += "d ";
    writeProofLits(clauses_.lits(clause), clauses_.size(clause));
  }
}

void Solver::writeProofEmpty() {
  if (!proof_.is_open()) {
    return;
  }
  proof_buffer_ += "0\n";
  ++stats_.proof_clauses;
  flushProof();
}

void Solver::flushProof() {
  if (!proof_.is_open()) {
    return;
  }
  if (!proof_buffer_.empty()) {
    proof_ << proof_buffer_;
    proof_buffer_.clear();
  }
  proof_.flush();
  if (!proof_) {
    error_ = "failed to write DRAT proof";
  }
}

Status Solver::solve() {
  if (solved_) {
    return final_status_;
  }

  solve_start_ = std::chrono::steady_clock::now();
  auto finish = [this](Status status) {
    if (status == Status::Unsat && error_.empty()) {
      writeProofEmpty();
    }
    flushProof();
    if (options_.proof && !error_.empty()) {
      status = Status::Unknown;
    }
    stats_.seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - solve_start_)
            .count();
    final_status_ = status;
    solved_ = true;
    if (status == Status::Unsat) {
      ok_ = false;
    }
    if (trace_.is_open()) {
      trace_.flush();
    }
    return status;
  };

  if (!error_.empty()) {
    return finish(Status::Unknown);
  }
  if (!ok_) {
    return finish(Status::Unsat);
  }

  if (propagate() != kNoClause) {
    return finish(Status::Unsat);
  }
  if (trace_.is_open()) {
    traceRow();
  }

  uint64_t conflicts_since_restart = 0;
  uint64_t restart_index = 0;
  uint64_t restart_limit = options_.restart_base > 0 ? options_.restart_base : 1;
  uint64_t next_reduce = options_.reduce_first;

  while (true) {
    const ClauseRef conflict = propagate();

    if (conflict != kNoClause) {
      ++stats_.conflicts;
      ++conflicts_since_restart;

      if (trace_.is_open() && stats_.conflicts % options_.trace_stride == 0) {
        traceRow();
      }

      if (decisionLevel() == 0) {
        return finish(Status::Unsat);
      }

      int backtrack_level = 0;
      analyze(conflict, learnt_clause_, backtrack_level);
      if (!error_.empty()) {
        return finish(Status::Unknown);
      }

      addLearnt(learnt_clause_, backtrack_level, last_lbd_);
      if (!error_.empty()) {
        return finish(Status::Unknown);
      }
      if (!ok_) {
        return finish(Status::Unsat);
      }

      heuristic_->onConflict();

      if (options_.reduce_db && stats_.conflicts >= next_reduce) {
        reduceDB();
        next_reduce = stats_.conflicts + options_.reduce_first +
                      options_.reduce_inc * stats_.reductions;
      }

      if (options_.restarts && conflicts_since_restart >= restart_limit) {
        cancelUntil(0);
        ++stats_.restarts;
        conflicts_since_restart = 0;
        ++restart_index;
        restart_limit = options_.restart_base * luby(restart_index);
        if (restart_limit == 0) {
          restart_limit = 1;
        }
      }
    } else {
      int v = heuristic_->pick(values_);
      if (v < 0) {
        model_.resize(static_cast<size_t>(nvars_));
        for (int i = 0; i < nvars_; ++i) {
          model_[static_cast<size_t>(i)] = static_cast<int8_t>(value(mkLit(i)));
        }
        if (!verifyModel()) {
          error_ = "internal model check failed";
          return finish(Status::Unknown);
        }
        return finish(Status::Sat);
      }
      ++stats_.decisions;
      trail_lim_.push_back(static_cast<int>(trail_.size()));
      assign(mkLit(v, phase_[static_cast<size_t>(v)] == 0), kNoClause);
    }
  }
}

}  // namespace sat
