# Group Guide: How Our C Back End Works

**P01 Hospital Appointment & Emergency Queue Manager · Twist T3**
Saad Azfar (027) · Syed Mohsin Raza (023)

All the logic is in **one file: `backend/clinic.c`** (about 727 lines, with comments and blank lines; the longest function is 52 lines). The web page only types answers into its menu.

---

## 1. The 3 `#include` lines (what to say if asked)

`#include` copies a ready-made toolbox into our program. We use three:

| Line | Gives us | Where we use it |
|---|---|---|
| `<stdio.h>` | `printf`, `fopen`, `fgets`, `fprintf`, `fclose`, `sscanf` | screen output, reading and writing the 3 files |
| `<stdlib.h>` | `atoi` (text "45" to number 45), `exit` | `readInt`, `readLine` |
| `<string.h>` | `strcpy` (copy text into a char array) | `addPatient`, `readText` |

**No `#define` at all.** The sizes and codes are written as plain numbers, and the comment block at the top of the file lists what each number means:

- sizes: 100 patients, 5 doctors, 100 appointments
- urgency: 1 emergency, 2 urgent, 3 routine (visit length 45 / 30 / 15)
- status: 0 waiting, 1 in visit, 2 seen, 3 missed, 4 booked

---

## 2. The big picture (say this first)

1. `loadData` reads the 3 text files into arrays.
2. `setClock` asks for the time.
3. Loop: `showMenu`, do the chosen action, `saveData` after every action.

Click **"Show C program output"** on the web page to show what was typed into the menu and what C printed.

---

## 3. Structs and arrays

```c
struct Patient { int id, age, urgency, status;
                 char name[30], phone[15], reason[40];
                 int arrivalTime, duration; };
struct Patient patients[100];   int patientCount = 0;
```
- Same design as the A3 slides; `duration` carries the twist (T3).
- **The waiting line is not a separate structure.** It is every patient in `patients[]` with `status == 0`.
- One array, one source of truth: changing a patient's status changes the line.

---

## 4. Time and the T3 twist

```c
int toMinutes(int hour, int minute) { return hour * 60 + minute; }   /* 9:30 -> 570 */

int durationFor(int urgency)
{
    if (urgency == 1) return 45;
    if (urgency == 2) return 30;
    return 15;
}
```
**T3 lives in `durationFor`.** To change visit lengths, change only these numbers.
The clinic time is the global `now` (minutes since midnight). `setClock` asks for the hour and minute once at start-up (the web page sends them for you). Times are printed with `%02d:%02d` (`now / 60` = hour, `now % 60` = minute).

---

## 5. Booking check: `canFit` and `findNextFree`

```c
int canFit(int d, int start, int end)
{
    if (start < doctors[d].startTime || end > doctors[d].endTime) return 0;   /* outside hours */
    for (i = 0; i < apptCount; i++)
        if (appts[i].active == 1 && appts[i].doctorId == doctors[d].id)
            if (start < appts[i].endTime && appts[i].startTime < end)
                return 0;                                                     /* overlap */
    return 1;
}
```
- **Overlap rule:** two times overlap when `start1 < end2 AND start2 < end1`.
- `findNextFree` tries `t = from, from+5, from+10 ...` and returns the first `t` where `canFit` is true, or `-1`.
- **Trace (slide 10):** bookings 10:00-10:15 and 10:35-10:50, urgent (30 min) at 10:15 gives 10:15-10:45, which overlaps 10:35, so no fit. Next free: **10:50**.

---

## 6. The waiting line (only the `patients` array)

There is no queue code. The "line" is every patient with `status == 0`. Who is next is found with a loop:

```c
/* does patient a come before patient b? earlier arrival first; same arrival: earlier position */
int before(int a, int b) { ... }

/* the next waiting patient of this urgency AFTER patient prev (prev = -1: the first one) */
int nextWaiting(int urgency, int prev)
{
    for (i = 0; i < patientCount; i++) {
        if (patients[i].status != 0 || patients[i].urgency != urgency || i == prev) continue;
        if (prev != -1 && before(i, prev)) continue;          /* skip those already passed */
        if (best == -1 || before(i, best)) best = i;          /* keep the earliest */
    }
    return best;
}
```
- **Next patient** = `nextWaiting(1, -1)` (emergency), else level 2, else level 3. Same level: earliest `arrivalTime` wins (first come, first served).
- **Show the whole line:** `p = nextWaiting(level, -1)`, then `p = nextWaiting(level, p)` again and again until `-1`.
- **Joining the line** is only setting `status = 0` and `arrivalTime = now`.
- **Front of the line** (cut visit, severe emergency): `moveToFront(p)` gives `p` an arrival time one minute before the first one.
- **Nothing to rebuild at start-up:** the files already hold status and arrival time.

**Trace:** Ali (routine, 09:00) and Sara (routine, 09:05) wait. `nextWaiting(3, -1)` checks both and keeps the earlier arrival: Ali. After Ali is called (status 1), the same call gives Sara.

---

## 7. Files: `loadData` and `saveData`

