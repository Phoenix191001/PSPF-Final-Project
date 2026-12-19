# Group Guide: How Our C Back End Works

**P01 Hospital Appointment & Emergency Queue Manager · Twist T3**  
Saad Azfar (027) · Syed Mohsin Raza (023)

All the logic is in **one file: `backend/clinic.c`**. The web page only types answers into its menu.

---

## 1. The big picture (say this first in the viva)

1. The program **loads** the 3 text files into arrays (`loadData`).
2. It **rebuilds the 3 queues** from patients who are waiting (`rebuildQueues`).
3. It asks for the **time** (`setClock`).
4. It shows the **menu**, does the action, and **saves all files** after every action.

The web page does the same thing: for every button it runs `clinic`, types the menu number and answers, then types `0` (save and exit). Click **"Show C program output"** on the page to show the professor what was typed and what C printed.

---

## 2. Constants and status codes (top of file)

```c
#define MAX_PATIENTS 100
#define QSIZE        50
#define STEP         5     /* findNextFree tries every 5 minutes */
#define LATE_GRACE   15    /* booked patient may be 15 min late  */

#define WAITING  0
#define IN_VISIT 1
#define SEEN     2
#define MISSED   3
#define BOOKED   4
```
**What:** fixed sizes and rules in one place. Status is a number, saved in the file.
**Change it:** e.g. "allow 10 minutes late" → change `LATE_GRACE` to 10. Nothing else.

---

## 3. The structs and global arrays

```c
struct Patient { int id, age, urgency, status; char name[30], phone[15], reason[40];
                 int arrivalTime, duration; };
struct Doctor  { int id; char name[30]; char speciality[20];
                 int startTime, endTime, busyUntil, currentPatient; };
struct Appointment { int apptId, patientId, doctorId, startTime, endTime, active; };
struct Queue   { int items[QSIZE]; int front, rear, count; };

struct Patient patients[MAX_PATIENTS];   int patientCount = 0;
struct Queue queues[3];   /* [0] emergency, [1] urgent, [2] routine */
```
**What:** same design as our A3 slides. `duration` carries the twist (45/30/15).
**Why `queues[3]`:** the queue of a patient is simply `queues[urgency - 1]`, so we don't need pointers. `queues[0]` is our emgQ, `[1]` urgQ, `[2]` rouQ.
**Queues store positions** (index in `patients[]`), not copies. One source of truth.

---

## 4. Time functions

```c
/* 9:30 -> 570 */
int toMinutes(int hour, int minute) { return hour * 60 + minute; }

/* 570 -> 09:30 */
void showTime(int t) { printf("%02d:%02d", t / 60, t % 60); }

int durationFor(int urgency)
{
    if (urgency == 1) return 45;
    if (urgency == 2) return 30;
    return 15;
}
```
**T3 lives in `durationFor`.** To change visit lengths, change only these numbers.

`getNow()` returns the current time in minutes: either the computer clock (`time()` + `localtime()` from `<time.h>`) or the time we typed at start-up **plus minutes passed since the program started**.

---

## 5. The booking check: `canFit` and `findNextFree`

```c
int canFit(int d, int start, int end)
{
    if (withinHours(d, start, end) == 0) return 0;          /* outside 9-17 etc. */
    for (i = 0; i < apptCount; i++)
        if (appts[i].active == 1 && appts[i].doctorId == doctors[d].id)
            if (start < appts[i].endTime && appts[i].startTime < end)
                return 0;                                    /* overlap */
    return 1;
}
```
**Overlap rule:** two times overlap when `start1 < end2 AND start2 < end1`.
`findNextFree` loops `t = from, from+5, from+10 ...` and returns the first `t` where `canFit` is true, or `-1` ("no slot today").
**Trace example (slide 10):** bookings 10:00–10:15 and 10:35–10:50, urgent (30 min) at 10:15 → 10:15–10:45 overlaps 10:35 → not fit → next free is **10:50**.

---

## 6. Circular queue functions

```c
enqueue:  items[rear] = p;  rear  = (rear + 1) % QSIZE;  count++;
dequeue:  p = items[front]; front = (front + 1) % QSIZE; count--;   /* -1 if empty */
enqueueFront: front = (front - 1 + QSIZE) % QSIZE; items[front] = p; count++;
peek:     returns items[front] without removing (-1 if empty)
```
**`% QSIZE`** makes the index go back to 0 after 49 — that is what "circular" means.
**`removeFromQueue(level, p)`:** take everyone out once, put everyone back except `p` (used by change urgency).
**`enqueueFront`** also sets the patient's arrival time to one minute before the current first patient, so after a restart (queues rebuilt by arrival time) they are still first.

---

## 7. `rebuildQueues` (runs at start-up)

1. Empty all 3 queues.
2. Put the positions of all `WAITING` patients in `list[]`.
3. **Insertion sort** `list[]` by `arrivalTime`.
4. `enqueue` each one into `queues[urgency - 1]`.

Insertion sort in one line: take `key`, move bigger items one place right, drop `key` in the gap.

---

## 8. Files: `loadData`, `saveData`, `getField`

