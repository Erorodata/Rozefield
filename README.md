# Rozefield progress

| | Progress | |
|---|---|---:|
| **Playability** (every function works; data may not be accurate yet) | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▱▱` | **91.67%** |
| **Data Sync** (data from the game files, or official captures where the game files hold nothing) | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▱▱▱▱▱▱▱▱▱` | **68.60%** |

At 100% Playability the project is usable; drop rates, stats and rewards reach the official values as Data Sync grows (game files first, then each new official capture). Rules: [docs/RULES.md](docs/RULES.md).

### Playability

| Area | Before (2026-11-26) | Latest (2026-11-30) | On-going (2026-12-01) | Done / Total |
|---|---:|---:|---:|---:|
| **Preservation & archive** | 93.8% | 100.0% | **100.0% (+6.2%)** | 8 / 8 |
| **Server & connection** | 91.7% | 91.7% | **91.7%** | 5 / 6 |
| **Content (Global + CN)** | 87.5% | 87.5% | **87.5%** | 3 / 4 |
| **Gameplay** | 60.2% | 87.5% | **87.5% (+27.3%)** | 33 / 44 |
| **Overall** | **83.29%** | **91.67%** | **91.67% (+8.38%)** | **13 items left** |

### Data Sync

| Data | Required | Game files | Capture only | Missing | Synced |
|---|---:|---:|---:|---:|---:|
| **Chests** | 1,801 | 436 | 18 | 1,347 | **25.2%** |
| **Rewards** | 594 | 316 | 17 | 261 | **56.1% (+18.7%)** |
| **Stats & rates** | 2,726 | 2,726 | 0 | 0 | **100.0%** |
| **Overall** | **5,121** | **3,478** | **35** | **1,608** | **68.60% (+3.47%)** |

