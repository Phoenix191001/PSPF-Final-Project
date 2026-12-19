/*
   P01 - Hospital Appointment & Emergency Queue Manager
   Twist T3: visit length depends on the patient
             (Emergency 45 min, Urgent 30 min, Routine 15 min)

   Group: Saad Azfar (027), Syed Mohsin Raza (023)

   How it works:
   - All data is kept in arrays of structs while the program runs.
   - Data is saved in 3 text files: patients.txt, doctors.txt, appointments.txt
   - Every time is stored as minutes since midnight (9:30 = 570).
   - Three circular queues (emergency, urgent, routine) hold array positions.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---------- fixed sizes and rules ---------- */
#define MAX_PATIENTS 100
#define MAX_DOCTORS  5
#define MAX_APPTS    100
#define QSIZE        50
#define STEP         5     /* findNextFree() tries every 5 minutes        */
#define LATE_GRACE   15    /* a booked patient may be 15 minutes late     */

/* ---------- patient status codes ---------- */
#define WAITING  0
#define IN_VISIT 1
#define SEEN     2
#define MISSED   3
#define BOOKED   4

/* ---------- structures ---------- */
struct Patient {
    int id, age, urgency, status;     /* urgency: 1 emergency, 2 urgent, 3 routine */
    char name[30], phone[15], reason[40];
    int arrivalTime, duration;        /* duration = T3 twist                       */
};

struct Doctor {
    int id;
    char name[30];
    char speciality[20];
    int startTime, endTime;           /* working hours, in minutes                 */
    int busyUntil;                    /* doctor is busy until this time            */
    int currentPatient;               /* id of patient in visit, -1 = nobody       */
};

struct Appointment {
    int apptId, patientId, doctorId, startTime, endTime;
    int active;                       /* 1 = booking stands, 0 = cancelled/missed  */
};

struct Queue {
    int items[QSIZE];                 /* positions in patients[], not copies       */
    int front, rear, count;
};

/* ---------- global data ---------- */
struct Patient patients[MAX_PATIENTS];
struct Doctor doctors[MAX_DOCTORS];
struct Appointment appts[MAX_APPTS];
int patientCount = 0, doctorCount = 0, apptCount = 0;

/* queues[0] = emergency (emgQ), queues[1] = urgent (urgQ), queues[2] = routine (rouQ)
   so the queue of a patient is queues[urgency - 1] */
struct Queue queues[3];

/* names for printing: urgencyNames[1] is "emergency" (index 0 not used) */
char urgencyNames[4][12] = {"", "emergency", "urgent", "routine"};

/* clock: typed time or computer clock */
int useComputerClock = 0;
int typedTime = 0;
time_t startSeconds;


/* =====================================================================
   TIME FUNCTIONS
   ===================================================================== */

int toMinutes(int hour, int minute)
{
    return hour * 60 + minute;
}

void showTime(int t)
{
    printf("%02d:%02d", t / 60, t % 60);
}

int getNow()
{
    if (useComputerClock == 1) {
        time_t raw = time(NULL);
        struct tm *t = localtime(&raw);
        return t->tm_hour * 60 + t->tm_min;
    }
    /* typed time + the whole minutes that have passed since the program started */
    return typedTime + (int)(time(NULL) - startSeconds) / 60;
}

/* T3: the visit length depends on the urgency */
int durationFor(int urgency)
{
    if (urgency == 1) return 45;
    if (urgency == 2) return 30;
    return 15;
}

/* is the time from start to end inside doctor d's working hours? */
int withinHours(int d, int start, int end)
{
    if (start >= doctors[d].startTime && end <= doctors[d].endTime)
        return 1;
    return 0;
}

/* is doctor d working right now? */
int onDuty(int d)
{
    int now = getNow();
    if (now >= doctors[d].startTime && now < doctors[d].endTime)
        return 1;
    return 0;
}

int isDoctorFree(int d)
{
    if (doctors[d].busyUntil <= getNow())
        return 1;
    return 0;
}

/* can doctor d take a booking from start to end?
   no if outside hours, or if it overlaps another active booking:
   two times overlap when start1 < end2 AND start2 < end1 */
int canFit(int d, int start, int end)
{
    int i;
    if (withinHours(d, start, end) == 0)
        return 0;

    for (i = 0; i < apptCount; i++) {
        if (appts[i].active == 1 && appts[i].doctorId == doctors[d].id) {
            if (start < appts[i].endTime && appts[i].startTime < end)
                return 0;
        }
    }
    return 1;
}

