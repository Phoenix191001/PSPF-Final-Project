import React, { useEffect, useMemo, useRef, useState } from "react";

// ---------- small helpers ----------
const URG = {
  1: { name: "Emergency", cls: "emg", min: 45 },
  2: { name: "Urgent", cls: "urg", min: 30 },
  3: { name: "Routine", cls: "rou", min: 15 },
};
const STATUS = ["Waiting", "In visit", "Seen", "Missed", "Booked"];
const STATUS_CLS = ["s-wait", "s-visit", "s-seen", "s-missed", "s-booked"];

const pad = (n) => String(n).padStart(2, "0");
const fmt = (t) => `${pad(Math.floor(t / 60))}:${pad(t % 60)}`;
const realNow = () => {
  const d = new Date();
  return d.getHours() * 60 + d.getMinutes();
};

function useClock() {
  const [mode, setMode] = useState(() => localStorage.getItem("clockMode") || "test");
  const [test, setTest] = useState(() => Number(localStorage.getItem("clockTest") || 540));
  const [, tick] = useState(0);
  useEffect(() => {
    localStorage.setItem("clockMode", mode);
    localStorage.setItem("clockTest", String(test));
  }, [mode, test]);
  useEffect(() => {
    const id = setInterval(() => tick((x) => x + 1), 20000);
    return () => clearInterval(id);
  }, []);
  const now = mode === "real" ? realNow() : test;
  const shift = (m) => {
    setMode("test");
    setTest(Math.min(23 * 60 + 59, Math.max(0, now + m)));
  };
  return { mode, setMode, now, setTest, shift };
}

// the same order the C program uses: waiting patients, by arrival time (stable)
function queueOf(patients, level) {
  return patients
    .map((p, i) => ({ ...p, pos: i }))
    .filter((p) => p.status === 0 && p.urgency === level)
    .sort((a, b) => a.arrivalTime - b.arrivalTime || a.pos - b.pos);
}

// ---------- app ----------
export default function App() {
  const clock = useClock();
  const [tab, setTab] = useState("desk");
  const [data, setData] = useState({ patients: [], doctors: [], appointments: [], files: {} });
  const [result, setResult] = useState(null);
  const [busy, setBusy] = useState(false);
  const [showSevere, setShowSevere] = useState(false);

  async function run(action, fields = {}, quiet = false) {
    setBusy(true);
    try {
      const res = await fetch("/api/clinic", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          action,
          fields,
          time: { hour: Math.floor(clock.now / 60), minute: clock.now % 60 },
        }),
      });
      const json = await res.json();
      if (json.data) setData(json.data);
      if (!quiet) setResult({ ...json, action, at: Date.now() });
      return json;
    } catch (e) {
      const json = { ok: false, messages: ["[!] Cannot reach the server: " + e.message] };
      setResult({ ...json, action, at: Date.now() });
      return json;
    } finally {
      setBusy(false);
    }
  }

  useEffect(() => {
    run("state", {}, true);
  }, []);

  // Live view: every 2 seconds read the 3 txt files again (no C program started).
  // If one changed (console, text editor, another browser), the page updates by itself.
  const busyRef = useRef(false);
  busyRef.current = busy;
  const lastFiles = useRef("");
  useEffect(() => {
    const id = setInterval(async () => {
      if (busyRef.current || document.hidden) return;
      try {
        const res = await fetch("/api/clinic", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ action: "watch" }),
        });
        const json = await res.json();
        const key = JSON.stringify(json.data && json.data.files);
        if (json.data && key !== lastFiles.current && !busyRef.current) {
          lastFiles.current = key;
          setData(json.data);
        }
      } catch (e) {}
    }, 2000);
    return () => clearInterval(id);
  }, []);

  const tabs = [
    ["desk", "Front desk"],
    ["register", "Register walk-in"],
    ["book", "Book appointment"],
    ["patients", "Patients"],
    ["appts", "Appointments"],
    ["report", "Daily report"],
    ["files", "Data files"],
  ];

  return (
    <div className="app">
      <header className="top">
        <div className="brand">
          <div className="logo" aria-hidden>+</div>
          <div>
            <h1>Clinic Desk</h1>
            <p>Hospital Appointment &amp; Emergency Queue Manager · P01 · Twist T3</p>
          </div>
        </div>
        <Clock clock={clock} />
        <button className="btn severe" onClick={() => setShowSevere(true)}>
          <span className="pulse" /> Severe emergency
        </button>
      </header>

      <nav className="tabs">
        {tabs.map(([id, label]) => (
          <button key={id} className={tab === id ? "tab on" : "tab"} onClick={() => setTab(id)}>
            {label}
          </button>
        ))}
        {busy && <span className="running">running C program…</span>}
      </nav>

      <Result result={result} onClose={() => setResult(null)} />

      <main>
        {tab === "desk" && <FrontDesk data={data} now={clock.now} run={run} />}
        {tab === "register" && <RegisterForm run={run} />}
        {tab === "book" && <BookForm data={data} now={clock.now} run={run} />}
        {tab === "patients" && <PatientsTable data={data} run={run} />}
        {tab === "appts" && <AppointmentsTable data={data} />}
        {tab === "report" && <Report run={run} now={clock.now} />}
        {tab === "files" && <DataFiles data={data} run={run} clock={clock} />}
      </main>

      {showSevere && <SevereModal run={run} onClose={() => setShowSevere(false)} />}

      <footer>
        Saad Azfar (027) · Syed Mohsin Raza (023) · Back end: C program with text files · PSPF Semester Project
      </footer>
    </div>
  );
}

