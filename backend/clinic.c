/*
   P01 Hospital Appointment & Emergency Queue Manager   (Twist T3)
   Saad Azfar (027), Syed Mohsin Raza (023)

   Times are minutes since midnight (9:30 = 570).
   urgency: 1 emergency (45 min), 2 urgent (30 min), 3 routine (15 min)
   status : 0 waiting, 1 in visit, 2 seen, 3 missed, 4 booked
   Waiting line: every patient with status 0. The next one to be called is the
            lowest urgency number first (emergency, urgent, routine), and inside the
            same urgency the earliest arrivalTime (first come, first served).
   Sizes  : 100 patients, 5 doctors, 100 appointments
*/

#include <stdio.h>    /* printf, fopen, fgets, fprintf, sscanf */
#include <stdlib.h>   /* atoi, exit */
#include <string.h>   /* strcpy */
#include <time.h>     /* time, localtime: the computer clock */

struct Patient {
    int id, age, urgency, status;
    char name[30], phone[15], reason[40];
    int arrivalTime, duration;
};

struct Doctor {
    int id;
    char name[30], speciality[20];
    int startTime, endTime, busyUntil, currentPatient;
};

struct Appointment {
    int apptId, patientId, doctorId, startTime, endTime, active;
};

struct Patient patients[100];
struct Doctor doctors[5];
struct Appointment appts[100];
int patientCount = 0, doctorCount = 0, apptCount = 0;

char urgencyNames[4][12] = {"", "emergency", "urgent", "routine"};
int useComputerClock = 0, typedTime = 0;
time_t startSeconds;


/* ===================== TIME ===================== */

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
    return typedTime + (int)(time(NULL) - startSeconds) / 60;
}

/* T3: visit length depends on the urgency */
int durationFor(int urgency)
{
    if (urgency == 1) return 45;
    if (urgency == 2) return 30;
    return 15;
}

int onDuty(int d)
{
    return getNow() >= doctors[d].startTime && getNow() < doctors[d].endTime;
}

int isDoctorFree(int d)
{
    return doctors[d].busyUntil <= getNow();
}


/* ===================== FIND ===================== */

int findPatient(int id)
{
    int i;
    for (i = 0; i < patientCount; i++)
        if (patients[i].id == id)
            return i;
    return -1;
}

int findDoctor(int id)
{
    int i;
    for (i = 0; i < doctorCount; i++)
        if (doctors[i].id == id)
            return i;
    return -1;
}

/* the active booking of a patient who has not arrived yet (status 4), or -1 */
int findBooking(int patientId)
{
    int i, p = findPatient(patientId);
    if (p == -1 || patients[p].status != 4)
        return -1;
    for (i = 0; i < apptCount; i++)
        if (appts[i].active == 1 && appts[i].patientId == patientId)
            return i;
    return -1;
}

/* prints a message and gives 1 when the doctor was not found */
int noDoctor(int d)
{
    if (d == -1)
        printf("[!] No doctor with that id.\n");
    return d == -1;
}

/* start of doctor d's next booking that still matters (patient 'except' is ignored,
   it is his own booking). With no booking it returns the doctor's end time. */
int nextBooking(int d, int except)
{
    int i, p, best = doctors[d].endTime;
    for (i = 0; i < apptCount; i++) {
        if (appts[i].active == 1 && appts[i].doctorId == doctors[d].id && appts[i].endTime > getNow()) {
            p = findPatient(appts[i].patientId);
            if (p != -1 && p != except && (patients[p].status == 4 || patients[p].status == 0))
                if (appts[i].startTime < best)
                    best = appts[i].startTime;
        }
    }
    return best;
}


/* ===================== BOOKING RULES ===================== */

/* can doctor d take a visit from start to end?
   no if outside his hours, or if it overlaps a booking: start1 < end2 AND start2 < end1 */
