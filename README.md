# Hospital Appointment & Emergency Queue Manager (P01, Twist T3)

PSPF semester project · Saad Azfar (027) · Syed Mohsin Raza (023)

- **Back end:** `backend/clinic.c` — one C program (structs, arrays, circular queues, text files).
- **Data:** `patients.txt`, `doctors.txt`, `appointments.txt` (saved on your own computer in `backend/data/`).
- **Front end:** React page (`src/`). It runs the C program for every action and shows what C printed.
- **Explanation for the viva:** [GUIDE.md](GUIDE.md)

## Run it on your computer

You need **gcc** (MinGW / Code::Blocks / Dev-C++ on Windows) and **Node.js**.

```bash
npm install
```
```bash
npm run build:c
```
(On Windows: `gcc backend/clinic.c -o backend/clinic.exe`)
```bash
npm run build
```
```bash
npm start
```
Open http://localhost:3000. Use the **test clock** at the top to set the clinic time (e.g. 09:00).

**Demo data:** in the Data files tab, **Load demo data (clock 09:10)** fills the 3 files with a ready morning (files in `backend/demo/`, script in `docs/demo-script.md`).

**Live txt files:** the page re-reads `patients.txt`, `doctors.txt` and `appointments.txt` every 2 seconds (the `watch` request only reads the files, it does not start the C program). If you change a file by hand, or use the C program in a console on the same folder (`backend/data`), the page updates by itself.

## Run only the console version (Tier 0 menu)

```bash
mkdir -p backend/data && cp backend/starter/*.txt backend/data/ && cd backend/data && ../clinic
```
Type the hour and minute, then use the menu.

## Files

| Path | What |
|---|---|
| `backend/clinic.c` | all the logic (the part we explain) |
| `backend/starter/` | starting files: 3 doctors, no patients |
| `backend/data/` | the live data files (created on first run) |
| `lib/clinicRunner.js` | types the page's answers into the C menu and reads the files back |
| `server.js` | local web server · `api/clinic.js` same thing on Vercel |
| `src/App.jsx` | the web page |

On Vercel the server can only write to `/tmp`, which is wiped when the server sleeps, so online data resets from time to time. For the demo, run it locally: the `.txt` files then stay on your disk.
