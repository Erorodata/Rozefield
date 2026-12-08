# Rozefield Rules: the game itself decides

Rozefield must behave exactly like the official OverField.

- **The game itself = the actual game files.** The client's data tables (`server/data/*.json`, e.g. `reward.json`, `treasurebox.json`, `dungeon.json`, `GlobalConfig`, `Gacha`, `Quest`, `area.json`, `moonstone.json`), their text tables (`string_*.json`, e.g. `StringGacha` rule texts, `StringMoonStoneText` box descriptions), the protocol (`.proto` / descriptor) and the client code dump. These are the authority.
- **Captures = supporting material.** Traffic recorded from the official servers (`capture_*` sessions, `.rzcap` files). They support the game files: they confirm a rule works, show how the server applied it, and help find which table or field holds a value. A capture shows one player after their level, gear, imprints and buffs, so it never overrides the game files.
- **Not sources:** guides, videos, wikis, forum posts, player memory, AI reasoning. They may only point to where to look.

## Rules

| # | Rule |
|---|---|
| 1 | **The game files decide.** Every reward, amount, rate, count, timer and rule is taken from the game files. |
| 2 | **No guessed values.** No estimates, no "looks about right", no averages made up from nothing. |
| 3 | **Captures support.** A rule taken from the game files is checked against every capture that shows it (all sessions, not one) and the match count is written down (e.g. "49/49"). |
| 4 | **Game files win a disagreement.** If a capture differs from the game files, the capture is explained (player level, gear, imprints, buffs, events, first clear vs repeat, a wrong ID link in our code). The game files are never changed or ignored to fit a capture. |
| 5 | **When the game files hold nothing.** Only when the value is not in the game files at all may a capture fill it, marked as capture-supported (session and message named), listed in `docs/NOT_BUILT.md` as "not in game files", and replaced as soon as the game files are found to hold it. |
| 6 | **Guides are pointers only.** A guide or video can say "chest X gives item Y"; the value used must still come from the game files. A guide that disagrees with the game files is wrong. |
| 7 | **Name the source.** Every value in `packs/*.json` and every rule in code says where it came from: the table and ID (e.g. `reward.json RewardPool 1601104`), and the captures that support it with the match count. |
| 8 | **Unknown stays unknown.** When neither the game files nor a capture has the value, give nothing, log a warning, list it in `docs/NOT_BUILT.md`, add the needed action to `docs/OFFICIAL_CAPTURE_CHECKLIST.md`, and tell the owner. |
| 9 | **Audit the whole class.** When one value is found wrong, check every value that works the same way (all chests, all dungeons, all banners) against the game files. |
| 10 | **QOL is separate.** Anything not official is a QOL switch in `packs/official/systems/qol.json`, off unless the owner approves it, documented as not official, and never silently replaces a game-file value. |
| 11 | **Search everything before "not found".** Search all game tables (reverse lookup by ID and by item) and decode every capture session on the PC (`H:\Backup\Tools\capture_*`, `H:\Backup\Tools\captures\*.rzcap`) before saying a value is unknown. |
| 12 | **No AI / agent attribution on GitHub or in the repo.** Never credit Claude, Gemini, or any AI agent in commits, `Co-Authored-By:` trailers, PRs, release notes, code comments, or `.md` files. Keep all pushed history and docs strictly attribution-free to protect the game from AI backlash. |

## How to check a value

| Step | Do |
|---|---|
| 1 | Search the game tables for the ID or the item (reverse lookup: which table, pool or row holds it). |
| 2 | Work out how the game object links to the table row (example: field hidden chest `1SSxxx` -> `RewardPool 16SSxxx`). |
| 3 | Decode every capture and list every case of it as supporting material. |
| 4 | Check the game-file rule against every case; write the count. Explain any mismatch before building (rule 4). |
| 5 | Record the source in the pack / code comment and in `docs/CHANGELOG.md`. |

## Workflow (owner, 2026-12-01)

| Step | Do |
|---|---|
| 1 | **Playability first.** Check that every function works in game (the open rows of `docs/checklist.json`). Fix what is broken. |
| 2 | **While fixing**, if any capture already holds data for that mechanic, fill the data in at the same time (game files first, captures to confirm or where the game files hold nothing) and update `docs/data_sync.json`. |
| 3 | **Then capture.** When Playability is done, capture the official data still missing (`docs/OFFICIAL_CAPTURE_CHECKLIST.md`, Data Sync rows marked missing). |
| 4 | **Every new capture** is decoded and searched for all mechanics at once; every value it supports is filled in, so the data stays up to date. |

## Progress

| Number | Meaning |
|---|---|
| Playability | Every function works in game (tested), even if some data is not accurate yet. 100% = the project is usable. From `docs/checklist.json`. |
| Data Sync | Required values that come from the game files (or an official capture where the game files hold nothing), one count per value. From `docs/data_sync.json` + `devtools/data_sync.py`. Update it with every data change. |

## Where things are

| What | Where |
|---|---|
| Data standardization & audit guide (mandatory for agents) | `docs/data_management.md` (cross-checked against `H:\Backup\Tools\Table of Infomations`) |
| Game tables | `server/data/*.json` |
| Reward pools | `server/data/reward.json` (`RewardPool` -> `RewardItemPool` groups; each group pays one entry the player qualifies for) |
| Capture sessions | PC `H:\Backup\Tools\capture_*` (`capture.pcapng`, `game_only.pcap`), `H:\Backup\Tools\captures\*.rzcap` |
| Capture tools | `devtools/inspect_rzcap.py` (`.rzcap`), the gate decoder for `.pcapng` |
| Not built / unknown values | `docs/NOT_BUILT.md` |
| What to capture next | `docs/OFFICIAL_CAPTURE_CHECKLIST.md` |