int canFit(int d, int start, int end)
{
    int i;
    if (start < doctors[d].startTime || end > doctors[d].endTime)
        return 0;
    for (i = 0; i < apptCount; i++)
        if (appts[i].active == 1 && appts[i].doctorId == doctors[d].id)
            if (start < appts[i].endTime && appts[i].startTime < end)
                return 0;
    return 1;
}

/* first time from 'from', trying every 5 minutes, where the visit fits (-1 = none) */
int findNextFree(int d, int from, int duration)
{
    int t;
    for (t = from; t + duration <= doctors[d].endTime; t = t + 5)
        if (canFit(d, t, t + duration) == 1)
            return t;
    return -1;
}


/* ===================== WAITING LINE ===================== */

/* does patient a come before patient b? earlier arrival first; same arrival: earlier position */
int before(int a, int b)
{
    return patients[a].arrivalTime < patients[b].arrivalTime ||
           (patients[a].arrivalTime == patients[b].arrivalTime && a < b);
}

/* the next waiting patient of this urgency AFTER patient 'prev' (prev = -1: the first one).
   Returns -1 if there is nobody. */
int nextWaiting(int urgency, int prev)
{
    int i, best = -1;
    for (i = 0; i < patientCount; i++) {
        if (patients[i].status != 0 || patients[i].urgency != urgency || i == prev)
            continue;
        if (prev != -1 && before(i, prev))
            continue;
        if (best == -1 || before(i, best))
            best = i;
    }
    return best;
}

/* put waiting patient p at the front of his urgency: arrive one minute before the first one */
void moveToFront(int p)
{
    int first = nextWaiting(patients[p].urgency, -1);
    if (first != -1 && first != p && before(p, first) == 0)
        patients[p].arrivalTime = patients[first].arrivalTime - 1;
}


/* ===================== FILES ===================== */

/* each line is read with sscanf: numbers with %d, text up to the next comma with %[^,]
   sscanf returns how many fields it read; a bad line gives a smaller number and is skipped */
void loadData()
{
    FILE *f;
    char line[200];
    int i;

    f = fopen("patients.txt", "r");
    if (f == NULL)
        printf("[!] patients.txt not found, starting with no patients.\n");
    while (f != NULL && patientCount < 100 && fgets(line, 200, f) != NULL) {
        i = patientCount;
        if (sscanf(line, "%d,%29[^,],%d,%14[^,],%39[^,],%d,%d,%d,%d",
                   &patients[i].id, patients[i].name, &patients[i].age, patients[i].phone,
                   patients[i].reason, &patients[i].urgency, &patients[i].arrivalTime,
                   &patients[i].duration, &patients[i].status) == 9
            && patients[i].urgency >= 1 && patients[i].urgency <= 3)
            patientCount++;
    }
    if (f != NULL)
        fclose(f);

    f = fopen("doctors.txt", "r");
    if (f == NULL)
        printf("[!] doctors.txt not found, starting with no doctors.\n");
    while (f != NULL && doctorCount < 5 && fgets(line, 200, f) != NULL) {
        i = doctorCount;
        if (sscanf(line, "%d,%29[^,],%19[^,],%d,%d,%d,%d",
                   &doctors[i].id, doctors[i].name, doctors[i].speciality, &doctors[i].startTime,
                   &doctors[i].endTime, &doctors[i].busyUntil, &doctors[i].currentPatient) == 7)
            doctorCount++;
    }
    if (f != NULL)
        fclose(f);

    f = fopen("appointments.txt", "r");
    if (f == NULL)
        printf("[!] appointments.txt not found, starting with no appointments.\n");
    while (f != NULL && apptCount < 100 && fgets(line, 200, f) != NULL) {
        i = apptCount;
        if (sscanf(line, "%d,%d,%d,%d,%d,%d", &appts[i].apptId, &appts[i].patientId,
                   &appts[i].doctorId, &appts[i].startTime, &appts[i].endTime, &appts[i].active) == 6)
            apptCount++;
    }
    if (f != NULL)
        fclose(f);
}

