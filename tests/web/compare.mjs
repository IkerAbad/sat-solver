// Runs every benchmark instance through the native binary and the WebAssembly
// build and requires the same exit code and the same output, except the time.
//
//   node tests/web/compare.mjs build/satsolver build/web

import { spawnSync } from "node:child_process";
import { readdirSync, readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

const [native, web] = process.argv.slice(2).map((path) => resolve(path));
const load = (name) => import(pathToFileURL(join(web, name)));
const { default: createSolver } = await load("satsolver.mjs");
const { countUnsatisfied, parseDimacs, parseOutput } = await load("dimacs.js");

const OPTIONS = ["--heuristic=vsids", "--heuristic=vmtf", "--heuristic=random", "--no-restarts", "--no-reduce"];
// These take long without VSIDS, so they run with the default options only.
const SLOW = new Set([
  "r3sat_n250_s1.cnf",
  "php_8_7.cnf",
  "factor_16777213.cnf",
  "factor_268435399.cnf",
  "factor_1073602561.cnf",
]);

const withoutTime = (lines) => lines.filter((line) => line && !line.startsWith("c time ")).join("\n");

let cases = 0;
let failures = 0;
for (const file of readdirSync(join(web, "instances")).filter((name) => name.endsWith(".cnf")).sort()) {
  const path = join(web, "instances", file);
  const text = readFileSync(path, "utf8");
  for (const option of SLOW.has(file) ? OPTIONS.slice(0, 1) : OPTIONS) {
    const reference = spawnSync(native, [option, path], { encoding: "utf8" });
    const lines = [];
    const solver = await createSolver({ print: (line) => lines.push(line), printErr: (line) => lines.push(line) });
    solver.FS.writeFile("/input.cnf", text);
    const code = solver.callMain([option, "/input.cnf"]);

    const problems = [];
    if (code !== reference.status) problems.push(`exit code ${code}, native ${reference.status}`);
    if (withoutTime(lines) !== withoutTime(reference.stdout.split(/\r?\n/))) problems.push("different output");
    const result = parseOutput(lines);
    if (result.status === "SAT" && countUnsatisfied(parseDimacs(text).clauses, result.model) !== 0) {
      problems.push("the model does not satisfy the formula");
    }
    cases += 1;
    if (problems.length) {
      failures += 1;
      console.error(`FAIL ${file} ${option}: ${problems.join(", ")}`);
    }
  }
}

console.log(`${cases} runs compared, ${failures} different`);
process.exit(failures || cases === 0 ? 1 : 0);