```
patients.txt      1,Ali,30,0300,fever,3,540,15,0
doctors.txt       1,Dr Khan,General,540,1020,585,3
appointments.txt  1,1,1,600,615,1
```
- **Read:** `fopen(..., "r")`, `fgets` one line, `getField(line, n, text)` copies field `n` (counts commas), then `atoi` for numbers or `strncpy` for text. A line with the wrong number of commas is **skipped**. Missing file → message, start empty.
- **Write:** `fopen(..., "w")` rewrites the whole file with `fprintf` (a text line cannot be edited in place).
- `main` calls `saveData()` after **every** menu action, so nothing is lost.

**Add a field (likely viva change):** add it to the struct, add one `getField` line in `loadData`, add one `%d` in the `fprintf` of `saveData`, and change the comma count check (e.g. 8 → 9).

---

## 9. Safe input: `readInt` and `readText`

- `readLine` uses `fgets`; if input has ended it saves and exits.
- `readInt(prompt, min, max)` keeps asking until the line is only digits (a `-` allowed first) **and** inside `min..max`.
- `readText` refuses empty text and **commas** (a comma would break our file format).

---

## 10. Menu actions (one function each)

| Menu | Function | What it does |
|---|---|---|
| 1 | `registerWalkIn` | read details → `addPatient(... WAITING)` → arrival = now → `enqueue` |
| 2 | `bookAppointment` | read details, doctor, time → refuse past time → `canFit`? book (patient status BOOKED) : print `findNextFree` time |
| 3 | `checkIn` | booked patient arrives; more than 15 min late → `setMissed`; else WAITING, arrival = now, `enqueue` |
| 4 | `callNextPatient` | see section 11 |
| 5 | `severeEmergency` | see section 12 |
| 6 | `extendVisit` | `busyUntil += extra` (and patient duration); warns if it passes the next booking |
| 7 | `markMissed` | booking `active = 0`, patient MISSED → slot free |
| 8 | `changeUrgency` | only WAITING: remove from old queue, new urgency + new duration (T3), arrival = now, back of new queue (D5) |
| 9 | `showQueues` | prints each queue from `front`, `(front + i) % QSIZE` |
| 10 | `dailyReport` | counts by urgency and status, total visit minutes, missed |

`addPatient` gives id = highest id + 1 and sets `duration = durationFor(urgency)`. It does **not** enqueue — the caller decides.

---

## 11. `callNextPatient(d)` — the core algorithm (slide 8)

```
1. onDuty(d)?        no  -> "not on duty", return -1
2. isDoctorFree(d)?  no  -> "busy until ..", return -1
3. closeVisit(d)          last patient becomes SEEN
4a. emergency queue not empty  -> take it (may pass a booking: warning, D8)
4b. bookedPatientDue(d)        -> checked-in patient whose booking time has come
4c. urgent head, then routine head: only if  now + duration <= nextBooking(d, p)
5. startVisit(d, p): status IN_VISIT, busyUntil = now + duration (T3)
```
`nextBooking(d, p)` = start of the doctor's next booking that still matters (ignores `p`'s own booking). If none, it is the doctor's end time, so an urgent or routine visit never runs past closing.

---

## 12. `severeEmergency` (slide 9, decision D1)

1. Register as emergency (45 min).
2. Any doctor on duty and free? → call at once, nobody cut.
3. Else find a doctor seeing a **routine** patient → that patient goes back to the **front** of the routine queue (`enqueueFront`), the emergency starts there.
4. No routine visit anywhere → emergency goes to the **front** of the emergency queue, with a warning.

---

## 13. Quick "professor asks for a change" cheat sheet

| Change asked | Where |
|---|---|
| Visit lengths 60/30/10 | `durationFor` |
| Late grace 10 min | `#define LATE_GRACE` |
| Clinic 8:00–16:00 | the start/end numbers in `doctors.txt` (480, 960) |
| More doctors | `MAX_DOCTORS` + a line in `doctors.txt` |
| Search every 10 min | `#define STEP 10` |
| Severe may also cut urgent | in `severeEmergency`, `urgency == 3` → `urgency >= 2` |
| New menu option | add a function, a `printf` line in `showMenu`, an `else if` in `main`, and raise `readInt(..., 0, 10)` max |

After changing C: compile again `gcc backend/clinic.c -o backend/clinic` (Windows: `-o backend/clinic.exe`).

---

## 14. Things we changed from the A3 design (say this honestly)

- **C instead of C++:** `fopen/fgets/fprintf` instead of `ifstream/ofstream/getline`; `printf` instead of `cout`. Same structure and functions.
- **Queues as `queues[3]`** instead of 3 separate variables, so functions use a level number instead of pointers.
- **Extra small helpers:** `onDuty`, `nextBooking`, `bookedPatientDue`, `closeVisit`, `startVisit`, `setMissed`, `getField`, `peek`. They split the big functions into small steps.
- **Booked patient's turn:** when a checked-in patient's booking time arrives, that doctor calls them before urgent/routine walk-ins (otherwise the protected slot could not be used).
- **Booking in the past is refused.**

## 15. Honest limits (from slide 16)

Routine patients may wait long if emergencies keep coming (D6). Emergency may overrun a booking, with a warning (D8). One shared queue for all doctors (D4). One clinic day only.
