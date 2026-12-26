import { parseDimacs } from "./dimacs.js";

const WARN_BYTES = 1_000_000;
const MAX_BYTES = 8_000_000;

const EXAMPLES = [
  ["color_planted_c40_k4_p03_s1", "Colouring, 40 vertices, 4 colours", "Satisfiable graph colouring. Each variable says whether a vertex takes a colour."],
  ["r3sat_n150_s1", "Random 3-SAT, 150 variables", "Satisfiable, near the ratio where random formulas are hardest."],
  ["r3sat_n200_s1", "Random 3-SAT, 200 variables", "Satisfiable. MiniSat needs about a fifth of the conflicts here."],
  ["php_5_4", "Pigeonhole, 6 pigeons in 5 holes", "Unsatisfiable, and obvious to a person."],
  ["php_8_7", "Pigeonhole, 9 pigeons in 8 holes", "Unsatisfiable. The same idea, but resolution proofs grow exponentially."],
  ["color_c80_k4_p011_s1", "Colouring, 80 vertices, 4 colours", "Unsatisfiable graph colouring: four colours are not enough."],
  ["r3sat_n250_s1", "Random 3-SAT, 250 variables", "Unsatisfiable. The hardest one of the benchmark, a few seconds."],
];

const $ = (id) => document.getElementById(id);
const integer = new Intl.NumberFormat("en");
const STATS = ["conflicts", "decisions", "propagations", "restarts", "learnts"];

let worker = null;
let timer = null;
let clock = null;
let proofUrl = null;
let proofName = "proof.drat";
let points = [];
let inputVersion = 0;

function verdict(state, word, note) {
  $("verdict").dataset.state = state;
  $("word").textContent = word;
  $("note").textContent = note;
}

function formatTime(seconds) {
  return seconds < 1 ? `${(seconds * 1000).toFixed(1)} ms` : `${seconds.toFixed(2)} s`;
}

function formatBytes(bytes) {
  if (bytes < 1024) return `${bytes} B`;
  return bytes < 1048576 ? `${(bytes / 1024).toFixed(1)} KiB` : `${(bytes / 1048576).toFixed(2)} MiB`;
}

function clearResults() {
  for (const key of ["time", ...STATS]) $(`s-${key}`).textContent = "-";
  for (const id of ["trace-block", "model-block", "proof-block"]) $(id).hidden = true;
  if (proofUrl) URL.revokeObjectURL(proofUrl);
  proofUrl = null;
}

function describeInput() {
  const text = $("cnf").value;
  if (!text.trim()) {
    $("size").textContent = "Empty";
    return;
  }
  try {
    const { nvars, clauses } = parseDimacs(text);
    const large = text.length > WARN_BYTES ? ", large for a browser" : "";
    $("size").textContent = `${integer.format(nvars)} variables, ${integer.format(clauses.length)} clauses${large}`;
  } catch (error) {
    $("size").textContent = error.message;
  }
}

function stop() {
  worker?.terminate();
  worker = null;
  clearTimeout(timer);
  clearInterval(clock);
  $("solve").disabled = false;
  $("cancel").disabled = true;
}

function drawTrace() {
  const canvas = $("trace");
  if (!points.length || $("trace-block").hidden) return;
  const ratio = window.devicePixelRatio || 1;
  const width = canvas.clientWidth;
  const height = 230;
  canvas.width = width * ratio;
  canvas.height = height * ratio;
  const context = canvas.getContext("2d");
  context.scale(ratio, ratio);
  const left = 40;
  const bottom = height - 26;
  const top = 10;
  const maxX = Math.max(1, points.at(-1)[0]);
  const maxY = Math.max(1, ...points.map((point) => point[1]));
  const x = (value) => left + (value / maxX) * (width - left - 8);
  const y = (value) => bottom - (value / maxY) * (bottom - top);

  context.font = "11px ui-monospace, Consolas, monospace";
  context.fillStyle = "#8b9bad";
  context.strokeStyle = "#1d2a38";
  context.textAlign = "right";
  for (const value of new Set([0, Math.round(maxY / 2), maxY])) {
    context.beginPath();
    context.moveTo(left, y(value));
    context.lineTo(width - 8, y(value));
    context.stroke();
    context.fillText(String(value), left - 8, y(value) + 4);
  }
  context.fillText(`${integer.format(maxX)} conflicts`, width - 8, height - 6);
  context.textAlign = "left";
  context.fillText("0", left, height - 6);

  context.strokeStyle = "#5eead4";
  context.lineWidth = points.length > 400 ? 0.8 : 1.4;
  context.beginPath();
  points.forEach(([conflict, level], index) => {
    if (index) context.lineTo(x(conflict), y(level));
    else context.moveTo(x(conflict), y(level));
  });
  context.stroke();
}

function showModel(model) {
  const cells = document.createDocumentFragment();
  for (const literal of model.slice(0, 2000)) {
    const cell = document.createElement("span");
    cell.className = literal > 0 ? "on" : "off";
    cell.title = `x${Math.abs(literal)} = ${literal > 0}`;
    cells.append(cell);
  }
  $("model").replaceChildren(cells);
  $("model-block").hidden = false;
}

