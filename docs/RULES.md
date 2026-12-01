# Rozefield Rules: the game itself is the only source

Rozefield must behave exactly like the official OverField. "The game itself" means two things, and nothing else:

1. **The game files**: the client's data tables (`server/data/*.json`, e.g. `reward.json`, `treasurebox.json`, `dungeon.json`, `GlobalConfig`, `Gacha`, `Quest`, `area.json`, `moonstone.json`), their text tables (`string_*.json`, e.g. `StringGacha` rule texts, `StringMoonStoneText` box descriptions), the protocol (`.proto` / descriptor) and the client code dump.
2. **Official captures**: traffic recorded from the official servers (`capture_*` sessions, `.rzcap` files), decoded message by message.

Everything else (guides, videos, wikis, forum posts, player memory, AI reasoning) is **not** a source. It may only point to where to look in the game files or what to capture.

## Rules

| # | Rule |
|---|---|
| 1 | **No guessed values.** Every reward, amount, rate, count, timer and rule comes from the game files or an official capture. No estimates, no "looks about right", no averages made up from nothing. |
| 2 | **Game files first.** Look for the value in the game files before anything else. Many rewards that looked server-only are in the tables (example: every chest's contents are in `reward.json`, Build 136). |
| 3 | **Captures confirm.** A rule taken from the game files is checked against every capture that shows it (all sessions, not one). A capture shows one player after their level, gear, imprints and buffs, so a single capture alone does not set a rule; it sets the exact value only for that one case. |
| 4 | **They must agree.** If the game files and a capture disagree, the capture shows what really happened: find which table, field or condition explains it before changing anything. Never pick one and ignore the other. |
| 5 | **Guides are pointers only.** A guide or video can say "chest X gives item Y" or "this exists"; the value used must still be found in the game files or a capture. A guide that disagrees with the game files is wrong. |
| 6 | **Name the source.** Every value in `packs/*.json` and every rule in code says where it came from: the table and ID (e.g. `reward.json RewardPool 1601104`), or the capture session and message (e.g. `capture_20261129_185325 TreasureBoxOpenRsp`). Write how many captures were checked and how many matched (e.g. "49/49"). |
| 7 | **Unknown stays unknown.** When neither the game files nor a capture has the value, do not invent one: give nothing (or keep the feature acknowledged only), log a warning, list it in `docs/NOT_BUILT.md` and add the needed action to `docs/OFFICIAL_CAPTURE_CHECKLIST.md`. Tell the owner. |
| 8 | **Audit the whole class.** When one value is found wrong, check every value that works the same way (all chests, all dungeons, all banners) against the game files and every capture, not just the reported one. |
| 9 | **QOL is separate.** Anything that is not official is a QOL switch in `packs/official/systems/qol.json`, off unless the owner approves it, and documented as not official. A QOL may never replace an official value silently. |
| 10 | **Captures are re-read.** Before saying "not captured", decode and search every capture session on the PC (`H:\Backup\Tools\capture_*`, `H:\Backup\Tools\captures\*.rzcap`), not only the ones already decoded. |

## How to check a value

| Step | Do |
|---|---|
| 1 | Search the game tables for the ID or the item (reverse lookup: which table, pool or row holds it). |
| 2 | Work out the rule that links the game object to the table row (example: field hidden chest `1SSxxx` -> `RewardPool 16SSxxx`). |
| 3 | Decode every capture and list every case of it (request, response, notices). |
| 4 | Check the rule against every case; write the count (e.g. "31/31 match"). Any mismatch is explained before building. |
| 5 | Record the source in the pack / code comment and in `docs/CHANGELOG.md`. |

## Where things are

| What | Where |
|---|---|
| Game tables | `server/data/*.json` |
| Reward pools | `server/data/reward.json` (`RewardPool` -> `RewardItemPool` groups; each group pays one entry the player qualifies for) |
| Capture sessions | PC `H:\Backup\Tools\capture_*` (`capture.pcapng`, `game_only.pcap`), `H:\Backup\Tools\captures\*.rzcap` |
| Capture tools | `devtools/inspect_rzcap.py` (`.rzcap`), the gate decoder for `.pcapng` |
| Not built / unknown values | `docs/NOT_BUILT.md` |
| What to capture next | `docs/OFFICIAL_CAPTURE_CHECKLIST.md` |