/* first time (from 'from', every STEP minutes) where the visit fits, or -1 */
int findNextFree(int d, int from, int duration)
{
    int t;
    for (t = from; t + duration <= doctors[d].endTime; t = t + STEP) {
        if (canFit(d, t, t + duration) == 1)
            return t;
    }
    return -1;
}


/* =====================================================================
   FIND FUNCTIONS  (id -> position in the array, -1 if not found)
   ===================================================================== */

int findPatient(int id)
{
    int i;
    for (i = 0; i < patientCount; i++) {
        if (patients[i].id == id)
            return i;
    }
    return -1;
}

int findDoctor(int id)
{
    int i;
    for (i = 0; i < doctorCount; i++) {
        if (doctors[i].id == id)
            return i;
    }
    return -1;
}

/* the active appointment of a patient, -1 if none */
int findAppointmentOf(int patientId)
{
    int i;
    for (i = 0; i < apptCount; i++) {
        if (appts[i].active == 1 && appts[i].patientId == patientId)
            return i;
    }
    return -1;
}

/* start time of doctor d's next booking that still matters.
   The booking of patient 'exceptPos' is ignored (it is his own).
   If there is no booking, the doctor's end time is returned. */
int nextBooking(int d, int exceptPos)
{
    int i, p;
    int now = getNow();
    int best = doctors[d].endTime;

    for (i = 0; i < apptCount; i++) {
        if (appts[i].active == 1 && appts[i].doctorId == doctors[d].id && appts[i].endTime > now) {
            p = findPatient(appts[i].patientId);
            if (p != -1 && p != exceptPos &&
                (patients[p].status == BOOKED || patients[p].status == WAITING)) {
                if (appts[i].startTime < best)
                    best = appts[i].startTime;
            }
        }
    }
    return best;
}


/* =====================================================================
   QUEUE FUNCTIONS  (circular queue on an array)
   level: 0 emergency, 1 urgent, 2 routine
   ===================================================================== */

int enqueue(int level, int p)
{
    if (queues[level].count == QSIZE) {
        printf("[!] Queue is full, patient cannot join.\n");
        return 0;
    }
    queues[level].items[queues[level].rear] = p;
    queues[level].rear = (queues[level].rear + 1) % QSIZE;
    queues[level].count++;
    return 1;
}

/* join at the FRONT of the queue (used for a cut visit / severe emergency) */
int enqueueFront(int level, int p)
{
    int first;
    if (queues[level].count == QSIZE) {
        printf("[!] Queue is full, patient cannot join.\n");
        return 0;
    }
    /* queues are rebuilt from arrival time when the program starts again,
       so give this patient an arrival time just before the current first one */
    if (queues[level].count > 0) {
        first = queues[level].items[queues[level].front];
        if (patients[p].arrivalTime >= patients[first].arrivalTime)
            patients[p].arrivalTime = patients[first].arrivalTime - 1;
    }
    queues[level].front = (queues[level].front - 1 + QSIZE) % QSIZE;
    queues[level].items[queues[level].front] = p;
    queues[level].count++;
    return 1;
}

int dequeue(int level)
{
    int p;
    if (queues[level].count == 0)
        return -1;
    p = queues[level].items[queues[level].front];
    queues[level].front = (queues[level].front + 1) % QSIZE;
    queues[level].count--;
    return p;
}

/* who is first in the queue, without removing him (-1 if empty) */
int peek(int level)
{
    if (queues[level].count == 0)
        return -1;
    return queues[level].items[queues[level].front];
}

/* take patient p out of a queue: take everyone out once, put back all except p */
void removeFromQueue(int level, int p)
{
    int i, x;
    int n = queues[level].count;
    for (i = 0; i < n; i++) {
        x = dequeue(level);
        if (x != p)
            enqueue(level, x);
    }
}

/* make the 3 queues again from the patients with status WAITING,
   sorted by arrival time (insertion sort) */