/* a text line cannot be changed in place, so every file is written again */
void saveData()
{
    FILE *f;
    int i;

    f = fopen("patients.txt", "w");
    for (i = 0; f != NULL && i < patientCount; i++)
        fprintf(f, "%d,%s,%d,%s,%s,%d,%d,%d,%d\n", patients[i].id, patients[i].name, patients[i].age,
                patients[i].phone, patients[i].reason, patients[i].urgency, patients[i].arrivalTime,
                patients[i].duration, patients[i].status);
    if (f != NULL)
        fclose(f);

    f = fopen("doctors.txt", "w");
    for (i = 0; f != NULL && i < doctorCount; i++)
        fprintf(f, "%d,%s,%s,%d,%d,%d,%d\n", doctors[i].id, doctors[i].name, doctors[i].speciality,
                doctors[i].startTime, doctors[i].endTime, doctors[i].busyUntil, doctors[i].currentPatient);
    if (f != NULL)
        fclose(f);

    f = fopen("appointments.txt", "w");
    for (i = 0; f != NULL && i < apptCount; i++)
        fprintf(f, "%d,%d,%d,%d,%d,%d\n", appts[i].apptId, appts[i].patientId, appts[i].doctorId,
                appts[i].startTime, appts[i].endTime, appts[i].active);
    if (f != NULL)
        fclose(f);
}


/* ===================== SAFE INPUT ===================== */

/* read one line; if the input has ended, save and stop */
void readLine(char buffer[])
{
    int i;
    if (fgets(buffer, 100, stdin) == NULL) {
        saveData();
        exit(0);
    }
    for (i = 0; buffer[i] != '\0'; i++)
        if (buffer[i] == '\n' || buffer[i] == '\r')
            buffer[i] = '\0';
}

/* ask again until a whole number from min to max is typed */
int readInt(char prompt[], int min, int max)
{
    char buffer[100];
    int i, ok;
    while (1) {
        printf("%s", prompt);
        readLine(buffer);
        ok = (buffer[0] != '\0');
        for (i = 0; buffer[i] != '\0'; i++)
            if ((buffer[i] < '0' || buffer[i] > '9') && !(i == 0 && buffer[i] == '-'))
                ok = 0;
        if (ok == 1 && atoi(buffer) >= min && atoi(buffer) <= max)
            return atoi(buffer);
        printf("[!] Please type a number from %d to %d.\n", min, max);
    }
}

/* ask again until some text without commas is typed (a comma would break the file) */
void readText(char prompt[], char out[], int size)
{
    char buffer[100];
    int i, ok;
    while (1) {
        printf("%s", prompt);
        readLine(buffer);
        ok = (buffer[0] != '\0');
        for (i = 0; buffer[i] != '\0'; i++)
            if (buffer[i] == ',')
                ok = 0;
        if (ok == 1) {
            buffer[size - 1] = '\0';
            strcpy(out, buffer);
            return;
        }
        printf("[!] Please type something, and do not use commas.\n");
    }
}

/* the time: typed (for testing) or the computer clock */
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


/* ===================== PATIENTS ===================== */

/* new id = highest id + 1 (isAppointment 0: patients, 1: appointments) */
int newId(int isAppointment)
{
    int i, maxId = 0;
    for (i = 0; i < patientCount && isAppointment == 0; i++)
        if (patients[i].id > maxId)
            maxId = patients[i].id;
    for (i = 0; i < apptCount && isAppointment == 1; i++)
        if (appts[i].apptId > maxId)
            maxId = appts[i].apptId;
    return maxId + 1;
}

/* the questions every new patient is asked; the age comes back through the pointer
   (pass by reference), name, phone and reason come back in their arrays */
void readPatientDetails(char name[], int *age, char phone[], char reason[])
{
    readText("Name: ", name, 30);
    *age = readInt("Age (0-120): ", 0, 120);
    readText("Phone: ", phone, 15);
    readText("Reason for visit: ", reason, 40);
}