// ---------- clock ----------
function Clock({ clock }) {
  return (
    <div className="clock">
      <div className="clock-time">
        <span className="label">{clock.mode === "real" ? "Real clock" : "Test clock"}</span>
        <b className="big">{fmt(clock.now)}</b>
      </div>
      <label className="set">
        Set
        <input
          type="time"
          value={fmt(clock.now)}
          onChange={(e) => {
            const [h, m] = e.target.value.split(":").map(Number);
            if (!isNaN(h)) {
              clock.setMode("test");
              clock.setTest(h * 60 + m);
            }
          }}
        />
      </label>
      <div className="clock-btns">
        <button onClick={() => clock.shift(-15)}>−15</button>
        <button onClick={() => clock.shift(5)}>+5</button>
        <button onClick={() => clock.shift(15)}>+15</button>
        <button onClick={() => clock.shift(60)}>+60</button>
        <button className={clock.mode === "real" ? "on" : ""} onClick={() => clock.setMode(clock.mode === "real" ? "test" : "real")}>
          Real
        </button>
      </div>
    </div>
  );
}

// ---------- messages from the C program ----------
function Result({ result, onClose }) {
  const [open, setOpen] = useState(false);
  if (!result || !result.messages || result.messages.length === 0) return null;
  return (
    <section className="result" key={result.at}>
      <div className="result-msgs">
        {result.messages.map((m, i) => {
          const ok = m.startsWith("[OK]");
          return (
            <div key={i} className={ok ? "msg ok" : "msg warn"}>
              <b>{ok ? "✓" : "!"}</b> {m.replace(/^\[(OK|!)\]\s*/, "")}
            </div>
          );
        })}
      </div>
      <div className="result-side">
        {result.console && (
          <button className="link" onClick={() => setOpen(!open)}>
            {open ? "Hide" : "Show"} C program output
          </button>
        )}
        <button className="x" onClick={onClose} aria-label="Close">×</button>
      </div>
      {open && (
        <div className="console-wrap">
          <div>
            <h4>Typed into the menu (stdin)</h4>
            <pre className="console">{(result.input || []).join("\n")}</pre>
          </div>
          <div>
            <h4>Printed by the C program (stdout)</h4>
            <pre className="console">{result.console}</pre>
          </div>
        </div>
      )}
    </section>
  );
}

// ---------- front desk ----------
function FrontDesk({ data, now, run }) {
  const { patients, doctors, appointments } = data;
  const [block, setBlock] = useState("");
  return (
    <>
      <h2 className="section">Doctors <span className="hint">Menu 4 Call next · Menu 6 Extend visit</span></h2>
      <div className="doctors">
        {doctors.map((d) => (
          <DoctorCard key={d.id} d={d} now={now} patients={patients} appointments={appointments} run={run} />
        ))}
        {doctors.length === 0 && <p className="empty">No doctors in doctors.txt.</p>}
      </div>

      <h2 className="section">
        Waiting queues <span className="hint">most serious first · first come, first served inside each level</span>
        <button
          className="btn ghost small"
          onClick={async () => {
            const r = await run("queues");
            setBlock(r.block || "");
          }}
        >
          Menu 9 · Show queues (C)
        </button>
      </h2>
      {block && (
        <pre className="console block">
          {block}
          <button className="x" onClick={() => setBlock("")}>×</button>
        </pre>
      )}
      <div className="queues">
        {[1, 2, 3].map((lvl) => (
          <QueueColumn key={lvl} level={lvl} list={queueOf(patients, lvl)} now={now} run={run} />
        ))}
      </div>
    </>
  );
}