void rebuildQueues()
{
    int list[MAX_PATIENTS];
    int n = 0, i, j, key;

    for (i = 0; i < 3; i++) {
        queues[i].front = 0;
        queues[i].rear = 0;
        queues[i].count = 0;
    }

    for (i = 0; i < patientCount; i++) {
        if (patients[i].status == WAITING) {
            list[n] = i;
            n++;
        }
    }

    for (i = 1; i < n; i++) {
        key = list[i];
        j = i - 1;
        while (j >= 0 && patients[list[j]].arrivalTime > patients[key].arrivalTime) {
            list[j + 1] = list[j];
            j--;
        }
        list[j + 1] = key;
    }

    for (i = 0; i < n; i++)
        enqueue(patients[list[i]].urgency - 1, list[i]);
}


/* =====================================================================
   FILE FUNCTIONS
   ===================================================================== */

/* copy field number 'n' (0, 1, 2 ...) of a comma line into 'out' */
void getField(char line[], int n, char out[])
{
    int i = 0, j = 0, field = 0;

    while (line[i] != '\0' && line[i] != '\n' && line[i] != '\r') {
        if (line[i] == ',') {
            field++;
        } else if (field == n && j < 49) {
            out[j] = line[i];
            j++;
        }
        i++;
    }
    out[j] = '\0';
}

int countCommas(char line[])
{
    int i, c = 0;
    for (i = 0; line[i] != '\0'; i++) {
        if (line[i] == ',')
            c++;
    }
    return c;
}

void loadData()
{
    FILE *f;
    char line[200], text[50];
    int i;

    /* ---- patients.txt: id,name,age,phone,reason,urgency,arrivalTime,duration,status ---- */
    f = fopen("patients.txt", "r");
    if (f == NULL) {
        printf("[!] patients.txt not found, starting with no patients.\n");
    } else {
        while (fgets(line, 200, f) != NULL && patientCount < MAX_PATIENTS) {
            if (countCommas(line) != 8)
                continue;                       /* bad line: skip it */
            i = patientCount;
            getField(line, 0, text); patients[i].id = atoi(text);
            getField(line, 1, text); strncpy(patients[i].name, text, 29);   patients[i].name[29] = '\0';
            getField(line, 2, text); patients[i].age = atoi(text);
            getField(line, 3, text); strncpy(patients[i].phone, text, 14);  patients[i].phone[14] = '\0';
            getField(line, 4, text); strncpy(patients[i].reason, text, 39); patients[i].reason[39] = '\0';
            getField(line, 5, text); patients[i].urgency = atoi(text);
            getField(line, 6, text); patients[i].arrivalTime = atoi(text);
            getField(line, 7, text); patients[i].duration = atoi(text);
            getField(line, 8, text); patients[i].status = atoi(text);
            if (patients[i].id > 0 && patients[i].urgency >= 1 && patients[i].urgency <= 3)
                patientCount++;
        }
        fclose(f);
    }

    /* ---- doctors.txt: id,name,speciality,start,end,busyUntil,currentPatient ---- */
    f = fopen("doctors.txt", "r");
    if (f == NULL) {
        printf("[!] doctors.txt not found, starting with no doctors.\n");
    } else {
        while (fgets(line, 200, f) != NULL && doctorCount < MAX_DOCTORS) {
            if (countCommas(line) != 6)
                continue;
            i = doctorCount;
            getField(line, 0, text); doctors[i].id = atoi(text);
            getField(line, 1, text); strncpy(doctors[i].name, text, 29);       doctors[i].name[29] = '\0';
            getField(line, 2, text); strncpy(doctors[i].speciality, text, 19); doctors[i].speciality[19] = '\0';
            getField(line, 3, text); doctors[i].startTime = atoi(text);
            getField(line, 4, text); doctors[i].endTime = atoi(text);
            getField(line, 5, text); doctors[i].busyUntil = atoi(text);
            getField(line, 6, text); doctors[i].currentPatient = atoi(text);
            if (doctors[i].id > 0)
                doctorCount++;
        }
        fclose(f);
    }

    /* ---- appointments.txt: id,patientId,doctorId,start,end,active ---- */
    f = fopen("appointments.txt", "r");
    if (f == NULL) {
        printf("[!] appointments.txt not found, starting with no appointments.\n");
    } else {
        while (fgets(line, 200, f) != NULL && apptCount < MAX_APPTS) {
            if (countCommas(line) != 5)
                continue;
            i = apptCount;
            getField(line, 0, text); appts[i].apptId = atoi(text);
            getField(line, 1, text); appts[i].patientId = atoi(text);
            getField(line, 2, text); appts[i].doctorId = atoi(text);
            getField(line, 3, text); appts[i].startTime = atoi(text);
            getField(line, 4, text); appts[i].endTime = atoi(text);
            getField(line, 5, text); appts[i].active = atoi(text);
            if (appts[i].apptId > 0)
                apptCount++;
        }
        fclose(f);
    }
}

