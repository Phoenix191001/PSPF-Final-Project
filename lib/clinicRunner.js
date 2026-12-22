// Bridge between the web page and the C program.
// The C program is the real back end. For every request we start it, type the
// answers into its menu (stdin) exactly like a receptionist would, and choose
// "0 Save and exit". Then we read the three .txt files it saved and send them
// to the page.
const fs = require("fs");
const path = require("path");
const { spawn, execFileSync } = require("child_process");

const ROOT = path.join(__dirname, "..");
const BACKEND = path.join(ROOT, "backend");
const STARTER = path.join(BACKEND, "starter");
const DEMO = path.join(BACKEND, "demo");
const ON_VERCEL = !!process.env.VERCEL;
// Vercel can only write to /tmp (and it is wiped when the server sleeps).
const DATA_DIR = ON_VERCEL ? "/tmp/clinic-data" : path.join(BACKEND, "data");
const FILES = ["patients.txt", "doctors.txt", "appointments.txt"];

function findBinary() {
  const local = [path.join(BACKEND, "clinic.exe"), path.join(BACKEND, "clinic")];
  for (const p of local) if (fs.existsSync(p)) return p;

  // Not compiled yet on this computer: try gcc once.
  if (!ON_VERCEL) {
    const out = path.join(BACKEND, process.platform === "win32" ? "clinic.exe" : "clinic");
    try {
      execFileSync("gcc", [path.join(BACKEND, "clinic.c"), "-o", out]);
      return out;
    } catch (e) {
      /* fall through to the prebuilt Linux binary */
    }
  }
  const prebuilt = path.join(BACKEND, "bin", "clinic-linux");
  if (ON_VERCEL) {
    // copy to /tmp so it can be made executable
    const tmp = "/tmp/clinic-bin";
    if (!fs.existsSync(tmp)) {
      fs.copyFileSync(prebuilt, tmp);
      fs.chmodSync(tmp, 0o755);
    }
    return tmp;
  }
  if (process.platform === "linux" && fs.existsSync(prebuilt)) return prebuilt;
  throw new Error("C program not compiled. Run: gcc backend/clinic.c -o backend/clinic");
}

function resetData(from = STARTER) {
  fs.mkdirSync(DATA_DIR, { recursive: true });
  for (const f of FILES) fs.copyFileSync(path.join(from, f), path.join(DATA_DIR, f));
}

function ensureData() {
  if (!fs.existsSync(path.join(DATA_DIR, "doctors.txt"))) resetData();
}

// ---------- reading the .txt files for the page ----------
function readLines(file) {
  const p = path.join(DATA_DIR, file);
  if (!fs.existsSync(p)) return [];
  return fs.readFileSync(p, "utf8").split(/\r?\n/).filter((l) => l.trim() !== "");
}

function readData() {
  const patients = readLines("patients.txt").map((l) => {
    const f = l.split(",");
    return {
      id: +f[0], name: f[1], age: +f[2], phone: f[3], reason: f[4],
      urgency: +f[5], arrivalTime: +f[6], duration: +f[7], status: +f[8],
    };
  });
  const doctors = readLines("doctors.txt").map((l) => {
    const f = l.split(",");
    return {
      id: +f[0], name: f[1], speciality: f[2], startTime: +f[3], endTime: +f[4],
      busyUntil: +f[5], currentPatient: +f[6],
    };
  });
  const appointments = readLines("appointments.txt").map((l) => {
    const f = l.split(",");
    return {
      apptId: +f[0], patientId: +f[1], doctorId: +f[2], startTime: +f[3], endTime: +f[4], active: +f[5],
    };
  });
  return { patients, doctors, appointments, files: rawFiles() };
}

function rawFiles() {
  const out = {};
  for (const f of FILES) {
    const p = path.join(DATA_DIR, f);
    out[f] = fs.existsSync(p) ? fs.readFileSync(p, "utf8") : "";
  }
  return out;
}

// ---------- checking inputs (same rules as readInt / readText in C) ----------
class InputError extends Error {}