function DoctorCard({ d, now, patients, appointments, run }) {
  const [extra, setExtra] = useState(10);
  const onDuty = now >= d.startTime && now < d.endTime;
  const free = d.busyUntil <= now;
  const cur = patients.find((p) => p.id === d.currentPatient);
  const inVisit = cur && cur.status === 1;
  const upcoming = appointments
    .filter((a) => a.active === 1 && a.doctorId === d.id && a.endTime > now)
    .map((a) => ({ ...a, p: patients.find((p) => p.id === a.patientId) }))
    .filter((a) => a.p && (a.p.status === 4 || a.p.status === 0))
    .sort((a, b) => a.startTime - b.startTime);

  let state = "Off duty";
  let cls = "off";
  if (onDuty && !free) { state = `Busy until ${fmt(d.busyUntil)}`; cls = "busy"; }
  else if (onDuty) { state = "Free"; cls = "free"; }

  const start = d.busyUntil - (cur ? cur.duration : 0);
  const pct = inVisit && !free && cur ? Math.min(100, Math.max(0, ((now - start) / (d.busyUntil - start)) * 100)) : 0;

  return (
    <article className={`doctor ${cls}`}>
      <div className="doc-head">
        <div>
          <h3>{d.name}</h3>
          <p className="muted">#{d.id} · {d.speciality} · {fmt(d.startTime)}–{fmt(d.endTime)}</p>
        </div>
        <span className={`pill ${cls}`}>{state}</span>
      </div>

      <div className="doc-visit">
        {inVisit ? (
          <>
            <span className={`dot ${URG[cur.urgency].cls}`} />
            <div>
              <b>{cur.name}</b> <span className="muted">· {URG[cur.urgency].name}, {cur.duration} min</span>
              <div className="bar"><i style={{ width: pct + "%" }} /></div>
            </div>
          </>
        ) : (
          <span className="muted">No patient in a visit</span>
        )}
      </div>

      <div className="doc-next muted">
        Next booking:{" "}
        {upcoming.length ? (
          <b>{fmt(upcoming[0].startTime)} {upcoming[0].p.name}{upcoming[0].p.status === 0 ? " (checked in)" : ""}</b>
        ) : (
          "none"
        )}
      </div>

      <div className="doc-actions">
        <button className="btn primary" onClick={() => run("call", { doctorId: d.id })}>Call next</button>
        <div className="extend">
          <input type="number" min="1" max="120" value={extra} onChange={(e) => setExtra(e.target.value)} />
          <button className="btn ghost" onClick={() => run("extend", { doctorId: d.id, extra })}>Extend</button>
        </div>
      </div>
    </article>
  );
}

function QueueColumn({ level, list, now, run }) {
  const u = URG[level];
  return (
    <section className={`queue ${u.cls}`}>
      <header>
        <h3>{u.name}</h3>
        <span className="count">{list.length}</span>
        <span className="muted small">{u.min} min visits</span>
      </header>
      {list.length === 0 && <p className="empty">Nobody waiting</p>}
      <ol>
        {list.map((p, i) => (
          <li key={p.id}>
            <span className="place">{i + 1}</span>
            <div className="who">
              <b>{p.name}</b>
              <span className="muted small">
                #{p.id} · arrived {fmt(p.arrivalTime)} · waiting {Math.max(0, now - p.arrivalTime)} min · {p.reason}
              </span>
            </div>
            <select
              aria-label="Change urgency"
              value=""
              onChange={(e) => e.target.value && run("urgency", { patientId: p.id, urgency: e.target.value })}
            >
              <option value="">Move…</option>
              {[1, 2, 3].filter((x) => x !== level).map((x) => (
                <option key={x} value={x}>to {URG[x].name}</option>
              ))}
            </select>
          </li>
        ))}
      </ol>
    </section>
  );
}