function showResult(result) {
  $("s-time").textContent = formatTime(result.stats.time);
  for (const key of STATS) $(`s-${key}`).textContent = integer.format(result.stats[key]);
  if (result.status === "SAT") {
    const ok = result.unsatisfied === 0;
    verdict(
      ok ? "sat" : "error",
      ok ? "SAT" : "Wrong model",
      ok
        ? `Model verified: it satisfies all ${integer.format(result.clauses)} clauses.`
        : `The model leaves ${result.unsatisfied} clauses unsatisfied. Please open an issue.`,
    );
    showModel(result.model);
  } else {
    verdict("unsat", "UNSAT", "No assignment satisfies every clause.");
  }
  if (result.trace?.length > 1) {
    points = result.trace;
    $("trace-block").hidden = false;
    drawTrace();
  }
  if (result.proof) {
    const { bytes, preview } = result.proof;
    proofUrl = URL.createObjectURL(new Blob([bytes], { type: "text/plain" }));
    $("proof-note").textContent =
      `${formatBytes(bytes.length)}. This page does not check it: use drat-trim, as the repository's CI does.`;
    $("proof-text").textContent = preview.join("\n");
    $("proof-block").hidden = false;
  }
}

function solve({ scroll = true } = {}) {
  const cnf = $("cnf").value;
  clearResults();
  if (!cnf.trim()) {
    verdict("error", "Nothing to solve", "Paste a formula or pick an example.");
    return;
  }
  if (cnf.length > MAX_BYTES) {
    verdict("error", "Too large", "This formula is over 8 MB. Use the native solver for it.");
    return;
  }
  const args = [`--heuristic=${$("heuristic").value}`];
  if (!$("restarts").checked) args.push("--no-restarts");
  if (!$("reduce").checked) args.push("--no-reduce");
  const limit = Number($("limit").value);
  proofName = `${$("example").value || "formula"}.drat`;

  $("solve").disabled = true;
  $("cancel").disabled = false;
  verdict("running", "Solving", "Loading the solver.");
  worker = new Worker("./worker.js", { type: "module" });
  worker.onmessage = ({ data }) => {
    if (data.type === "started") {
      const start = performance.now();
      clock = setInterval(() => {
        $("note").textContent = `${((performance.now() - start) / 1000).toFixed(1)} s of ${limit} s`;
      }, 100);
      timer = setTimeout(() => {
        stop();
        verdict("error", "Time limit", `No answer in ${limit} seconds. Try another heuristic or a longer limit.`);
      }, limit * 1000);
      return;
    }
    stop();
    if (data.type === "error") verdict("error", "Error", data.message);
    else showResult(data);
  };
  worker.onerror = (event) => {
    stop();
    verdict("error", "Error", event.message || "The solver could not be loaded.");
  };
  worker.postMessage({ cnf, args, trace: true, proof: $("proof").checked });
  if (scroll && $("verdict").getBoundingClientRect().top > window.innerHeight) {
    $("verdict").scrollIntoView({ behavior: "smooth", block: "start" });
  }
}

// Returns false if the input changed while the example was on its way.
async function loadExample(name) {
  const version = inputVersion;
  const example = EXAMPLES.find((entry) => entry[0] === name);
  if (!example) {
    $("example-note").textContent = "Your own formula.";
    return true;
  }
  $("example-note").textContent = example[2];
  const response = await fetch(`./instances/${name}.cnf`);
  if (!response.ok) throw new Error(`could not load ${name}`);
  const text = await response.text();
  if (version !== inputVersion) return false;
  $("cnf").value = text;
  describeInput();
  return true;
}

for (const [value, label] of EXAMPLES) $("example").add(new Option(label, value));
$("example").add(new Option("Your own formula", ""));

function changeInput() {
  inputVersion += 1;
  stop();
  clearResults();
  verdict("idle", "Ready", "Press Solve to start.");
}

$("example").addEventListener("change", () => {
  changeInput();
  loadExample($("example").value).catch((error) => verdict("error", "Error", error.message));
});
$("cnf").addEventListener("input", () => {
  $("example").value = "";
  $("example-note").textContent = "Your own formula.";
  changeInput();
  describeInput();
});
$("file").addEventListener("change", async () => {
  const [file] = $("file").files;
  if (!file) return;
  changeInput();
  if (file.size > MAX_BYTES) {
    verdict("error", "Too large", "This file is over 8 MB. Use the native solver for it.");
  } else {
    const version = inputVersion;
    const text = await file.text();
    if (version !== inputVersion) return;
    $("cnf").value = text;
    $("example").value = "";
    $("example-note").textContent = file.name;
    describeInput();
  }
  $("file").value = "";
});
$("solve").addEventListener("click", () => solve());
$("cancel").addEventListener("click", () => {
  stop();
  verdict("idle", "Cancelled", "Press Solve to start again.");
});
$("download").addEventListener("click", () => {
  const link = document.createElement("a");
  link.href = proofUrl;
  link.download = proofName;
  link.click();
});
window.addEventListener("resize", drawTrace);

loadExample(EXAMPLES[0][0])
  .then((loaded) => loaded && solve({ scroll: false }))
  .catch((error) => verdict("error", "Error", error.message));