/* rewrite all three files (a text line cannot be changed in place) */
void saveData()
{
    FILE *f;
    int i;

    f = fopen("patients.txt", "w");
    if (f != NULL) {
        for (i = 0; i < patientCount; i++) {
            fprintf(f, "%d,%s,%d,%s,%s,%d,%d,%d,%d\n",
                    patients[i].id, patients[i].name, patients[i].age, patients[i].phone,
                    patients[i].reason, patients[i].urgency, patients[i].arrivalTime,
                    patients[i].duration, patients[i].status);
        }
        fclose(f);
    }

    f = fopen("doctors.txt", "w");
    if (f != NULL) {
        for (i = 0; i < doctorCount; i++) {
            fprintf(f, "%d,%s,%s,%d,%d,%d,%d\n",
                    doctors[i].id, doctors[i].name, doctors[i].speciality, doctors[i].startTime,
                    doctors[i].endTime, doctors[i].busyUntil, doctors[i].currentPatient);
        }
        fclose(f);
    }

    f = fopen("appointments.txt", "w");
    if (f != NULL) {
        for (i = 0; i < apptCount; i++) {
            fprintf(f, "%d,%d,%d,%d,%d,%d\n",
                    appts[i].apptId, appts[i].patientId, appts[i].doctorId,
                    appts[i].startTime, appts[i].endTime, appts[i].active);
        }
        fclose(f);
    }
}


/* =====================================================================
   SAFE INPUT
   ===================================================================== */

/* read one line from the keyboard; if input has ended, stop the program */
void readLine(char buffer[])
{
    int i;
    if (fgets(buffer, 100, stdin) == NULL) {
        saveData();
        exit(0);
    }
    for (i = 0; buffer[i] != '\0'; i++) {
        if (buffer[i] == '\n' || buffer[i] == '\r')
            buffer[i] = '\0';
    }
}

/* ask again until a whole number from min to max is typed */
int readInt(char prompt[], int min, int max)
{
    char buffer[100];
    int i, ok, value;

    while (1) {
        printf("%s", prompt);
        readLine(buffer);

        ok = 1;
        if (buffer[0] == '\0')
            ok = 0;
        for (i = 0; buffer[i] != '\0'; i++) {
            if ((buffer[i] < '0' || buffer[i] > '9') && !(i == 0 && buffer[i] == '-'))
                ok = 0;
        }
        if (ok == 1) {
            value = atoi(buffer);
            if (value >= min && value <= max)
                return value;
        }
        printf("[!] Please type a number from %d to %d.\n", min, max);
    }
}

/* ask again until some text without commas is typed (commas would break the file) */
void readText(char prompt[], char out[], int size)
{
    char buffer[100];
    int i, ok;

    while (1) {
        printf("%s", prompt);
        readLine(buffer);

        ok = 1;
        if (buffer[0] == '\0')
            ok = 0;
        for (i = 0; buffer[i] != '\0'; i++) {
            if (buffer[i] == ',')
                ok = 0;
        }
        if (ok == 1) {
            strncpy(out, buffer, size - 1);
            out[size - 1] = '\0';
            return;
        }
        printf("[!] Please type something, and do not use commas.\n");
    }
}

/* at start-up: type the time (for testing) or use the computer clock */
void setClock()
{
    int hour, minute;
    hour = readInt("Current hour (0-23, or -1 to use the computer clock): ", -1, 23);
    if (hour == -1) {
        useComputerClock = 1;
    } else {
        minute = readInt("Current minute (0-59): ", 0, 59);
        typedTime = toMinutes(hour, minute);
        startSeconds = time(NULL);
    }
}


/* =====================================================================
   PATIENT INTAKE
   ===================================================================== */

/* new id = highest id + 1 */
int newPatientId()
{
    int i, maxId = 0;
    for (i = 0; i < patientCount; i++) {
        if (patients[i].id > maxId)
            maxId = patients[i].id;
    }
    return maxId + 1;
}

int newApptId()
{
    int i, maxId = 0;
    for (i = 0; i < apptCount; i++) {
        if (appts[i].apptId > maxId)
            maxId = appts[i].apptId;
    }
    return maxId + 1;
}

