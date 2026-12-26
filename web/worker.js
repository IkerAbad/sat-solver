import createSolver from "./satsolver.mjs";
import { countUnsatisfied, parseDimacs, parseOutput } from "./dimacs.js";

const MAX_POINTS = 1200;
const PREVIEW_LINES = 12;

function readTrace(text) {
  const rows = text.trim().split("\n").slice(1);
  const step = Math.max(1, Math.ceil(rows.length / MAX_POINTS));
  const points = [];
  for (let i = 0; i < rows.length; i += step) {
    const [conflicts, level] = rows[i].split(",").map(Number);
    points.push([conflicts, level]);
  }
  if (rows.length > 1) points.push(rows.at(-1).split(",").slice(0, 2).map(Number));
  return points;
}

self.onmessage = async ({ data }) => {
  const { cnf, args, trace, proof } = data;
  const lines = [];
  const errors = [];
  try {
    const formula = parseDimacs(cnf);
    // A new instance for every run, so each one starts with clean memory.
    const solver = await createSolver({
      print: (line) => lines.push(line),
      printErr: (line) => errors.push(line),
    });
    solver.FS.writeFile("/input.cnf", cnf);
    const command = [...args];
    if (trace) command.push("--trace=/trace.csv");
    if (proof) command.push("--proof=/proof.drat");
    command.push("/input.cnf");
    self.postMessage({ type: "started" });
    const code = solver.callMain(command);

    if (code !== 10 && code !== 20) {
      throw new Error(errors.join("\n").replace(/^error: /, "") || `the solver stopped with code ${code}`);
    }
    const result = parseOutput(lines);
    result.type = "done";
    result.clauses = formula.clauses.length;
    if (result.status === "SAT") {
      result.unsatisfied = countUnsatisfied(formula.clauses, result.model);
    }
    if (trace) result.trace = readTrace(solver.FS.readFile("/trace.csv", { encoding: "utf8" }));
    if (proof && result.status === "UNSAT") {
      const bytes = solver.FS.readFile("/proof.drat");
      const head = new TextDecoder().decode(bytes.subarray(0, 4000)).split("\n");
      result.proof = { bytes, preview: head.slice(0, PREVIEW_LINES) };
    }
    self.postMessage(result);
  } catch (error) {
    self.postMessage({ type: "error", message: error?.message || String(error) });
  }
};