/* put a new patient in the array and return his position (-1 if full) */
int addPatient(char name[], int age, char phone[], char reason[], int urgency, int status)
{
    int p = patientCount;
    if (patientCount == 100) {
        printf("[!] Patient list is full (100).\n");
        return -1;
    }
    patients[p].id = newId(0);
    strcpy(patients[p].name, name);
    patients[p].age = age;
    strcpy(patients[p].phone, phone);
    strcpy(patients[p].reason, reason);
    patients[p].urgency = urgency;
    patients[p].status = status;
    patients[p].duration = durationFor(urgency);          /* T3 */
    patients[p].arrivalTime = 0;
    patientCount++;
    return p;
}

/* MENU 1 */
void registerWalkIn()
{
    char name[30], phone[15], reason[40];
    int age, urgency, p;

    printf("\n--- Register walk-in ---\n");
    readPatientDetails(name, &age, phone, reason);
    urgency = readInt("Urgency (1 emergency, 2 urgent, 3 routine): ", 1, 3);
    p = addPatient(name, age, phone, reason, urgency, 0);
    if (p == -1)
        return;
    patients[p].arrivalTime = getNow();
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
    if (p == -1)
        printf("[!] No patient with id %d.\n", id);
    else if (patients[p].status != 0)
        printf("[!] Only a waiting patient can change urgency.\n");
    else if (patients[p].urgency == newLevel)
        printf("[!] %s is already %s.\n", patients[p].name, urgencyNames[newLevel]);
    else {
        oldLevel = patients[p].urgency;
        patients[p].urgency = newLevel;
        patients[p].duration = durationFor(newLevel);     /* T3 */
        patients[p].arrivalTime = getNow();               /* back of the new line */
        printf("[OK] %s changed from %s to %s, visit is now %d min.\n",
               patients[p].name, urgencyNames[oldLevel], urgencyNames[newLevel], patients[p].duration);
    }
}


/* ===================== APPOINTMENTS ===================== */

