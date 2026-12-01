# Rozefield progress: Playability 91.67%

![progress](progress.png)

| Area | Before (2026-11-26) | Latest (2026-11-30) | On-going (2026-12-01) | Done / Total |
|---|---:|---:|---:|---:|
| **Preservation & archive** | 93.8% | 100.0% | **100.0% (+6.2%)** | 8 / 8 |
| **Server & connection** | 91.7% | 91.7% | **91.7%** | 5 / 6 |
| **Content (Global + CN)** | 87.5% | 87.5% | **87.5%** | 3 / 4 |
| **Gameplay** | 60.2% | 87.5% | **87.5% (+27.3%)** | 33 / 44 |
| **Overall** | **83.29%** | **91.67%** | **91.67% (+8.38%)** | **13 items left** |

_OverField preservation: run the game on your own server after the official one closes. Updated 2026-12-01; regenerate with `py devtools/progress.py`._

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
- [x] Requests seen in real play that are handled (100.00% 178/178)
- [~] Online play: friends on other PCs (LAN / internet), per-player server address, friend setup script: needs a test with a second PC

## Content (Global + CN) (87.5%)

- [x] CN-only table rows merged into Global data
- [x] CN-only assets ported through the updater (1,120)
- [x] CN-only text translated to English
- [~] English UI after the CN patch: fix shipped, needs an in-game check

## Gameplay (87.5%)