/* put a new patient in the array and return his position (-1 if full).
   It does NOT put him in a queue: the caller decides that. */
int addPatient(char name[], int age, char phone[], char reason[], int urgency, int status)
{
    int p;
    if (patientCount == MAX_PATIENTS) {
        printf("[!] Patient list is full (%d).\n", MAX_PATIENTS);
        return -1;
    }
    p = patientCount;
    patients[p].id = newPatientId();
    strcpy(patients[p].name, name);
    patients[p].age = age;
    strcpy(patients[p].phone, phone);
    strcpy(patients[p].reason, reason);
    patients[p].urgency = urgency;
    patients[p].status = status;
    patients[p].duration = durationFor(urgency);      /* T3 */
    patients[p].arrivalTime = 0;
    patientCount++;
    return p;
}

/* the questions every new patient is asked; returns the age
   (arrays are changed inside the function, so name, phone, reason come back filled) */
int readPatientDetails(char name[], char phone[], char reason[])
{
    int age;
    readText("Name: ", name, 30);
    age = readInt("Age (0-120): ", 0, 120);
    readText("Phone: ", phone, 15);
    readText("Reason for visit: ", reason, 40);
    return age;
}

/* MENU 1 */
void registerWalkIn()
{
    char name[30], phone[15], reason[40];
    int age, urgency, p;

    printf("\n--- Register walk-in ---\n");
    age = readPatientDetails(name, phone, reason);
    urgency = readInt("Urgency (1 emergency, 2 urgent, 3 routine): ", 1, 3);

    if (queues[urgency - 1].count == QSIZE) {
        printf("[!] The %s queue is full.\n", urgencyNames[urgency]);
        return;
    }
    p = addPatient(name, age, phone, reason, urgency, WAITING);
    if (p == -1)
        return;

    patients[p].arrivalTime = getNow();
    enqueue(urgency - 1, p);
    printf("[OK] Patient %d %s registered as %s (%d min visit), waiting.\n",
           patients[p].id, name, urgencyNames[urgency], patients[p].duration);
}

/* MENU 8 */
void changeUrgency()
{
    int id, p, newLevel, oldLevel;

    printf("\n--- Change urgency ---\n");
    id = readInt("Patient id: ", 1, 9999);
    newLevel = readInt("New urgency (1 emergency, 2 urgent, 3 routine): ", 1, 3);

    p = findPatient(id);
    if (p == -1) {
        printf("[!] No patient with id %d.\n", id);
        return;
    }
    if (patients[p].status != WAITING) {
        printf("[!] Only a waiting patient can change urgency.\n");
        return;
    }
    oldLevel = patients[p].urgency;
    if (oldLevel == newLevel) {
        printf("[!] %s is already %s.\n", patients[p].name, urgencyNames[newLevel]);
        return;
    }
    if (queues[newLevel - 1].count == QSIZE) {
        printf("[!] The %s queue is full.\n", urgencyNames[newLevel]);
        return;
    }

    removeFromQueue(oldLevel - 1, p);
    patients[p].urgency = newLevel;
    patients[p].duration = durationFor(newLevel);    /* T3: new visit length */
    patients[p].arrivalTime = getNow();               /* joins the back of the new queue (D5) */
    enqueue(newLevel - 1, p);
    printf("[OK] %s changed from %s to %s, visit is now %d min.\n",
           patients[p].name, urgencyNames[oldLevel], urgencyNames[newLevel], patients[p].duration);
}


/* =====================================================================
   BOOKING
   ===================================================================== */