function int(v, min, max, label) {
  const n = Number(v);
  if (!Number.isInteger(n) || n < min || n > max) throw new InputError(`${label} must be a whole number from ${min} to ${max}.`);
  return String(n);
}

function text(v, max, label) {
  const s = String(v ?? "").replace(/[,\r\n\t]/g, " ").replace(/[^\x20-\x7E]/g, "").replace(/ +/g, " ").trim().slice(0, max);
  if (!s) throw new InputError(`${label} is required (no commas).`);
  return s;
}

function patientLines(f) {
  return [text(f.name, 29, "Name"), int(f.age, 0, 120, "Age"), text(f.phone, 14, "Phone"), text(f.reason, 39, "Reason")];
}

// The answers for each menu choice, in the exact order the C program asks.
function buildInput(action, f) {
  switch (action) {
    case "state":    return [];
    case "register": return ["1", ...patientLines(f), int(f.urgency, 1, 3, "Urgency")];
    case "book":     return ["2", ...patientLines(f), int(f.urgency, 1, 3, "Urgency"),
                             int(f.doctorId, 1, 999, "Doctor id"), int(f.hour, 0, 23, "Hour"), int(f.minute, 0, 59, "Minute")];
    case "checkin":  return ["3", int(f.patientId, 1, 9999, "Patient id")];
    case "call":     return ["4", int(f.doctorId, 1, 999, "Doctor id")];
    case "severe":   return ["5", ...patientLines(f)];
    case "extend":   return ["6", int(f.doctorId, 1, 999, "Doctor id"), int(f.extra, 1, 120, "Extra minutes")];
    case "missed":   return ["7", int(f.patientId, 1, 9999, "Patient id")];
    case "urgency":  return ["8", int(f.patientId, 1, 9999, "Patient id"), int(f.urgency, 1, 3, "Urgency")];
    case "queues":   return ["9"];
    case "report":   return ["10"];
    default: throw new InputError("Unknown action.");
  }
}

function runC(lines) {
  return new Promise((resolve, reject) => {
    const child = spawn(findBinary(), [], { cwd: DATA_DIR });
    let out = "";
    const timer = setTimeout(() => child.kill(), 5000);
    child.stdout.on("data", (d) => (out += d));
    child.on("error", reject);
    child.on("close", () => { clearTimeout(timer); resolve(out); });
    child.stdin.end(lines.join("\n") + "\n");
  });
}

// Requests run one at a time so two C programs never write the files together.
let lock = Promise.resolve();
function handle(body) {
  const next = lock.then(() => handleOne(body));
  lock = next.catch(() => {});
  return next;
}

// One request from the page: { action, fields, time: {hour, minute} }
async function handleOne(body) {
  body = body || {};
  if (body.action === "reset") {
    resetData();
    return { ok: true, messages: ["[OK] Data reset to the starting files."], console: "", block: "", data: readData() };
  }
  if (body.action === "demo") {   // fill the 3 files with the demo morning (clock 09:10)
    resetData(DEMO);
    return { ok: true, messages: ["[OK] Demo data loaded (set the clock to 09:10)."], console: "", block: "", data: readData() };
  }
  ensureData();
  if (body.action === "watch") {   // read the txt files only; the C program is not started
    return { ok: true, messages: [], console: "", block: "", data: readData() };
  }
  let answers;
  try {
    const t = body.time || {};
    answers = [int(t.hour, 0, 23, "Hour"), int(t.minute, 0, 59, "Minute"),
               ...buildInput(body.action || "state", body.fields || {}), "0"];
  } catch (e) {
    if (e instanceof InputError) return { ok: false, messages: ["[!] " + e.message], console: "", block: "", data: readData() };
    throw e;
  }
  const output = await runC(answers);
  const messages = output.match(/\[(OK|!)\][^\n]*/g) || [];
  // menu 9 and 10 print a block that ends with "=== END ==="
  const m = output.match(/=== (WAITING QUEUES|DAILY REPORT)[\s\S]*?=== END ===/);
  return { ok: true, messages, console: output, block: m ? m[0] : "", input: answers, data: readData() };
}

module.exports = { handle };