- [x] New account start, characters, team
- [x] Outfits, gear equip, weapon / armor enhance
- [~] Character level up, level break, star up, skill up [`test`]: costs from the game tables; needs in-game check
- [x] Profile, outfit / gear presets, pets, visit a friend's garden: confirmed in Build 76 play-test
- [x] Shops: every shop item shows (pool item index as official), multi-item slots rotate, daily / weekly / monthly limits reset: needs in-game check
- [x] Food buffs and item use
- [x] Channels, scenes, fields, friends' gardens
- [x] Chat and GM console: world and channel history kept across logins and restarts: confirmed in Build 76 play-test
- [x] Umbrella / badge / tool appearance: needs in-game check
- [x] Garden plaza: lift, presets, 500,000 limit: confirmed in play-test
- [x] Recruit banners and pulls: Build 130: each banner by its own table row and Details text; approved in game 2026-12-01
- [x] Recruit result screen (animation, can't leave): confirmed in Build 51 play-test; results carry official bonus items + quality
- [x] Quest engine: main story, story rewards, daily, delegate: claims fixed in Build 131; approved in game 2026-12-01
- [x] Quest steps with an event rule (100.00% 1,265/1,265)
- [x] Main story quests cleared by an automated new account (100.00% 648/648)
- [x] Achievements: view archived progress
- [~] Achievements: earn and claim [`retest`]: Build 142: character achievements count won battles (dungeon, sweep, field); Commemorative Badges no longer handed out by GM /all outfits, counts set to badges claimed; rewards open only after badges. Needs in-game check
- [~] Dye [`retest`]: Build 142: pattern kept per outfit through save / discard (refresh only on a second 401 select), discard keeps the preview, guarantee counter 1-5 then guaranteed. Swatch colour not yet computed (client algorithm). Needs in-game check
- [x] Scrap (disassemble)
- [x] Life skills: cooking, sewing, making, handicraft, fishing: recipes, success chance, levels, skills, handbook rewards; needs in-game check
- [x] Gathering tools (net, axe, hammer, gloves, bottle): confirmed in play-test
- [x] Dungeons (story, resource), vitality, sweep, monster drops: official flow from capture: final chest -> temp storage -> pickup; 38 dungeons' chest contents observed
- [x] Field treasure chests, encounters, riddles, challenges, moons: confirmed in Build 76 play-test
- [~] Co-op games: Pop Balloons, Aerial Adventure (solo or with players on this server) [`retest`]: all 10 platform + 10 balloon layouts extracted from client bundles; official flow verified; needs in-game check
- [x] Perform (instruments, emotes)
- [x] Events: Pass, Gashapon, 7-day sign-in (official flow): confirmed in Build 51 play-test (Event menu clean, table-driven rewards)
- [x] Wishing tree and Wish Stone exchange: from the capture; Wish Stone income is estimated
- [x] Abyss: info, teams, team switch, best time: Builds 131: clears saved, team 2 start points; approved in game 2026-12-01
- [x] Group emotes, dice, friend gifts (friendship points): confirmed in Build 76 play-test
- [x] Energy / vitality purchases (official prices): needs in-game check
- [~] Exploration (send a team out), team exploration [`test`]: official 2026-11-29 capture applied (10101 -> 100x currency 109); needs in-game check
- [~] Handbook, imprint, treasure, badge, character achievement rewards [`retest`]: official 2026-11-29 capture verified (badge/imprint/life/char rewards match); needs in-game check
- [x] Field extras: coins, supply box, campfire, sitting, clap, music notes: official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check
- [-] Digging (TreasureDigReq) [`isolated`]: Global lacks digging; CN has 3 shovels (shovel.json), 0 quest/achievement usage
- [x] Redemption codes (server owner sets them in save/codes.json)
- [~] Boss Rush (solo), Abyss quest rewards [`test`]: needs in-game check
- [x] Pet release: tested & verified
- [x] Gift-bag bulk open, lock gear: needs in-game check
- [-] Gomoku vs AI reward [`isolated`]: Cannot access Event
- [~] Multiplayer: other players in the same scene, movement, emotes, group emotes, chat (nearby, world, private), sitting [`test`]: tested with 2 local clients; needs in-game check
- [~] Part-time tasks, Moon Points to Wish Stones (official step prices), co-op ticket refill (6 a day) [`retest`]: Build 142: board kept at DayFiveQuestMaxNum (5) open tasks; a failed claim in Build <=130 left boards one short for good. Needs in-game check
- [-] Online Gomoku (2 players) [`isolated`]: Cannot access Event
- [~] Photo wall (upload, browse, like, favourite, delete) [`retest`]: pictures served back to the game (full and thumbnail); needs in-game check
- [~] Rankings: Abyss, Boss Rush (everyone on this server) [`test`]
- [-] Restaurant mini-game (buy, merge, sell, serve, quests) [`isolated`]: Cannot access Event
- [x] Field gear drops follow world level (official WL 0-5 gold & Epic+ scaling): official WL 0-5 gold (+0% to +125%) & Epic+ (+0% to +80%) scaling in packs/official/systems/world.json
- [x] Overfield Backup: background start, follows a Steam restart, log file: approved & fixed during Rozefield build
- [x] World unlock: Behaim Reverse (Scene 4)  [Scene 6 dev-incomplete, isolated]: ShowPara1 + quest 9001 unlocked in base server & plugin; needs in-game check

Legend: `[x]` done, `[~]` in progress (`test` / `retest` / `captured`), `[!]` blocked, `[ ]` not yet, `[-]` isolated (excluded from score).

## Data Sync

**68.60%** of the required data comes from the game files (or an official capture where the game files hold nothing). One count per value; rows and hand counts in [data_sync.json](data_sync.json); rules in [RULES.md](RULES.md).

| Data | Required | Game files | Capture only | Missing | Synced |
|---|---:|---:|---:|---:|---:|
| **Chests** | 1,801 | 436 | 18 | 1,347 | **25.2%** |
| **Rewards** | 594 | 316 | 17 | 261 | **56.1% (+18.7%)** |
| **Stats & rates** | 2,726 | 2,726 | 0 | 0 | **100.0%** |
| **Overall** | **5,121** | **3,478** | **35** | **1,608** | **68.60% (+3.47%)** |

| Data | Required | Game files | Capture only | Missing | Synced | Source / what is needed |
|---|---:|---:|---:|---:|---:|---|
| 🟩 Field hidden chests | 87 | 87 | 0 | 0 | 100.0% | reward.json pool 16SSxxx per chest; 11/11 captured chests match |
| ⬛ Field chests (normal) | 1,213 | 0 | 0 | 1,213 | 0.0% | game-file pools found (reward.json 1012010...), not linked yet; amounts now from 13 capture samples |
| 🟩 Sequence hidden chests | 93 | 93 | 0 | 0 | 100.0% | pool 3000000 + world block + chest number; 7/7 match |
| 🟩 Sequence chests along the way | 191 | 191 | 0 | 0 | 100.0% | Dungeon.RewardID prefix + 5n/6n; 31/31 match |
| 🟩 Sequence final chests | 65 | 65 | 0 | 0 | 100.0% | prefix + 21 first clear / 71 later |
| 🟨 Resource dungeon stages | 152 | 0 | 18 | 134 | 11.8% | game-file pools found (reward.json 40xxxxx), not linked yet; captured stages exact |
| 🟩 Area level-up | 288 | 288 | 0 | 0 | 100.0% | pool 3 + map + area + step; capture matches |
| 🟨 Astral Atlas boxes | 198 | 22 | 10 | 166 | 16.2% | game/atlas.py: "Gain [X] xN" box texts linked to items by name (game files); ability / map / blessing boxes have no game-file link (captures only) |
| ⬛ Astral Atlas page rewards | 8 | 0 | 0 | 8 | 0.0% | not in the game files found so far; capture row 2 |
| ⬛ Sequence star rewards | 80 | 0 | 0 | 80 | 0.0% | not in the game files found so far; capture row 10 |
| ⬛ Treasure handbook rewards | 1 | 0 | 0 | 1 | 0.0% | estimate (20 Starstones); capture row 9 |
| 🟩 Digging | 2 | 2 | 0 | 0 | 100.0% | Treasure.CollectionID pools |
| ⬛ Gomoku (AI, online) | 2 | 0 | 0 | 2 | 0.0% | estimate (Gold); event cannot be opened |
| 🟩 Mini-game rewards | 1 | 1 | 0 | 0 | 100.0% | GamePlayRewardReq rewardId pool |
| ⬛ Recruit: R bonus items, repeat SSR at 5 stars | 2 | 0 | 0 | 2 | 0.0% | estimate; capture row 17 |
| ⬛ Event rewards: recall, sandbag | 2 | 0 | 0 | 2 | 0.0% | estimate (20 Starstones); capture row 18 |
| 🟩 Event rewards: regular, invite, gift | 3 | 3 | 0 | 0 | 100.0% | activity tables |
| 🟩 Exploration, Rift break, Wish Stone, Moon Points | 7 | 0 | 7 | 0 | 100.0% | official captures; game-file source not found yet |
| 🟩 Recruit banners (rates, guarantees) | 63 | 63 | 0 | 0 | 100.0% | Gacha Info + StringGacha rule texts |
| 🟩 Salvager stats and growth | 36 | 36 | 0 | 0 | 100.0% | Character / GrowthModel / LevelRule / CharacterStar |
| 🟩 Weapons | 676 | 676 | 0 | 0 | 100.0% | Weapon / WeaponProperty / WeaponStrengthen |
| 🟩 Armor | 600 | 600 | 0 | 0 | 100.0% | Armor / ArmorProperty / ArmorStrengthen |
| 🟩 Monsters (stats, drops) | 89 | 89 | 0 | 0 | 100.0% | MonsterCharacterData / growth models / RewardPoolID |
| 🟩 Quests (conditions, rewards) | 1,262 | 1,262 | 0 | 0 | 100.0% | Quest / ConditionSetGroup / reward pools |
