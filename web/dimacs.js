// Independent DIMACS reader and model checker. It shares nothing with the C++
// code on purpose: the page uses it to double-check SAT answers.

export function parseDimacs(text) {
  let nvars = 0;
  let declared = null;
  const clauses = [];
  let current = [];
  for (const raw of text.split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith("c")) continue;
    if (line.startsWith("%")) break;
    if (line.startsWith("p")) {
      const parts = line.split(/\s+/);
      if (parts[1] !== "cnf") throw new Error("the header must be: p cnf <variables> <clauses>");
      nvars = Number(parts[2]);
      declared = Number(parts[3]);
      if (!Number.isInteger(nvars) || !Number.isInteger(declared)) {
        throw new Error("the header must be: p cnf <variables> <clauses>");
      }
      continue;
    }
    for (const token of line.split(/\s+/)) {
      const literal = Number(token);
      if (!Number.isInteger(literal)) throw new Error(`not a literal: ${token.slice(0, 20)}`);
      if (literal === 0) {
        clauses.push(current);
        current = [];
      } else {
        current.push(literal);
      }
    }
  }
  if (declared === null) throw new Error("missing header: p cnf <variables> <clauses>");
  return { nvars, clauses };
}

// Returns the number of clauses the model leaves unsatisfied.
export function countUnsatisfied(clauses, model) {
  const truth = new Set(model);
  let failed = 0;
  for (const clause of clauses) {
    if (!clause.some((literal) => truth.has(literal))) failed += 1;
  }
  return failed;
}

// Turns the text printed by the satsolver command line into an object.
export function parseOutput(lines) {
  const result = { status: "UNKNOWN", stats: {}, model: [] };
  for (const line of lines) {
    if (line.startsWith("c ")) {
      const [, key, value] = line.split(" ");
      result.stats[key] = /^[\d.]+$/.test(value) ? Number(value) : value;
    } else if (line.startsWith("s ")) {
      result.status = { SATISFIABLE: "SAT", UNSATISFIABLE: "UNSAT" }[line.slice(2)] ?? "UNKNOWN";
    } else if (line.startsWith("v")) {
      for (const token of line.slice(1).trim().split(/\s+/)) {
        if (token && token !== "0") result.model.push(Number(token));
      }
    }
  }
  return result;
}
