#pragma once

#include <chrono>
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "clauses.hpp"
#include "heuristics.hpp"
#include "literal.hpp"

namespace sat {

struct SolverOptions {
  HeuristicKind heuristic = HeuristicKind::Vsids;
  bool restarts = true;
  uint64_t restart_base = 100;
  bool reduce_db = true;
  uint64_t reduce_first = 2000;
  uint64_t reduce_inc = 300;
  uint64_t seed = 0x243f6a8885a308d3ULL;
  bool trace = false;
  std::string trace_path;
  uint64_t trace_stride = 1;
  bool proof = false;
  std::string proof_path;
};

struct SolverStats {
  uint64_t conflicts = 0;
  uint64_t decisions = 0;
  uint64_t propagations = 0;
  uint64_t restarts = 0;
  uint64_t learnts = 0;
  uint64_t deleted = 0;
  uint64_t reductions = 0;
  uint64_t proof_clauses = 0;
  double seconds = 0.0;
};

enum class Status { Sat, Unsat, Unknown };

const char* statusName(Status status);

class Solver {
public:
  explicit Solver(int nvars, SolverOptions options = {});
  ~Solver();

  Solver(const Solver&) = delete;
  Solver& operator=(const Solver&) = delete;

  // Adds a clause over variables [0, nvars). Returns false if the formula is
  // already known to be unsatisfiable. A tautological clause is ignored.
  bool addClause(std::vector<Lit> lits);

  Status solve();

  int nvars() const { return nvars_; }
  const std::vector<int8_t>& model() const { return model_; }
  const SolverStats& stats() const { return stats_; }
  const std::string& error() const { return error_; }

private:
  int decisionLevel() const { return static_cast<int>(trail_lim_.size()); }
  // 1 true, -1 false, 0 unassigned.
  int value(Lit p) const { return values_[static_cast<size_t>(p)]; }
  bool enqueue(Lit p, ClauseRef reason);
  void assign(Lit p, ClauseRef reason);
  ClauseRef propagate();
  void analyze(ClauseRef conflict, std::vector<Lit>& out, int& backtrack_level);
  bool litRedundant(Lit p, uint32_t abstract_levels);
  // A set of levels in 32 bits, where some levels share a bit.
  uint32_t abstractLevel(int v) const {
    return 1u << (assignment_[static_cast<size_t>(v)].level & 31);
  }
  void cancelUntil(int level);
  void addLearnt(std::vector<Lit>& lits, int backtrack_level, uint32_t lbd);
  void reduceDB();
  bool isLocked(ClauseRef clause) const;
  void compact();
  bool verifyModel() const;
  void attach(ClauseRef clause);
  void detach(ClauseRef clause);

  static uint64_t luby(uint64_t index);
  void openTrace();
  void traceRow();
  void openProof();
  void writeProofLits(const Lit* lits, size_t size);
  void writeProofClause(const std::vector<Lit>& lits);
  void writeProofDeletion(ClauseRef clause);
  void writeProofEmpty();
  void flushProof();

  int nvars_;
  SolverOptions options_;
  std::unique_ptr<DecisionHeuristic> heuristic_;
  bool follows_assignments_;

  // What is known about an assigned variable.
  struct Assignment {
    ClauseRef reason = kNoClause;
    int level = 0;
  };

  std::vector<int8_t> values_;  // by literal
  std::vector<uint8_t> phase_;  // saved phase: 1 means try positive
  std::vector<Assignment> assignment_;
  std::vector<Lit> trail_;
  std::vector<int> trail_lim_;
  size_t qhead_ = 0;

  std::vector<std::vector<Watcher>> watches_;
  ClauseArena clauses_;
  std::vector<ClauseRef> originals_;
  std::vector<ClauseRef> learnts_;

  std::vector<uint8_t> seen_;
  std::vector<Lit> analyze_toclear_;
  std::vector<Lit> analyze_stack_;
  std::vector<Lit> learnt_clause_;
  std::vector<uint32_t> lbd_stamp_;
  uint32_t lbd_epoch_ = 0;
  uint32_t last_lbd_ = 0;

  SolverStats stats_;
  std::vector<int8_t> model_;
  std::string error_;
  bool ok_ = true;
  bool solved_ = false;
  Status final_status_ = Status::Unknown;

  std::ofstream trace_;
  std::ofstream proof_;
  std::string proof_buffer_;
  std::chrono::steady_clock::time_point solve_start_;
};

}  // namespace sat