/* MENU 2 */
void bookAppointment()
{
    char name[30], phone[15], reason[40];
    int age, urgency, doctorId, hour, minute;
    int d, p, a, start, end, duration, next;

    printf("\n--- Book appointment ---\n");
    age = readPatientDetails(name, phone, reason);
    urgency = readInt("Urgency (1 emergency, 2 urgent, 3 routine): ", 1, 3);
    doctorId = readInt("Doctor id: ", 1, 999);
    hour = readInt("Start hour (0-23): ", 0, 23);
    minute = readInt("Start minute (0-59): ", 0, 59);

    d = findDoctor(doctorId);
    if (d == -1) {
        printf("[!] No doctor with id %d.\n", doctorId);
        return;
    }

    start = toMinutes(hour, minute);
    duration = durationFor(urgency);                  /* T3 */
    end = start + duration;

    if (start < getNow()) {
        printf("[!] That time has already passed.\n");
        return;
    }
    if (canFit(d, start, end) == 0) {
        next = findNextFree(d, start, duration);
        if (next == -1) {
            printf("[!] No free slot for %s today.\n", doctors[d].name);
        } else {
            printf("[!] %s is not free then. Next free time: ", doctors[d].name);
            showTime(next);
            printf(" (book again with this time)\n");
        }
        return;
    }
    if (apptCount == MAX_APPTS) {
        printf("[!] Appointment list is full.\n");
        return;
    }

    p = addPatient(name, age, phone, reason, urgency, BOOKED);
    if (p == -1)
        return;

    a = apptCount;
    appts[a].apptId = newApptId();
    appts[a].patientId = patients[p].id;
    appts[a].doctorId = doctors[d].id;
    appts[a].startTime = start;
    appts[a].endTime = end;
    appts[a].active = 1;
    apptCount++;

    printf("[OK] Appointment %d: patient %d %s with %s, ", appts[a].apptId, patients[p].id, name, doctors[d].name);
    showTime(start);
    printf(" to ");
    showTime(end);
    printf(".\n");
}

/* appointment a is missed: free the slot */
void setMissed(int a)
{
    int p = findPatient(appts[a].patientId);
    appts[a].active = 0;
    if (p != -1)
        patients[p].status = MISSED;
}

/* MENU 3 */
void checkIn()
{
    int id, p, a;

    printf("\n--- Check in ---\n");
    id = readInt("Patient id: ", 1, 9999);

    p = findPatient(id);
    if (p == -1 || patients[p].status != BOOKED) {
        printf("[!] Patient %d has no booking to check in.\n", id);
        return;
    }
    a = findAppointmentOf(id);
    if (a == -1) {
        printf("[!] Patient %d has no active appointment.\n", id);
        return;
    }
    if (getNow() > appts[a].startTime + LATE_GRACE) {
        setMissed(a);
        printf("[!] %s is more than %d min late, marked missed. The slot is free again.\n",
               patients[p].name, LATE_GRACE);
        return;
    }
    if (queues[patients[p].urgency - 1].count == QSIZE) {
        printf("[!] The queue is full.\n");
        return;
    }

    patients[p].status = WAITING;
    patients[p].arrivalTime = getNow();
    enqueue(patients[p].urgency - 1, p);
    printf("[OK] %s checked in for appointment %d, waiting.\n", patients[p].name, appts[a].apptId);
}

/* MENU 7 */
void markMissed()
{
    int id, p, a;

    printf("\n--- Mark missed ---\n");
    id = readInt("Patient id: ", 1, 9999);

    p = findPatient(id);
    if (p == -1 || patients[p].status != BOOKED) {
        printf("[!] Patient %d is not a booked patient who has not arrived.\n", id);
        return;
    }
    a = findAppointmentOf(id);
    if (a != -1)
        setMissed(a);
    else
        patients[p].status = MISSED;
    printf("[OK] %s marked missed. The slot is free again.\n", patients[p].name);
}


/* =====================================================================
   CALLING PATIENTS
   ===================================================================== */

/* the visit of doctor d is finished: that patient is now SEEN */
void closeVisit(int d)
{
    int p;
    if (doctors[d].currentPatient != -1) {
        p = findPatient(doctors[d].currentPatient);
        if (p != -1)
            patients[p].status = SEEN;
        doctors[d].currentPatient = -1;
    }
}

/* doctor d starts seeing patient p now */
void startVisit(int d, int p)
{
    int now = getNow();
    patients[p].status = IN_VISIT;
    doctors[d].currentPatient = patients[p].id;
    doctors[d].busyUntil = now + patients[p].duration;     /* T3 */

    printf("[OK] Call %s (%s, %d min) to %s, until ",
           patients[p].name, urgencyNames[patients[p].urgency], patients[p].duration, doctors[d].name);
    showTime(doctors[d].busyUntil);
    printf(".\n");

    /* only an emergency can get here and still pass a booking (D8): warn */
    if (doctors[d].busyUntil > nextBooking(d, p))
        printf("[!] Warning: this visit runs past %s's next booking.\n", doctors[d].name);
}