// ---------- forms ----------
const emptyPatient = { name: "", age: "", phone: "", reason: "", urgency: 3 };

function PatientFields({ f, set, urgency = true }) {
  const ch = (k) => (e) => set({ ...f, [k]: e.target.value.replace(/,/g, "") });
  return (
    <>
      <div className="grid2">
        <label>Name<input required maxLength={29} value={f.name} onChange={ch("name")} /></label>
        <label>Age<input required type="number" min="0" max="120" value={f.age} onChange={ch("age")} /></label>
        <label>Phone<input required maxLength={14} value={f.phone} onChange={ch("phone")} /></label>
        <label>Reason for visit<input required maxLength={39} value={f.reason} onChange={ch("reason")} /></label>
      </div>
      {urgency && (
        <div className="urgency-pick">
          {[1, 2, 3].map((x) => (
            <button
              type="button"
              key={x}
              className={`upick ${URG[x].cls} ${Number(f.urgency) === x ? "on" : ""}`}
              onClick={() => set({ ...f, urgency: x })}
            >
              <b>{URG[x].name}</b>
              <span>{URG[x].min} min visit</span>
            </button>
          ))}
        </div>
      )}
    </>
  );
}

const succeeded = (r) => r && r.messages && r.messages.some((m) => m.startsWith("[OK]"));

function RegisterForm({ run }) {
  const [f, set] = useState(emptyPatient);
  return (
    <form
      className="card form"
      onSubmit={async (e) => {
        e.preventDefault();
        if (succeeded(await run("register", f))) set(emptyPatient);
      }}
    >
      <h2>Register walk-in <span className="hint">Menu 1</span></h2>
      <p className="muted">Arrival time is the clinic clock now. The patient joins the back of the queue for the chosen urgency.</p>
      <PatientFields f={f} set={set} />
      <button className="btn primary">Register walk-in</button>
    </form>
  );
}

function BookForm({ data, now, run }) {
  const [f, set] = useState({ ...emptyPatient, doctorId: data.doctors[0]?.id || 1, time: fmt(Math.ceil(now / 5) * 5) });
  const [offer, setOffer] = useState(null);
  const doc = data.doctors.find((d) => d.id === Number(f.doctorId));

  async function book(time) {
    const [hour, minute] = time.split(":").map(Number);
    const r = await run("book", { ...f, hour, minute });
    setOffer(null);
    if (succeeded(r)) set({ ...emptyPatient, doctorId: f.doctorId, time: f.time });
    else {
      const m = (r.messages || []).join(" ").match(/Next free time: (\d\d:\d\d)/);
      if (m) setOffer(m[1]);
    }
  }

  return (
    <form
      className="card form"
      onSubmit={(e) => {
        e.preventDefault();
        book(f.time);
      }}
    >
      <h2>Book appointment <span className="hint">Menu 2</span></h2>
      <p className="muted">The visit ends at start + visit length (T3). It must be inside the doctor's hours and must not overlap another booking.</p>
      <PatientFields f={f} set={set} />
      <div className="grid2">
        <label>
          Doctor
          <select value={f.doctorId} onChange={(e) => set({ ...f, doctorId: e.target.value })}>
            {data.doctors.map((d) => (
              <option key={d.id} value={d.id}>#{d.id} {d.name} ({fmt(d.startTime)}–{fmt(d.endTime)})</option>
            ))}
          </select>
        </label>
        <label>
          Start time
          <input type="time" step="300" required value={f.time} onChange={(e) => set({ ...f, time: e.target.value })} />
        </label>
      </div>
      {doc && <DayStrip doc={doc} data={data} now={now} />}
      <div className="row">
        <button className="btn primary">Book appointment</button>
        {offer && (
          <button type="button" className="btn offer" onClick={() => { set({ ...f, time: offer }); book(offer); }}>
            Book at next free time {offer}
          </button>
        )}
      </div>
    </form>
  );
}