Per data type: [docs/PROGRESS.md](docs/PROGRESS.md#data-sync).

OverField preservation: run the game on your own server after the official one closes.

## The three parts

| Part | What it is | Get it |
|---|---|---|
| **Overfield** | The game. Not shared here (it belongs to its makers): use your own copy (Steam or the OverField launcher) and point it at a server with Overfield Backup, or the game package your server owner gives you | your own install |
| **Overfield Backup** (by RozenCrimsonvale) | Save your official account before 8 Feb 2027; **Play on Rozefield** points your own game at a server (a copy, or the game itself) | [Releases](https://github.com/Erorodata/Rozefield/releases/latest): `Overfield-Backup.zip` |
| **Overfield Server** (by RozenCrimsonvale) | Host a server: control panel with a setup wizard, sharing, traffic, imports, moving to another device; Windows, Linux or a VPS | [Releases](https://github.com/Erorodata/Rozefield/releases/latest): `Overfield-Server.zip` |
| **Overfield Capture** | Privacy-first passive capture tool so players can contribute anonymized official gameplay data (`.rzcap`) to speed up preservation | [Releases](https://github.com/Erorodata/Rozefield/releases/latest): `Overfield-Capture.zip` · [Guide](docs/CONTRIBUTE_CAPTURE.md) |

| Area | Progress | |
|---|---|---:|
| Preservation & archive | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰` | **100.0%** |
| Server & connection | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▱▱` | **91.7%** |
| Content (Global + CN) | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▱▱▱▱` | **87.5%** |
| Gameplay | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▱▱▱▱` | **87.5%** |

🟩 done · 🟨 in progress (`test` / `retest` / `captured`) · 🟥 blocked · ⬛ not yet · ⬜ isolated

## Preservation & archive — 100.0%

| | Item | Status |
|---|---|---|
| 🟩 | Global client backup (playable copy) | done |
| 🟩 | CN 1.1.12 client copy (source of CN content) | done |
| 🟩 | Protocol recovered: 154 proto files, 2,308 messages, 733 message ids | done |
| 🟩 | Official traffic captures (redacted copies in repo) | done |
| 🟩 | Archived account imported and playable | done |
| 🟩 | Public snapshot of 490 other players | done |
| 🟩 | Player backup tool Overfield Backup.exe | done — approved & fixed during Rozefield build (480 read-only queries) |
| 🟩 | Import backup from the login window | done |

## Server & connection — 91.7%

| | Item | Status |
|---|---|---|
| 🟩 | Dispatch, HTTPDNS and region info | done |
| 🟩 | Login window with account picker | done |
| 🟩 | Patch delivery through the game's own updater | done |
| 🟩 | Client requests with a server handler | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰` 100.00% 303/303 |
| 🟩 | Requests seen in real play that are handled | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰` 100.00% 178/178 |
| 🟨 | Online play: friends on other PCs (LAN / internet), per-player server address, friend setup script | in progress — needs a test with a second PC |

## Content (Global + CN) — 87.5%

| | Item | Status |
|---|---|---|
| 🟩 | CN-only table rows merged into Global data | done |
| 🟩 | CN-only assets ported through the updater (1,120) | done |
| 🟩 | CN-only text translated to English | done |
| 🟨 | English UI after the CN patch | in progress — fix shipped, needs an in-game check |

## Gameplay — 87.5%

| | Item | Stage | Status |
|---|---|---|---|
| 🟩 | New account start, characters, team | `done` | done |
| 🟩 | Outfits, gear equip, weapon / armor enhance | `done` | done |
| 🟨 | Character level up, level break, star up, skill up | `test` | in progress — costs from the game tables; needs in-game check |
| 🟩 | Profile, outfit / gear presets, pets, visit a friend's garden | `done` | done — confirmed in Build 76 play-test |
| 🟩 | Shops: every shop item shows (pool item index as official), multi-item slots rotate, daily / weekly / monthly limits reset | `retest` | done — needs in-game check |
| 🟩 | Food buffs and item use | `done` | done |
| 🟩 | Channels, scenes, fields, friends' gardens | `done` | done |
| 🟩 | Chat and GM console: world and channel history kept across logins and restarts | `done` | done — confirmed in Build 76 play-test |
| 🟩 | Umbrella / badge / tool appearance | `test` | done — needs in-game check |
| 🟩 | Garden plaza: lift, presets, 500,000 limit | `done` | done — confirmed in play-test |
| 🟩 | Recruit banners and pulls | `done` | done — Build 130: each banner by its own table row and Details text; approved in game 2026-12-01 |
| 🟩 | Recruit result screen (animation, can't leave) | `done` | done — confirmed in Build 51 play-test; results carry official bonus items + quality |
| 🟩 | Quest engine: main story, story rewards, daily, delegate | `done` | done — claims fixed in Build 131; approved in game 2026-12-01 |
| 🟩 | Quest steps with an event rule | `done` | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰` 100.00% 1,265/1,265 |
| 🟩 | Main story quests cleared by an automated new account | `done` | `▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰` 100.00% 648/648 |
| 🟩 | Achievements: view archived progress | `test` | done |
| 🟨 | Achievements: earn and claim | `retest` | in progress — Build 142: character achievements count won battles (dungeon, sweep, field); Commemorative Badges no longer handed out by GM /all outfits, counts set to badges claimed; rewards open only after badges. Needs in-game check |
| 🟨 | Dye | `retest` | in progress — Build 142: pattern kept per outfit through save / discard (refresh only on a second 401 select), discard keeps the preview, guarantee counter 1-5 then guaranteed. Swatch colour not yet computed (client algorithm). Needs in-game check |
| 🟩 | Scrap (disassemble) | `test` | done |
| 🟩 | Life skills: cooking, sewing, making, handicraft, fishing | `test` | done — recipes, success chance, levels, skills, handbook rewards; needs in-game check |
| 🟩 | Gathering tools (net, axe, hammer, gloves, bottle) | `done` | done — confirmed in play-test |
| 🟩 | Dungeons (story, resource), vitality, sweep, monster drops | `done` | done — official flow from capture: final chest -> temp storage -> pickup; 38 dungeons' chest contents observed |
| 🟩 | Field treasure chests, encounters, riddles, challenges, moons | `done` | done — confirmed in Build 76 play-test |
| 🟨 | Co-op games: Pop Balloons, Aerial Adventure (solo or with players on this server) | `retest` | in progress — all 10 platform + 10 balloon layouts extracted from client bundles; official flow verified; needs in-game check |
| 🟩 | Perform (instruments, emotes) | `done` | done |
| 🟩 | Events: Pass, Gashapon, 7-day sign-in (official flow) | `done` | done — confirmed in Build 51 play-test (Event menu clean, table-driven rewards) |
| 🟩 | Wishing tree and Wish Stone exchange | `captured` | done — from the capture; Wish Stone income is estimated |
| 🟩 | Abyss: info, teams, team switch, best time | `done` | done — Builds 131: clears saved, team 2 start points; approved in game 2026-12-01 |
| 🟩 | Group emotes, dice, friend gifts (friendship points) | `done` | done — confirmed in Build 76 play-test |
| 🟩 | Energy / vitality purchases (official prices) | `test` | done — needs in-game check |
| 🟨 | Exploration (send a team out), team exploration | `test` | in progress — official 2026-11-29 capture applied (10101 -> 100x currency 109); needs in-game check |
| 🟨 | Handbook, imprint, treasure, badge, character achievement rewards | `retest` | in progress — official 2026-11-29 capture verified (badge/imprint/life/char rewards match); needs in-game check |
| 🟩 | Field extras: coins, supply box, campfire, sitting, clap, music notes | `test` | done — official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check |
| ⬜ | Digging (TreasureDigReq) | `isolated` | isolated — Global lacks digging; CN has 3 shovels (shovel.json), 0 quest/achievement usage |
| 🟩 | Redemption codes (server owner sets them in save/codes.json) | `done` | done |
| 🟨 | Boss Rush (solo), Abyss quest rewards | `test` | in progress — needs in-game check |
| 🟩 | Pet release | `done` | done — tested & verified |
| 🟩 | Gift-bag bulk open, lock gear | `test` | done — needs in-game check |
| ⬜ | Gomoku vs AI reward | `isolated` | isolated — Cannot access Event |
| 🟨 | Multiplayer: other players in the same scene, movement, emotes, group emotes, chat (nearby, world, private), sitting | `test` | in progress — tested with 2 local clients; needs in-game check |
| 🟨 | Part-time tasks, Moon Points to Wish Stones (official step prices), co-op ticket refill (6 a day) | `retest` | in progress — Build 142: board kept at DayFiveQuestMaxNum (5) open tasks; a failed claim in Build <=130 left boards one short for good. Needs in-game check |
| ⬜ | Online Gomoku (2 players) | `isolated` | isolated — Cannot access Event |
| 🟨 | Photo wall (upload, browse, like, favourite, delete) | `retest` | in progress — pictures served back to the game (full and thumbnail); needs in-game check |
| 🟨 | Rankings: Abyss, Boss Rush (everyone on this server) | `test` | in progress |
| ⬜ | Restaurant mini-game (buy, merge, sell, serve, quests) | `isolated` | isolated — Cannot access Event |
| 🟩 | Field gear drops follow world level (official WL 0-5 gold & Epic+ scaling) | `done` | done — official WL 0-5 gold (+0% to +125%) & Epic+ (+0% to +80%) scaling in packs/official/systems/world.json |
| 🟩 | Overfield Backup: background start, follows a Steam restart, log file | `done` | done — approved & fixed during Rozefield build |
| 🟩 | World unlock: Behaim Reverse (Scene 4)  [Scene 6 dev-incomplete, isolated] | `test` | done — ShowPara1 + quest 9001 unlocked in base server & plugin; needs in-game check |

**Quest steps with a rule:** 1,265 / 1,265 (`▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰▰` 100.0%)

![Rozefield progress chart](docs/progress.png)

_Updated 2026-12-01 by `py devtools/progress.py` from [docs/checklist.json](docs/checklist.json)._

## About

Rozefield preserves OverField: the archived client and a private server that runs it after the official shutdown.

- [Rules: the game files decide, captures support](docs/RULES.md)
- [Archive notes: client build, endpoints, protocol, captures](docs/ARCHIVE.md)
- [Server: setup, login window, backup / import, GM commands](server/README.md)
- [Host your own server](docs/HOSTING.md)
- [Contribute gameplay captures (`Overfield Capture`)](docs/CONTRIBUTE_CAPTURE.md)
- [Checklist (plain)](docs/PROGRESS.md)

## Disclaimer

- **AI tools are used in this project.** They speed up development for a single, inexperienced developer. The repository is open so anyone can inspect it for flaws and errors made during development.
- **Why rely on AI (couldn't a human fix it)?** It is a race against time. The game's developer gave a 2-month notice, with no guarantee: the server closes on the given date or possibly earlier.
- **Humans can still fix it, and that is the developer's right.** The game has died twice: killed by its first publisher, then no longer supportable by its own developer. Humans can fix it, but it takes a while, and a 2-month window is a kill zone: the end could come tomorrow. Fixing bugs in the official game takes time; building a private server (with zero bugs) is another thing entirely.
- **Is anyone else working on the same thing?** Yes, around 5 to 7 projects, as teams or individuals. Why not contribute to one of them? I don't understand, speak or read Chinese. Each project also has a different goal for preservation (archive, playability, single player, and so on).
- **Rozefield's directions.** Two are planned:
  - *Preserve the game as it is:* everything accessible as in the official game (paid products stay locked).
  - *Modified and reworked:* a new gameplay experience without monetary systems such as gacha or top-ups, so players return not only for nostalgia but feel at home, and can reach what they missed under the original monetary system.
- **Found a security issue?** Open an issue so it can be inspected.
- **Contributions are welcome.**

## New features & QOL added (Gameplay)

| Area | Feature / QOL | What it does |
|---|---|---|
| **Social** | No friend limit | Friend list cap removed on Rozefield. |
| **Content** | Global + CN merged & translated | CN-only tables, 1,120 CN assets, and English translations available in-game. |
| **Plaza** | 500,000 decor limit | Expanded garden plaza decoration limit to 500,000. |
| **Field Drops** | Direct-to-bag monster material drops | Field monster material drops go straight into your normal bag instead of waiting in temporary storage. |
| **Outfits & Dye** | Protected original dye slot (Slot 0) | Every outfit keeps Slot 0 for its original colors (selectable anytime, cannot be dyed over) with Slot 1 unlocked by default for custom dyeing. |
| **Co-op** | Minimum players reduced (3 → 2) | Pop Balloons and Aerial Adventure can start with 2 players instead of 3. |
| **Shops** | All Fishing Rods on Chang's Store | All 10 Fishing Rods moved from Sherry to Chang's Lifestyle Store with official currencies (unpriced rods in Feline Tokens to encourage co-op). |
| **New Players** | First recruit brings Shiika | While a new account has fewer than 2 Salvagers, its first recruit brings Shiika (`102001`): Recruit unlocks at prologue quest 100013 (`GlobalConfig Gacha_QuestUnlock`), where Shiika introduces herself; the official pull result was not recorded. Switch: `qol.json` `first_recruit_salvager` (on). |
| **Dungeons** | Multiplier works for Quick Raid | The stage multiplier (`x1`–`x3`) now applies to **Quick Raid** (`DungeonSweepReq`) in addition to manual Start, and all 152 Resource Dungeon stages scale accurately per stage tier. |
| **Plaza** | Fixed Seasonal Plaza Channels (Seasonal > Theme World) | Public Channel 1 stays clean default; Channels 2–12 host fixed themes ordered **Seasonal first** (`Ch 2`: Sakura · `Ch 3`: Summer Beach · `Ch 4`: Apple Camping · `Ch 5`: Autumn · `Ch 6`: Christmas · `Ch 7`: New Year · `Ch 12`: Halloween) followed by **Theme Worlds** (`Ch 8`: Cake World · `Ch 9`: Hot Pot · `Ch 10`: Campus Band · `Ch 11`: Mushroom). |