/* MENU 2 */
void bookAppointment()
{
    char name[30], phone[15], reason[40];
    int age, urgency, d, p, a, hour, minute, start, end, next;

    printf("\n--- Book appointment ---\n");
    readPatientDetails(name, &age, phone, reason);
    urgency = readInt("Urgency (1 emergency, 2 urgent, 3 routine): ", 1, 3);
    d = findDoctor(readInt("Doctor id: ", 1, 999));
    hour = readInt("Start hour (0-23): ", 0, 23);
    minute = readInt("Start minute (0-59): ", 0, 59);
    start = toMinutes(hour, minute);
    end = start + durationFor(urgency);                   /* T3 */

    if (noDoctor(d) == 1)
        return;
    if (canFit(d, start, end) == 0) {
        next = findNextFree(d, start, durationFor(urgency));
        if (next == -1) {
            printf("[!] No free slot for %s today.\n", doctors[d].name);
        } else {
            printf("[!] %s is not free then. Next free time: ", doctors[d].name);
            showTime(next);
            printf(" (book again with this time)\n");
        }
        return;
    }
    if (apptCount == 100) {
        printf("[!] Appointment list is full.\n");
        return;
    }
    p = addPatient(name, age, phone, reason, urgency, 4);
    if (p == -1)
        return;

    a = apptCount;
    appts[a].apptId = newId(1);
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

/* appointment a is missed: the slot is free again */
void setMissed(int a)
{
    appts[a].active = 0;
    patients[findPatient(appts[a].patientId)].status = 3;
}

/* MENU 3 */
void checkIn()
{
    int id, p, a;

    printf("\n--- Check in ---\n");
    id = readInt("Patient id: ", 1, 9999);
    a = findBooking(id);
    if (a == -1) {
        printf("[!] Patient %d has no booking to check in.\n", id);
        return;
    }
    p = findPatient(id);
    if (getNow() > appts[a].startTime + 15) {             /* more than 15 minutes late */
        setMissed(a);
        printf("[!] %s is more than 15 min late, marked missed. The slot is free again.\n", patients[p].name);
        return;
    }
    patients[p].status = 0;
    patients[p].arrivalTime = getNow();
    printf("[OK] %s checked in for appointment %d, waiting.\n", patients[p].name, appts[a].apptId);
}

/* MENU 7 */
void markMissed()
{
    int id, a;

    printf("\n--- Mark missed ---\n");
    id = readInt("Patient id: ", 1, 9999);
    a = findBooking(id);
    if (a == -1) {
        printf("[!] Patient %d is not a booked patient who has not arrived.\n", id);
        return;
    }
    setMissed(a);
    printf("[OK] %s marked missed. The slot is free again.\n", patients[findPatient(id)].name);
}


/* ===================== CALLING PATIENTS ===================== */

/* doctor d starts the visit of patient p now */
void startVisit(int d, int p)
{
    patients[p].status = 1;
    doctors[d].currentPatient = patients[p].id;
    doctors[d].busyUntil = getNow() + patients[p].duration;       /* T3 */
    printf("[OK] Call %s (%s, %d min) to %s, until ", patients[p].name,
           urgencyNames[patients[p].urgency], patients[p].duration, doctors[d].name);
    showTime(doctors[d].busyUntil);
    printf(".\n");
    /* only an emergency can get here and still pass a booking */
    if (doctors[d].busyUntil > nextBooking(d, p))
        printf("[!] Warning: this visit runs past %s's next booking.\n", doctors[d].name);
}

/* the last visit of doctor d is finished */
void closeVisit(int d)
{
    int p = findPatient(doctors[d].currentPatient);
    if (p != -1)
        patients[p].status = 2;
    doctors[d].currentPatient = -1;
}

/* call the next patient for doctor d: his position, or -1 */
int callNextPatient(int d)
{
    int p, level;

    if (onDuty(d) == 0) {
        printf("[!] %s is not on duty now.\n", doctors[d].name);
        return -1;
    }
    if (isDoctorFree(d) == 0) {
        printf("[!] %s is busy until ", doctors[d].name);
        showTime(doctors[d].busyUntil);
        printf(".\n");
        return -1;
    }
    closeVisit(d);

    for (level = 1; level <= 3; level++) {        /* emergency, then urgent, then routine */
        p = nextWaiting(level, -1);
        if (p == -1)
            continue;
        /* an emergency is called even past a booking; the others must end before the next booking */
        if (level == 1 || getNow() + patients[p].duration <= nextBooking(d, p)) {
            startVisit(d, p);
            return p;
        }
        printf("[!] %s (%d min) does not fit before %s's next booking at ",
               patients[p].name, patients[p].duration, doctors[d].name);
        showTime(nextBooking(d, p));
        printf(".\n");
    }
    printf("[!] No patient can be called for %s now.\n", doctors[d].name);
    return -1;
}

/* MENU 4 */
void callNextMenu()
{
    int d;
    printf("\n--- Call next patient ---\n");
    d = findDoctor(readInt("Doctor id: ", 1, 999));
    if (noDoctor(d) == 0)
        callNextPatient(d);
}

/* MENU 5 */
void severeEmergency()
{
    char name[30], phone[15], reason[40];
    int age, p, d, c;

    printf("\n--- SEVERE EMERGENCY ---\n");
    readPatientDetails(name, &age, phone, reason);
    p = addPatient(name, age, phone, reason, 1, 0);       /* registered as emergency, 45 min */
    if (p == -1)
        return;
    patients[p].arrivalTime = getNow();

    for (d = 0; d < doctorCount; d++) {                   /* 1. a free doctor: call him, nobody is cut */
        if (onDuty(d) == 1 && isDoctorFree(d) == 1) {
            closeVisit(d);
            startVisit(d, p);
            return;
        }
    }
    for (d = 0; d < doctorCount; d++) {                   /* 2. cut a ROUTINE visit only */
        c = findPatient(doctors[d].currentPatient);
        if (onDuty(d) == 1 && c != -1 && patients[c].urgency == 3) {
            patients[c].status = 0;
            moveToFront(c);                               /* front of the routine line */
            printf("[!] Routine visit of %s cut, %s is first in the routine queue.\n", patients[c].name, patients[c].name);
            startVisit(d, p);
            return;
        }
    }
    moveToFront(p);                                       /* 3. front of the emergency line */
    printf("[!] No doctor can be freed now. %s is FIRST in the emergency queue.\n", name);
}

/* MENU 6 */
void extendVisit()
{
    int d, extra, p;

    printf("\n--- Extend visit ---\n");
    d = findDoctor(readInt("Doctor id: ", 1, 999));
    extra = readInt("Extra minutes (1-120): ", 1, 120);
    if (noDoctor(d) == 1)
        return;
    p = findPatient(doctors[d].currentPatient);
    if (p == -1 || patients[p].status != 1) {
        printf("[!] %s has no patient in a visit.\n", doctors[d].name);
        return;
    }
    doctors[d].busyUntil = doctors[d].busyUntil + extra;
    patients[p].duration = patients[p].duration + extra;
    printf("[OK] %s is now busy until ", doctors[d].name);
    showTime(doctors[d].busyUntil);
    printf(".\n");
    if (doctors[d].busyUntil > nextBooking(d, p))
        printf("[!] Warning: this passes the next booking at %s's desk.\n", doctors[d].name);
}


/* ===================== SHOW ===================== */

/* MENU 9 */
void showQueues()
{
    int level, n, p;
    char titles[4][12] = {"", "EMERGENCY", "URGENT", "ROUTINE"};

    printf("\n=== WAITING QUEUES (now ");
    showTime(getNow());
    printf(") ===\n");
    for (level = 1; level <= 3; level++) {
        n = 0;
        for (p = nextWaiting(level, -1); p != -1; p = nextWaiting(level, p))
            n++;
        printf("%s (%d waiting):\n", titles[level], n);
        n = 0;
        for (p = nextWaiting(level, -1); p != -1; p = nextWaiting(level, p)) {
            n++;
            printf("   %d. id %d %s, arrived ", n, patients[p].id, patients[p].name);
            showTime(patients[p].arrivalTime);
            printf(", %d min visit\n", patients[p].duration);
        }
    }
    printf("=== END ===\n");
}

/* MENU 10 */
void dailyReport()
{
    int i, s, byUrgency[4] = {0, 0, 0, 0}, byStatus[5] = {0, 0, 0, 0, 0}, minutes = 0, active = 0;
    char statusNames[5][10] = {"Waiting", "In visit", "Seen", "Missed", "Booked"};

    for (i = 0; i < patientCount; i++) {
        byUrgency[patients[i].urgency]++;
        byStatus[patients[i].status]++;
        if (patients[i].status == 1 || patients[i].status == 2)
            minutes = minutes + patients[i].duration;
    }
    for (i = 0; i < apptCount; i++)
        active = active + appts[i].active;

    printf("\n=== DAILY REPORT ===\n");
    printf("Total patients: %d\n", patientCount);
    printf("Emergency: %d   Urgent: %d   Routine: %d\n", byUrgency[1], byUrgency[2], byUrgency[3]);
    for (s = 0; s < 5; s++)
        printf("%-9s: %d\n", statusNames[s], byStatus[s]);
    printf("Total visit minutes: %d\n", minutes);
    printf("Missed appointments: %d\n", byStatus[3]);
    printf("Active appointments: %d\n", active);
    printf("=== END ===\n");
}

void showMenu()
{
    printf("\n=== CLINIC MENU === (time ");
    showTime(getNow());
    printf(")\n");
    printf(" 1 Register walk-in\n 2 Book appointment\n 3 Check in\n 4 Call next patient\n");
    printf(" 5 SEVERE EMERGENCY\n 6 Extend visit\n 7 Mark missed\n 8 Change urgency\n");
    printf(" 9 Show queues\n10 Daily report\n 0 Save and exit\n");
}


/* ===================== MAIN ===================== */

int main()
{
    int choice;

    loadData();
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
        saveData();                       /* after every action, so nothing is lost */
    } while (choice != 0);

    printf("Data saved. Goodbye.\n");
    return 0;
}