// the doctor's day with booked blocks, so the receptionist can see gaps
function DayStrip({ doc, data, now }) {
  const span = doc.endTime - doc.startTime;
  const blocks = data.appointments.filter((a) => a.active === 1 && a.doctorId === doc.id);
  const hours = [];
  for (let t = Math.ceil(doc.startTime / 60) * 60; t <= doc.endTime; t += 60) hours.push(t);
  const x = (t) => ((t - doc.startTime) / span) * 100 + "%";
  return (
    <div className="daystrip">
      <div className="strip">
        {blocks.map((a) => {
          const p = data.patients.find((p) => p.id === a.patientId);
          return (
            <div
              key={a.apptId}
              className={`blk ${p ? URG[p.urgency].cls : ""}`}
              style={{ left: x(a.startTime), width: ((a.endTime - a.startTime) / span) * 100 + "%" }}
              title={`${fmt(a.startTime)}–${fmt(a.endTime)} ${p ? p.name : ""}`}
            />
          );
        })}
        {now >= doc.startTime && now <= doc.endTime && <div className="nowline" style={{ left: x(now) }} />}
      </div>
      <div className="ticks">
        {hours.map((t) => (
          <span key={t} style={{ left: x(t) }}>{fmt(t)}</span>
        ))}
      </div>
    </div>
  );
}

function SevereModal({ run, onClose }) {
  const [f, set] = useState(emptyPatient);
  return (
    <div className="modal-bg" onClick={onClose}>
      <form
        className="modal"
        onClick={(e) => e.stopPropagation()}
        onSubmit={async (e) => {
          e.preventDefault();
          const r = await run("severe", f);
          if (r.ok) onClose();
        }}
      >
        <h2 className="danger">Severe emergency <span className="hint">Menu 5</span></h2>
        <ol className="steps">
          <li>Registered as emergency, 45 min.</li>
          <li>A free doctor is called at once. Nobody is cut.</li>
          <li>Else a <b>routine</b> visit is cut; that patient goes to the front of the routine queue.</li>
          <li>No routine visit anywhere: the patient goes to the front of the emergency queue.</li>
        </ol>
        <PatientFields f={f} set={set} urgency={false} />
        <div className="row">
          <button className="btn severe">Admit severe emergency</button>
          <button type="button" className="btn ghost" onClick={onClose}>Cancel</button>
        </div>
      </form>
    </div>
  );
}

// ---------- tables ----------
function PatientsTable({ data, run }) {
  const [filter, setFilter] = useState("all");
  const list = data.patients.filter((p) => filter === "all" || p.status === Number(filter));
  return (
    <div className="card">
      <h2>
        Patients <span className="hint">Menu 3 Check in · Menu 7 Mark missed · Menu 8 Change urgency</span>
      </h2>
      <div className="filters">
        {[["all", "All"], ...STATUS.map((s, i) => [String(i), s])].map(([v, l]) => (
          <button key={v} className={filter === v ? "chip on" : "chip"} onClick={() => setFilter(v)}>{l}</button>
        ))}
      </div>
      <div className="table-wrap">
        <table>
          <thead>
            <tr><th>Id</th><th>Name</th><th>Age</th><th>Phone</th><th>Reason</th><th>Urgency</th><th>Visit</th><th>Arrived</th><th>Status</th><th></th></tr>
          </thead>
          <tbody>
            {list.map((p) => (
              <tr key={p.id}>
                <td>{p.id}</td>
                <td><b>{p.name}</b></td>
                <td>{p.age}</td>
                <td>{p.phone}</td>
                <td>{p.reason}</td>
                <td><span className={`tag ${URG[p.urgency].cls}`}>{URG[p.urgency].name}</span></td>
                <td>{p.duration} min</td>
                <td>{p.arrivalTime === 0 ? "—" : fmt(p.arrivalTime)}</td>
                <td><span className={`status ${STATUS_CLS[p.status]}`}>{STATUS[p.status]}</span></td>
                <td className="actions">
                  {p.status === 4 && (
                    <>
                      <button className="btn small primary" onClick={() => run("checkin", { patientId: p.id })}>Check in</button>
                      <button className="btn small ghost" onClick={() => run("missed", { patientId: p.id })}>Mark missed</button>
                    </>
                  )}
                  {p.status === 0 && (
                    <select value="" onChange={(e) => e.target.value && run("urgency", { patientId: p.id, urgency: e.target.value })}>
                      <option value="">Change urgency…</option>
                      {[1, 2, 3].filter((x) => x !== p.urgency).map((x) => (
                        <option key={x} value={x}>{URG[x].name}</option>
                      ))}
                    </select>
                  )}
                </td>
              </tr>
            ))}
          </tbody>
        </table>
        {list.length === 0 && <p className="empty">No patients here.</p>}
      </div>
    </div>
  );
}

