Overfield Capture — Rozefield Community Capture Tool
====================================================

Help preserve OverField before the official servers close (8 Feb 2027)!
This lightweight tool passively records anonymized gameplay packets so
Rozefield can match official rewards, layouts, and mechanics 100%.

PRIVACY & SAFETY GUARANTEE
--------------------------
- 100% read-only passive capture (NEVER modifies game files, NEVER injects DLLs).
- Zero Wireshark / Npcap / Python install needed.
- Login tokens, SDK UIDs, device IDs, client logs, personal signatures, and ALL
  chat messages are automatically stripped BEFORE anything is written to disk.

HOW TO USE (3 STEPS)
--------------------
1. Extract this zip anywhere and double-click "Overfield Capture.exe"
   (accept the Windows Administrator prompt so WinDivert can read TCP port 11001).
2. Play Official OverField as usual (works even if the game is ALREADY open!).
   Try to do any of the needed activities below:
     - Co-op games: Pop Balloons / Aerial Adventure rounds
     - Wishing Tree: claim milestones & exchange Wish Stones
     - Part-Time tasks: complete tasks, convert Moon Points -> Wish Stones
     - Field extras: pick up field coins, open a Supply Box, use Campfire, Clap
3. When done, press [S] (or [Q]) in the Overfield Capture window.
   Your anonymized file is saved to:
     captures\capture_YYYYMMDD_HHMMSS.rzcap

HOW TO CONTRIBUTE
-----------------
Upload your .rzcap file to GitHub Issues or Discussions at:
  https://github.com/Erorodata/Rozefield/issues

(Note what you did during the session, e.g. "2 rounds Pop Balloons + Wishing Tree".)
