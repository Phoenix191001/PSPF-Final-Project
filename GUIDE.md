# Group Guide: How Our C Back End Works

**P01 Hospital Appointment & Emergency Queue Manager · Twist T3**
Saad Azfar (027) · Syed Mohsin Raza (023)

All the logic is in **one file: `backend/clinic.c`** (about 850 lines, with the comment block and one function per job). The web page only types answers into its menu.

---

## 1. The 4 `#include` lines (what to say if asked)

`#include` copies a ready-made toolbox into our program. We use four:

| Line | Gives us | Where we use it |
|---|---|---|
| `<stdio.h>` | `printf`, `fopen`, `fgets`, `fprintf`, `fclose`, `sscanf` | screen output, reading and writing the 3 files |
| `<stdlib.h>` | `atoi` (text "45" to number 45), `exit` | `readInt`, `readLine` |
| `<string.h>` | `strcpy` (copy text into a char array) | `addPatient`, `readText` |
| `<time.h>` | `time`, `localtime` (the computer clock) | `getNow` only |

**No `#define` at all.** The sizes and codes are written as plain numbers, and the comment block at the top of the file lists what each number means:

- sizes: 100 patients, 5 doctors, 100 appointments, 50 per queue
- urgency: 1 emergency, 2 urgent, 3 routine (visit length 45 / 30 / 15)
- status: 0 waiting, 1 in visit, 2 seen, 3 missed, 4 booked

---

## 2. The big picture (say this first)

1. `loadData` reads the 3 text files into arrays.
2. `rebuildQueues` makes the 3 queues from the waiting patients.
3. `setClock` asks for the time.
4. Loop: `showMenu`, do the chosen action, `saveData` after every action.

Click **"Show C program output"** on the web page to show what was typed into the menu and what C printed.

---

## 3. Structs and arrays

```c
struct Patient { int id, age, urgency, status;
                 char name[30], phone[15], reason[40];
                 int arrivalTime, duration; };
struct Patient patients[100];   int patientCount = 0;
struct Queue queues[3];         /* [0] emergency, [1] urgent, [2] routine */
```
- Same design as the A3 slides; `duration` carries the twist (T3).
- The queue of a patient is `queues[urgency - 1]`, so no pointers are needed.
- **Queues hold positions** (index in `patients[]`), not copies: one source of truth.

---

## 4. Time and the T3 twist

```c
int toMinutes(int hour, int minute) { return hour * 60 + minute; }   /* 9:30 -> 570 */
void showTime(int t) { printf("%02d:%02d", t / 60, t % 60); }        /* 570 -> 09:30 */

int durationFor(int urgency)
{
    if (urgency == 1) return 45;
    if (urgency == 2) return 30;
    return 15;
}
```
**T3 lives in `durationFor`.** To change visit lengths, change only these numbers.
`getNow()` gives the current minutes: the computer clock, or the typed time plus the minutes passed since start-up.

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

## 6. The queue in 5 minutes (it is only an array and 3 numbers)

A queue is a waiting line: **first in, first out**. We build it from things you know: an array and 3 ints.

```c
struct Queue { int items[50];   /* the array: who is waiting (patient positions) */
               int front;       /* index of the FIRST person in line             */
               int rear;        /* index of the next EMPTY place at the back     */
               int count; };    /* how many are waiting                          */
```
- **Join the back (`enqueue`):** write at `rear`, then move `rear` one step: `items[rear] = p; rear = (rear + 1) % 50; count++;`
- **Leave the front (`dequeue`):** read at `front`, then move `front` one step: `p = items[front]; front = (front + 1) % 50; count--;`
- **`% 50` = "circular":** after place 49 the next place is 0 again, so the array never runs out while few people wait.
- **`peek`:** look at `items[front]` without moving anything. Empty queue gives `-1`.

**Trace** (front 0, rear 0, count 0): Ali joins (`items[0]=Ali`, rear 1), Sara joins (`items[1]=Sara`, rear 2). Next call: dequeue gives Ali (front 1, count 1). Sara is now first.

**Why 3 queues:** each level has its own line, so "most serious first" is just: look at emergency, then urgent, then routine. Inside a line the order is first come, first served.

```c
enqueueFront: front = (front + 49) % 50;  items[front] = p;  count++;   /* join at the FRONT */
```
- `removeFromQueue(level, p)`: take everyone out once with `dequeue`, put back everyone except `p` with `enqueue` (used by change urgency).
- `enqueueFront` also sets the arrival time one minute before the first patient, so after a restart the patient is still first.

**`rebuildQueues`** (start-up): empty the queues, collect the positions of waiting patients, insertion-sort them by `arrivalTime`, `enqueue` each into `queues[urgency - 1]`.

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
| 1 | `registerWalkIn` | `addPatient` (status 0), arrival = now, `enqueue` |
| 2 | `bookAppointment` | `canFit`? book (status 4) : print `findNextFree` time |
| 3 | `checkIn` | more than 15 min late: `setMissed`; else status 0, arrival = now, `enqueue` |
| 4 | `callNextMenu` | asks doctor id, calls `callNextPatient` (section 10) |
| 5 | `severeEmergency` | see section 11 |
| 6 | `extendVisit` | `busyUntil += extra`; warns if it passes the next booking |
| 7 | `markMissed` | booking inactive, patient status 3: slot free |
| 8 | `changeUrgency` | waiting only: leave old queue, new urgency and duration, back of new queue |
| 9 | `showQueues` | prints each queue from `front`: `(front + i) % 50` |
| 10 | `dailyReport` | counts by urgency and status, visit minutes, missed |

`addPatient` sets id = highest id + 1 and `duration = durationFor(urgency)`. It does **not** enqueue; the caller decides.

---

## 10. `callNextPatient(d)`: the core algorithm (slide 8)

```
1. onDuty(d)?          no -> "not on duty", return -1
2. isDoctorFree(d)?    no -> "busy until ..", return -1
3. closeVisit(d)       the last patient becomes seen
4. emergency queue not empty -> take him (may pass a booking: startVisit warns)
5. urgent head, then routine head: only if  now + duration <= nextBooking(d, p)
6. startVisit(d, p)    status 1, busyUntil = now + duration (T3)
```
`nextBooking(d, p)` is the start of the doctor's next booking that still matters (ignoring `p`'s own). With no booking it is the doctor's end time.

## 11. `severeEmergency` (slide 9, decision D1)

1. Register as emergency (45 min).
2. A doctor on duty and free: call at once, nobody is cut.
3. Else a doctor seeing a **routine** patient: that patient goes to the **front** of the routine queue, the emergency starts there.
4. No routine visit anywhere: the patient goes to the **front** of the emergency queue, with a warning.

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

- **C instead of C++:** `fopen/fgets/fprintf/sscanf` instead of `ifstream/ofstream/getline`; `printf` instead of `cout`. Same structure and functions.
- **`queues[3]`** instead of 3 separate variables, so functions use a level number.
- **Small helpers added:** `onDuty`, `nextBooking`, `closeVisit`, `startVisit`, `setMissed`, `peek`.
- **`sscanf`** reads each file line, so there is no hand-written comma splitter.

## 14. Honest limits (slide 16)

Routine patients may wait long if emergencies keep coming (D6). An emergency may overrun a booking, with a warning (D8). One shared queue for all doctors (D4). One clinic day only.