function AppointmentsTable({ data }) {
  const rows = [...data.appointments].sort((a, b) => a.startTime - b.startTime);
  return (
    <div className="card">
      <h2>Appointments <span className="hint">appointments.txt</span></h2>
      <div className="table-wrap">
        <table>
          <thead>
            <tr><th>Id</th><th>Time</th><th>Patient</th><th>Doctor</th><th>Urgency</th><th>Booking</th><th>Patient status</th></tr>
          </thead>
          <tbody>
            {rows.map((a) => {
              const p = data.patients.find((x) => x.id === a.patientId);
              const d = data.doctors.find((x) => x.id === a.doctorId);
              return (
                <tr key={a.apptId} className={a.active ? "" : "faded"}>
                  <td>{a.apptId}</td>
                  <td><b>{fmt(a.startTime)}–{fmt(a.endTime)}</b></td>
                  <td>{p ? `${p.name} (#${p.id})` : `#${a.patientId}`}</td>
                  <td>{d ? d.name : `#${a.doctorId}`}</td>
                  <td>{p && <span className={`tag ${URG[p.urgency].cls}`}>{URG[p.urgency].name}</span>}</td>
                  <td>{a.active ? "Active" : "Inactive (slot free)"}</td>
                  <td>{p && <span className={`status ${STATUS_CLS[p.status]}`}>{STATUS[p.status]}</span>}</td>
                </tr>
              );
            })}
          </tbody>
        </table>
        {rows.length === 0 && <p className="empty">No appointments booked yet.</p>}
      </div>
    </div>
  );
}

// ---------- report: printed by the C program (menu 10) ----------
function Report({ run, now }) {
  const [block, setBlock] = useState("");
  useEffect(() => {
    run("report", {}, true).then((r) => setBlock(r.block || ""));
  }, [now]);
  // each "Label: number" printed by the C program becomes a tile
  const rows = useMemo(() => [...block.matchAll(/([A-Za-z][A-Za-z ]*?)\s*:\s*(\d+)/g)].map((m) => [m[1], m[2]]), [block]);
  return (
    <div className="card">
      <h2>Daily report <span className="hint">Menu 10 · counted by the C program</span></h2>
      <div className="tiles">
        {rows.map(([k, v]) => (
          <div key={k} className="tile">
            <span>{k}</span>
            <b>{v}</b>
          </div>
        ))}
      </div>
      <h4 className="muted">Printed by the C program</h4>
      <pre className="console">{block || "…"}</pre>
    </div>
  );
}

// ---------- the text files ----------
const HEADERS = {
  "patients.txt": "id, name, age, phone, reason, urgency, arrivalTime, duration, status",
  "doctors.txt": "id, name, speciality, start, end, busyUntil, currentPatient",
  "appointments.txt": "id, patientId, doctorId, start, end, active",
};

function DataFiles({ data, run, clock }) {
  return (
    <div className="card">
      <h2>Data files <span className="hint">saved by the C program after every action; the page re-reads them every 2 seconds (live)</span></h2>
      <p className="muted">
        Times are minutes since midnight (9:30 = 570). Urgency 1 emergency, 2 urgent, 3 routine. Status 0 waiting, 1 in
        visit, 2 seen, 3 missed, 4 booked.
      </p>
      <div className="files">
        {Object.keys(HEADERS).map((f) => (
          <div key={f}>
            <h3>{f}</h3>
            <p className="muted small">{HEADERS[f]}</p>
            <pre className="console">{(data.files && data.files[f]) || "(empty)"}</pre>
          </div>
        ))}
      </div>
      <button
        className="btn primary"
        style={{ marginRight: 8 }}
        onClick={() => {
          if (confirm("Replace all data with the demo morning (9 patients, 4 appointments, clock 09:10)?")) {
            clock.setMode("test");
            clock.setTest(550);
            run("demo");
          }
        }}
      >
        Load demo data (clock 09:10)
      </button>
      <button
        className="btn ghost"
        onClick={() => {
          if (confirm("Delete all patients and appointments and start a new day?")) run("reset");
        }}
      >
        Reset to starting files (new day)
      </button>
    </div>
  );
}