/* a checked-in patient whose booking with doctor d has already started (-1 if none) */
int bookedPatientDue(int d)
{
    int i, p;
    for (i = 0; i < apptCount; i++) {
        if (appts[i].active == 1 && appts[i].doctorId == doctors[d].id && appts[i].startTime <= getNow()) {
            p = findPatient(appts[i].patientId);
            if (p != -1 && patients[p].status == WAITING)
                return p;
        }
    }
    return -1;
}

/* call the next patient for doctor d. Returns his position, or -1 */
int callNextPatient(int d)
{
    int p, level, now;
    now = getNow();

    /* 1. on duty? */
    if (onDuty(d) == 0) {
        printf("[!] %s is not on duty now.\n", doctors[d].name);
        return -1;
    }
    /* 2. doctor free? */
    if (isDoctorFree(d) == 0) {
        printf("[!] %s is busy until ", doctors[d].name);
        showTime(doctors[d].busyUntil);
        printf(".\n");
        return -1;
    }
    /* 3. close the last visit */
    closeVisit(d);

    /* 4a. emergency first (may run into a booking: startVisit warns, D8) */
    p = peek(0);
    if (p != -1) {
        dequeue(0);
        startVisit(d, p);
        return p;
    }

    /* 4b. a checked-in patient whose booked time with this doctor has come */
    p = bookedPatientDue(d);
    if (p != -1) {
        removeFromQueue(patients[p].urgency - 1, p);
        startVisit(d, p);
        return p;
    }

    /* 4c + 5. urgent, then routine: only if the visit ends before the next booking */
    for (level = 1; level <= 2; level++) {
        p = peek(level);
        if (p != -1) {
            if (now + patients[p].duration <= nextBooking(d, p)) {
                dequeue(level);
                startVisit(d, p);
                return p;
            }
            printf("[!] %s (%d min) does not fit before %s's next booking at ",
                   patients[p].name, patients[p].duration, doctors[d].name);
            showTime(nextBooking(d, p));
            printf(".\n");
        }
    }

    printf("[!] No patient can be called for %s now.\n", doctors[d].name);
    return -1;
}

/* MENU 4 */
void callNextMenu()
{
    int id, d;
    printf("\n--- Call next patient ---\n");
    id = readInt("Doctor id: ", 1, 999);
    d = findDoctor(id);
    if (d == -1) {
        printf("[!] No doctor with id %d.\n", id);
        return;
    }
    callNextPatient(d);
}

/* MENU 5: a severe emergency arrives */
void severeEmergency()
{
    char name[30], phone[15], reason[40];
    int age, p, d, c;

    printf("\n--- SEVERE EMERGENCY ---\n");
    age = readPatientDetails(name, phone, reason);

    /* 1. register as emergency (45 min) */
    p = addPatient(name, age, phone, reason, 1, WAITING);
    if (p == -1)
        return;
    patients[p].arrivalTime = getNow();

    /* 2. a free doctor? call him at once, nobody is cut */
    for (d = 0; d < doctorCount; d++) {
        if (onDuty(d) == 1 && isDoctorFree(d) == 1) {
            closeVisit(d);
            startVisit(d, p);
            return;
        }
    }

    /* 3. else cut a ROUTINE visit (never urgent or emergency, D1) */
    for (d = 0; d < doctorCount; d++) {
        if (onDuty(d) == 1 && doctors[d].currentPatient != -1) {
            c = findPatient(doctors[d].currentPatient);
            if (c != -1 && patients[c].urgency == 3) {
                if (enqueueFront(2, c) == 0)        /* back to the FRONT of routine queue */
                    continue;                       /* routine queue full: try another doctor */
                patients[c].status = WAITING;
                printf("[!] Routine visit of %s cut, %s is first in the routine queue.\n",
                       patients[c].name, patients[c].name);
                startVisit(d, p);
                return;
            }
        }
    }

    /* 4. no routine visit anywhere: front of the emergency queue */
    if (enqueueFront(0, p) == 1)
        printf("[!] No doctor can be freed now. %s is FIRST in the emergency queue.\n", name);
}


/* =====================================================================
   OTHER MENU ACTIONS
   ===================================================================== */