```
patients.txt      1,Ali,30,0300,fever,3,540,15,0
doctors.txt       1,Dr Khan,General,540,1020,585,3
appointments.txt  1,1,1,600,615,1
```
**Reading one line with `sscanf`:**
```c
n = sscanf(line, "%d,%29[^,],%d,...", &patients[i].id, patients[i].name, &patients[i].age, ...);
if (n == 9 ...) patientCount++;
```
- `%d` reads a number; `%29[^,]` reads text up to the next comma (at most 29 characters).
- `sscanf` returns **how many fields it read**. A bad line gives less than 9, so it is skipped.
- A missing file gives a message and starts empty.

**Writing:** `fopen(name, "w")` then `fprintf` one line per record. A text line cannot be edited in place, so every file is written again after every action.

---

## 8. Safe input

- `readLine`: `fgets` one line; if input has ended, save and exit.
- `readInt(prompt, min, max)`: asks again until the line is only digits and inside `min..max`.
- `readText`: refuses empty text and **commas** (a comma would break the file format).

---

## 9. Menu actions (one function each)

| Menu | Function | What it does |
|---|---|---|
| 1 | `registerWalkIn` | `addPatient` (status 0), arrival = now |
| 2 | `bookAppointment` | `canFit`? book (status 4) : print `findNextFree` time |
| 3 | `checkIn` | more than 15 min late: `setMissed`; else status 0, arrival = now |
| 4 | `callNextMenu` | asks doctor id, calls `callNextPatient` (section 10) |
| 5 | `severeEmergency` | see section 11 |
| 6 | `extendVisit` | `busyUntil += extra`; warns if it passes the next booking |
| 7 | `markMissed` | booking inactive, patient status 3: slot free |
| 8 | `changeUrgency` | waiting only: new urgency and duration, arrival = now (back of the new line) |
| 9 | `showQueues` | for each urgency: `nextWaiting(level, -1)`, then `nextWaiting(level, p)` until `-1` |
| 10 | `dailyReport` | counts by urgency and status, visit minutes, missed |

`addPatient` sets id = highest id + 1 and `duration = durationFor(urgency)`. It does not set arrival time or status 0 for a booking; the caller decides.

---

## 10. `callNextPatient(d)`: the core algorithm (slide 8)

```
1. onDuty(d)?          no -> "not on duty", return -1
2. isDoctorFree(d)?    no -> "busy until ..", return -1
3. closeVisit(d)       the last patient becomes seen
4. for level 1, 2, 3:  p = nextWaiting(level, -1)
   emergency: take him (may pass a booking: startVisit warns)
   urgent / routine: only if  now + duration <= nextBooking(d, p)
5. startVisit(d, p)    status 1, busyUntil = now + duration (T3)
```
`nextBooking(d, p)` is the start of the doctor's next booking that still matters (ignoring `p`'s own). With no booking it is the doctor's end time.

## 11. `severeEmergency` (slide 9, decision D1)

1. Register as emergency (45 min).
2. A doctor on duty and free: call at once, nobody is cut.
3. Else a doctor seeing a **routine** patient: that patient is set to waiting and `moveToFront` puts him first in the routine line; the emergency starts there.
4. No routine visit anywhere: `moveToFront` puts the patient first in the emergency line, with a warning.

---

## 12. Cheat sheet: "change this in the code"

| Change asked | Where |
|---|---|
| Visit lengths 60/30/10 | `durationFor` |
| Late grace 10 min | `checkIn`: the `+ 15` |
| Clinic 8:00-16:00 | `doctors.txt` (480 and 960) |
| Search every 10 minutes | `findNextFree`: the `t + 5` |
| Severe may also cut urgent | `severeEmergency`: `urgency == 3` to `urgency >= 2` |
| New menu option | new function, a line in `showMenu`, an `else if` in `main`, raise the `10` in `readInt("Choice: ", 0, 10)` |

After changing the C file, compile again: `gcc backend/clinic.c -o backend/clinic`
(Windows: `-o backend/clinic.exe`).

---

## 13. Changes from the A3 design (say this honestly)

- **No queue structure.** A3 slide 6 had three circular queues. We replaced them with the plain `patients` array: `nextWaiting` finds the next patient (lowest urgency number, then earliest arrival). **Why:** we had not learned queues; the result is the same order (most serious first, first come first served inside a level), with less code and no second copy of the data. **Rejected alternative:** three circular queues (needs enqueue, dequeue, rebuild after restart). **Cost:** finding the next patient loops over all patients (at most 100), which is fast enough here.
- **Typed clock only.** The program no longer reads the computer clock (no `<time.h>`). The time is typed at start-up (on the web page the test clock or the "Real" button sends it). **Why:** less code and one fewer header to explain. **Cost:** the time does not move by itself in the console.
- **C instead of C++:** `fopen/fgets/fprintf/sscanf` instead of `ifstream/ofstream/getline`; `printf` instead of `cout`.
- **Small helpers added:** `onDuty`, `nextBooking`, `closeVisit`, `startVisit`, `setMissed`, `findBooking`, `nextWaiting`, `moveToFront`.
- **`sscanf`** reads each file line, so there is no hand-written comma splitter.
- **Pass by reference:** `readPatientDetails` returns the age through a pointer (`int *age`).

## 14. Honest limits (slide 16)

Routine patients may wait long if emergencies keep coming (D6). An emergency may overrun a booking, with a warning (D8). One shared queue for all doctors (D4). One clinic day only.
