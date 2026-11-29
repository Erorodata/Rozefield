# Rozefield progress: 88.26%

![progress](progress.png)

| Area | Before (2026-11-26) | Now (2026-11-29) | Done / Total |
|---|---:|---:|---:|
| **Preservation & archive** | 93.8% | **100.0% (+6.2%)** | 8 / 8 |
| **Server & connection** | 91.7% | **91.7%** | 5 / 6 |
| **Content (Global + CN)** | 87.5% | **87.5%** | 3 / 4 |
| **Gameplay** | 60.2% | **73.9% (+13.7%)** | 21 / 44 |
| **Overall** | **83.29%** | **88.26% (+4.97%)** | **25 items left** |

_OverField preservation: run the game on your own server after the official one closes. Updated 2026-11-29; regenerate with `py devtools/progress.py`._

## Preservation & archive (100.0%)

- [x] Global client backup (playable copy)
- [x] CN 1.1.12 client copy (source of CN content)
- [x] Protocol recovered: 154 proto files, 2,308 messages, 733 message ids
- [x] Official traffic captures (redacted copies in repo)
- [x] Archived account imported and playable
- [x] Public snapshot of 490 other players
- [x] Player backup tool Overfield Backup.exe: approved & fixed during Rozefield build (480 read-only queries)
- [x] Import backup from the login window

## Server & connection (91.7%)

- [x] Dispatch, HTTPDNS and region info
- [x] Login window with account picker
- [x] Patch delivery through the game's own updater
- [x] Client requests with a server handler (100.00% 303/303)
- [x] Requests seen in real play that are handled (100.00% 171/171)
- [~] Online play: friends on other PCs (LAN / internet), per-player server address, friend setup script: needs a test with a second PC

## Content (Global + CN) (87.5%)

- [x] CN-only table rows merged into Global data
- [x] CN-only assets ported through the updater (1,120)
- [x] CN-only text translated to English
- [~] English UI after the CN patch: fix shipped, needs an in-game check

## Gameplay (73.9%)

- [x] New account start, characters, team
- [x] Outfits, gear equip, weapon / armor enhance
- [~] Character level up, level break, star up, skill up [`test`]: costs from the game tables; needs in-game check
- [x] Profile, outfit / gear presets, pets, visit a friend's garden: confirmed in Build 76 play-test
- [~] Shops: every shop item shows (pool item index as official), multi-item slots rotate, daily / weekly / monthly limits reset [`retest`]: needs in-game check
- [x] Food buffs and item use
- [x] Channels, scenes, fields, friends' gardens
- [x] Chat and GM console: world and channel history kept across logins and restarts: confirmed in Build 76 play-test
- [~] Umbrella / badge / tool appearance [`test`]: needs in-game check
- [x] Garden plaza: lift, presets, 500,000 limit: confirmed in play-test
- [x] Recruit banners and pulls
- [x] Recruit result screen (animation, can't leave): confirmed in Build 51 play-test; results carry official bonus items + quality
- [~] Quest engine: main story, story rewards, daily, delegate [`retest`]
- [x] Quest steps with an event rule (100.00% 1,265/1,265)
- [x] Main story quests cleared by an automated new account (100.00% 648/648)
- [~] Achievements: view archived progress [`test`]
- [~] Achievements: earn and claim [`retest`]: counted from play, claim + group rewards; needs in-game check
- [~] Dye [`retest`]: each dye uses 1 colorant as official; needs in-game check
- [~] Scrap (disassemble) [`test`]
- [~] Life skills: cooking, sewing, making, handicraft, fishing [`test`]: recipes, success chance, levels, skills, handbook rewards; needs in-game check
- [x] Gathering tools (net, axe, hammer, gloves, bottle): confirmed in play-test
- [x] Dungeons (story, resource), vitality, sweep, monster drops: official flow from capture: final chest -> temp storage -> pickup; 38 dungeons' chest contents observed
- [x] Field treasure chests, encounters, riddles, challenges, moons: confirmed in Build 76 play-test
- [~] Co-op games: Pop Balloons, Aerial Adventure (solo or with players on this server) [`retest`]: all 10 platform + 10 balloon layouts extracted from client bundles; official flow verified; needs in-game check
- [x] Perform (instruments, emotes)
- [x] Events: Pass, Gashapon, 7-day sign-in (official flow): confirmed in Build 51 play-test (Event menu clean, table-driven rewards)
- [~] Wishing tree and Wish Stone exchange [`captured`]: from the capture; Wish Stone income is estimated
- [~] Abyss: info, teams, team switch, best time [`retest`]: from the capture
- [x] Group emotes, dice, friend gifts (friendship points): confirmed in Build 76 play-test
- [~] Energy / vitality purchases (official prices) [`test`]: needs in-game check
- [~] Exploration (send a team out), team exploration [`test`]: official 2026-11-29 capture applied (10101 -> 100x currency 109); needs in-game check
- [~] Handbook, imprint, treasure, badge, character achievement rewards [`retest`]: official 2026-11-29 capture verified (badge/imprint/life/char rewards match); needs in-game check
- [~] Field extras: coins, supply box, campfire, sitting, clap, music notes [`test`]: official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check
- [-] Digging (TreasureDigReq) [`isolated`]: Global lacks digging; CN has 3 shovels (shovel.json), 0 quest/achievement usage
- [x] Redemption codes (server owner sets them in save/codes.json)
- [~] Boss Rush (solo), Abyss quest rewards [`test`]: needs in-game check
- [x] Pet release: tested & verified
- [~] Gift-bag bulk open, lock gear [`test`]: needs in-game check
- [-] Gomoku vs AI reward [`isolated`]: Cannot access Event
- [~] Multiplayer: other players in the same scene, movement, emotes, group emotes, chat (nearby, world, private), sitting [`test`]: tested with 2 local clients; needs in-game check
- [~] Part-time tasks, Moon Points to Wish Stones (official step prices), co-op ticket refill (6 a day) [`test`]: official 2026-11-29 capture verified (DailyTaskExchangeReq -> Wish Stone 125, Moon Points 5/10/20/25); needs in-game check
- [-] Online Gomoku (2 players) [`isolated`]: Cannot access Event
- [~] Photo wall (upload, browse, like, favourite, delete) [`retest`]: pictures served back to the game (full and thumbnail); needs in-game check
- [~] Rankings: Abyss, Boss Rush (everyone on this server) [`test`]
- [-] Restaurant mini-game (buy, merge, sell, serve, quests) [`isolated`]: Cannot access Event
- [x] Field gear drops follow world level (official WL 0-5 gold & Epic+ scaling): official WL 0-5 gold (+0% to +125%) & Epic+ (+0% to +80%) scaling in packs/official/systems/world.json
- [x] Overfield Backup: background start, follows a Steam restart, log file: approved & fixed during Rozefield build
- [~] World unlock: Behaim Reverse (Scene 4) & Cake Night (Scene 6) [`test`]: ShowPara1 + quest 9001 unlocked in base server & plugin; needs in-game check

Legend: `[x]` done, `[~]` in progress (`test` / `retest` / `captured`), `[!]` blocked, `[ ]` not yet, `[-]` isolated (excluded from score).
