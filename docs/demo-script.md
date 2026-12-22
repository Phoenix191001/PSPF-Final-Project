# Demo script (about 5 minutes)

Open the site, go to **Data files**, press **Load demo data (clock 09:10)**. Say: "It is 09:10 on a normal morning."

Doctors: Dr Khan and Dr Sara 09:00-17:00, Dr Ahmed 10:00-13:00. Bookings: Bilal with Dr Khan 09:30, Ayesha with Dr Sara 09:40, Usman with Dr Ahmed 10:00. Waiting: Hamza (emergency), Sana (urgent), Ali and Zara (routine).

1. **Front desk / Patients:** show the waiting line. Order must be Hamza, Sana, Ali, Zara (urgency first, then arrival).
2. **Call next, Dr Sara:** Hamza (emergency, 45 min) is called even though Ayesha is booked at 09:40. The page shows the **warning** that it passes the booking.
3. **Call next, Dr Khan:** Sana (urgent, 30 min) does **not fit** before Bilal's 09:30 booking, so the routine patient Ali (15 min) is called. This is the booking protection.
4. **Call next, Dr Ahmed:** "not on duty" (he starts at 10:00).
5. **Book appointment** with Dr Khan at 09:30 for anyone: "not free then. Next free time: ..." (double booking prevented).
6. **Clock +60 to 10:10, Check in Usman:** he is 10 minutes late, still inside the 15 minute grace. Try Bilal: more than 15 minutes late, so he is marked missed and the slot is free.
7. **Severe emergency** (button, top right): free doctor first, else a routine visit is cut.
8. **Daily report** and **Data files**: the three txt files changed live.

Press **Reset to starting files** or **Load demo data** to run it again.