/* MENU 6: the visit takes longer than planned */
void extendVisit()
{
    int id, extra, d, p;

    printf("\n--- Extend visit ---\n");
    id = readInt("Doctor id: ", 1, 999);
    extra = readInt("Extra minutes (1-120): ", 1, 120);

    d = findDoctor(id);
    if (d == -1) {
        printf("[!] No doctor with id %d.\n", id);
        return;
    }
    if (doctors[d].currentPatient == -1) {
        printf("[!] %s has no patient in a visit.\n", doctors[d].name);
        return;
    }
    p = findPatient(doctors[d].currentPatient);

    doctors[d].busyUntil = doctors[d].busyUntil + extra;
    if (p != -1)
        patients[p].duration = patients[p].duration + extra;

    printf("[OK] %s is now busy until ", doctors[d].name);
    showTime(doctors[d].busyUntil);
    printf(".\n");
    if (doctors[d].busyUntil > nextBooking(d, p))
        printf("[!] Warning: this passes the next booking at %s's desk.\n", doctors[d].name);
}

/* MENU 9 */
void showQueues()
{
    int level, i, p;
    char titles[3][12] = {"EMERGENCY", "URGENT", "ROUTINE"};

    printf("\n=== WAITING QUEUES (now ");
    showTime(getNow());
    printf(") ===\n");
    for (level = 0; level < 3; level++) {
        printf("%s (%d waiting):\n", titles[level], queues[level].count);
        for (i = 0; i < queues[level].count; i++) {
            p = queues[level].items[(queues[level].front + i) % QSIZE];
            printf("   %d. id %d %s, arrived ", i + 1, patients[p].id, patients[p].name);
            showTime(patients[p].arrivalTime);
            printf(", %d min visit\n", patients[p].duration);
        }
    }
    printf("=== END ===\n");
}

/* MENU 10 */
void dailyReport()
{
    int i, s, u;
    int byUrgency[4] = {0, 0, 0, 0};
    int byStatus[5] = {0, 0, 0, 0, 0};
    int minutes = 0, activeAppts = 0;
    char statusNames[5][10] = {"Waiting", "In visit", "Seen", "Missed", "Booked"};

    for (i = 0; i < patientCount; i++) {
        u = patients[i].urgency;
        s = patients[i].status;
        if (u >= 1 && u <= 3) byUrgency[u]++;
        if (s >= 0 && s <= 4) byStatus[s]++;
        if (s == SEEN || s == IN_VISIT)
            minutes = minutes + patients[i].duration;
    }
    for (i = 0; i < apptCount; i++) {
        if (appts[i].active == 1)
            activeAppts++;
    }

    printf("\n=== DAILY REPORT ===\n");
    printf("Total patients: %d\n", patientCount);
    printf("Emergency: %d   Urgent: %d   Routine: %d\n", byUrgency[1], byUrgency[2], byUrgency[3]);
    for (s = 0; s < 5; s++)
        printf("%-9s: %d\n", statusNames[s], byStatus[s]);
    printf("Total visit minutes: %d\n", minutes);
    printf("Missed appointments: %d\n", byStatus[MISSED]);
    printf("Active appointments: %d\n", activeAppts);
    printf("=== END ===\n");
}

void showMenu()
{
    printf("\n=== CLINIC MENU === (time ");
    showTime(getNow());
    printf(")\n");
    printf(" 1 Register walk-in\n");
    printf(" 2 Book appointment\n");
    printf(" 3 Check in\n");
    printf(" 4 Call next patient\n");
    printf(" 5 SEVERE EMERGENCY\n");
    printf(" 6 Extend visit\n");
    printf(" 7 Mark missed\n");
    printf(" 8 Change urgency\n");
    printf(" 9 Show queues\n");
    printf("10 Daily report\n");
    printf(" 0 Save and exit\n");
}


/* =====================================================================
   MAIN
   ===================================================================== */

int main()
{
    int choice;

    loadData();
    rebuildQueues();
    setClock();

    do {
        showMenu();
        choice = readInt("Choice: ", 0, 10);

        if (choice == 1) registerWalkIn();
        else if (choice == 2) bookAppointment();
        else if (choice == 3) checkIn();
        else if (choice == 4) callNextMenu();
        else if (choice == 5) severeEmergency();
        else if (choice == 6) extendVisit();
        else if (choice == 7) markMissed();
        else if (choice == 8) changeUrgency();
        else if (choice == 9) showQueues();
        else if (choice == 10) dailyReport();

        saveData();                 /* save after every action: nothing is lost */
    } while (choice != 0);

    printf("Data saved. Goodbye.\n");
    return 0;
}
