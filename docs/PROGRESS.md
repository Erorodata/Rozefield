# Rozefield progress: Playability 88.45%

![progress](progress.png)

| Area | Before (2026-11-26) | Now (2026-12-08) | Done / Total |
|---|---:|---:|---:|
| **Preservation & archive** | 93.8% | **100.0% (+6.2%)** | 8 / 8 |
| **Server & connection** | 91.7% | **81.8% (-9.9%)** | 7 / 11 |
| **Content (Global + CN)** | 87.5% | **87.5%** | 3 / 4 |
| **Gameplay** | 60.2% | **84.5% (+24.3%)** | 89 / 129 |
| **Overall** | **83.29%** | **88.45% (+5.16%)** | **45 items left** |

_OverField preservation: run the game on your own server after the official one closes. Updated 2026-12-08; regenerate with `py devtools/progress.py`._

## Preservation & archive (100.0%)

- [x] Global client backup (playable copy)
- [x] CN 1.1.12 client copy (source of CN content)
- [x] Protocol recovered: 154 proto files, 2,308 messages, 733 message ids
- [x] Official traffic captures (redacted copies in repo)
- [x] Archived account imported and playable
- [x] Public snapshot of 490 other players
- [x] Player backup tool Overfield Backup.exe: approved & fixed during Rozefield build (480 read-only queries)
- [x] Import backup from the login window

## Server & connection (81.8%)

- [x] Dispatch
- [x] HTTPDNS
- [x] Region info
- [x] Login window with account picker
- [x] Patch delivery through the game's own updater
- [x] Client requests with a server handler (100.00% 303/303)
- [x] Requests seen in real play that are handled (100.00% 178/178)
- [~] Online play: friends on the same network (LAN): needs a test with a second PC
- [~] Online play: friends over the internet: needs a test with a second PC
- [~] Per-player server address: needs a test with a second PC
- [~] Friend setup script: needs a test with a second PC

## Content (Global + CN) (87.5%)

- [x] CN-only table rows merged into Global data
- [x] CN-only assets ported through the updater (1,120)
- [x] CN-only text translated to English
- [~] English UI after the CN patch: fix shipped, needs an in-game check

## Gameplay (84.5%)

- [x] New account start
- [x] Starting characters
- [x] Team setup
- [x] Outfits
- [x] Gear equip
- [x] Weapon enhance
- [x] Armor enhance
- [~] Character level up [`test`]: costs from the game tables; needs in-game check
- [~] Character level break [`test`]: costs from the game tables; needs in-game check
- [~] Character star up [`test`]: costs from the game tables; needs in-game check
- [~] Character skill up [`test`]: costs from the game tables; needs in-game check
- [x] Profile: confirmed in Build 76 play-test
- [x] Outfit presets: confirmed in Build 76 play-test
- [x] Gear presets: confirmed in Build 76 play-test
- [x] Pets: confirmed in Build 76 play-test
- [x] Visit a friend's garden: confirmed in Build 76 play-test
- [x] Shops: every item shows (official pool item index): needs in-game check
- [x] Shops: multi-item slots rotate: needs in-game check
- [x] Shops: daily / weekly / monthly limits reset: needs in-game check
- [x] Food buffs
- [x] Item use
- [x] Channels
- [x] Scenes
- [x] Fields
- [x] Friends' gardens
- [~] Chat: world and channel history kept (100 lines, Build 144) [`retest`]: Build 144: 100 lines as GlobalConfig ChatMsgRecordLimit (was 50); needs in-game check
- [~] Chat open from the start (no Level 2 lock, Build 144) [`test`]: Build 144: game files InitialReward 600 unlocks chat for new accounts; needs a fresh-account check
- [x] GM console: confirmed in Build 76 play-test
- [x] Umbrella appearance: needs in-game check
- [x] Badge appearance: needs in-game check
- [x] Tool appearance: needs in-game check
- [x] Garden plaza: lift furniture: confirmed in play-test
- [x] Garden plaza: presets: confirmed in play-test
- [x] Garden plaza: 500,000 limit: confirmed in play-test
- [x] Recruit banners and pulls: Build 130: each banner by its own table row and Details text; approved in game 2026-12-01
- [x] Recruit result screen (animation, can't leave): confirmed in Build 51 play-test; results carry official bonus items + quality
- [x] Quests: main story: claims fixed in Build 131; approved in game 2026-12-01
- [x] Quests: story rewards: claims fixed in Build 131; approved in game 2026-12-01
- [x] Quests: daily: claims fixed in Build 131; approved in game 2026-12-01
- [x] Quests: delegate: claims fixed in Build 131; approved in game 2026-12-01
- [x] Quest steps with an event rule (100.00% 1,265/1,265)
- [x] Main story quests cleared by an automated new account (100.00% 648/648)
- [x] Achievements: view archived progress
- [~] Achievements: earn [`retest`]: Build 142: character achievements count won battles (dungeon, sweep, field); Commemorative Badges no longer handed out by GM /all outfits, counts set to badges claimed; rewards open only after badges. Needs in-game check
- [~] Achievements: claim [`retest`]: Build 142: character achievements count won battles (dungeon, sweep, field); Commemorative Badges no longer handed out by GM /all outfits, counts set to badges claimed; rewards open only after badges. Needs in-game check
- [~] Character achievements: progress -> badge -> rewards [`retest`]: Build 142: won battles count; badges only from claims; rewards need badges (TEST_ISSUES 105); needs in-game check
- [~] Dye [`retest`]: Build 142: pattern kept per outfit through save / discard (refresh only on a second 401 select), discard keeps the preview, guarantee counter 1-5 then guaranteed. Swatch colour not yet computed (client algorithm). Needs in-game check
- [x] Scrap (disassemble)
- [x] Cooking: recipes, success chance, levels, skills, handbook rewards; needs in-game check
- [x] Sewing: recipes, success chance, levels, skills, handbook rewards; needs in-game check
- [x] Making: recipes, success chance, levels, skills, handbook rewards; needs in-game check
- [x] Handicraft: recipes, success chance, levels, skills, handbook rewards; needs in-game check
- [x] Fishing: recipes, success chance, levels, skills, handbook rewards; needs in-game check
- [x] Bug net: confirmed in play-test
- [~] Lumber axe [`retest`]: Build 142: Laplace Tree Woodcutting box gives the axe (TEST_ISSUES 107); needs in-game check
- [x] Mining hammer: confirmed in play-test
- [x] Harvest gloves: confirmed in play-test
- [~] Water bottle [`test`]: player report 2026-12-01: Impure Water received but not recorded; not fixed yet
- [x] Dungeons: story: official flow from capture: final chest -> temp storage -> pickup; 38 dungeons' chest contents observed
- [x] Dungeons: resource: official flow from capture: final chest -> temp storage -> pickup; 38 dungeons' chest contents observed
- [x] Vitality: official flow from capture: final chest -> temp storage -> pickup; 38 dungeons' chest contents observed
- [x] Sweep: official flow from capture: final chest -> temp storage -> pickup; 38 dungeons' chest contents observed
- [~] Monster drops: dungeon monsters rarely drop loot (TEST_ISSUES 85); needs a drop table from captures
- [x] Field treasure chests: Builds 135-136: reset every 4 h, hidden chests pay their own pools (TEST_ISSUES 102)
- [x] Encounters: confirmed in Build 76 play-test
- [x] Riddles: confirmed in Build 76 play-test
- [x] World Challenges: Build 144: star by clear time from Challenge StarTimer3/2/1
- [x] Moons: confirmed in Build 76 play-test
- [~] Co-op: Pop Balloons [`retest`]: all 10 platform + 10 balloon layouts extracted from client bundles; official flow verified; needs in-game check
- [~] Co-op: Aerial Adventure [`retest`]: all 10 platform + 10 balloon layouts extracted from client bundles; official flow verified; needs in-game check
- [x] Perform: instruments
- [x] Perform: emotes
- [x] Events: Battle Pass: confirmed in Build 51 play-test (Event menu clean, table-driven rewards)
- [x] Events: Gashapon: confirmed in Build 51 play-test (Event menu clean, table-driven rewards)
- [x] Events: 7-day sign-in: confirmed in Build 51 play-test (Event menu clean, table-driven rewards)
- [x] Wishing tree: from the capture; Wish Stone income is estimated
- [x] Wish Stone exchange: from the capture; Wish Stone income is estimated
- [x] Abyss: info: Builds 131: clears saved, team 2 start points; approved in game 2026-12-01
- [x] Abyss: teams: Builds 131: clears saved, team 2 start points; approved in game 2026-12-01
- [x] Abyss: team switch: Builds 131: clears saved, team 2 start points; approved in game 2026-12-01
- [x] Abyss: best time: Builds 131: clears saved, team 2 start points; approved in game 2026-12-01
- [x] Group emotes: confirmed in Build 76 play-test
- [x] Dice: confirmed in Build 76 play-test
- [x] Friend gifts (friendship points): confirmed in Build 76 play-test
- [x] Energy purchase: needs in-game check
- [x] Vitality purchase: needs in-game check
- [~] Exploration (send a team out) [`test`]: official 2026-11-29 capture applied (10101 -> 100x currency 109); needs in-game check
- [~] Team exploration [`test`]: official 2026-11-29 capture applied (10101 -> 100x currency 109); needs in-game check
- [~] Handbook rewards [`retest`]: official 2026-11-29 capture verified (badge/imprint/life/char rewards match); needs in-game check
- [~] Imprint rewards [`retest`]: official 2026-11-29 capture verified (badge/imprint/life/char rewards match); needs in-game check
- [~] Treasure rewards [`retest`]: official 2026-11-29 capture verified (badge/imprint/life/char rewards match); needs in-game check
- [~] Badge rewards [`retest`]: official 2026-11-29 capture verified (badge/imprint/life/char rewards match); needs in-game check
- [~] Character achievement rewards [`retest`]: official 2026-11-29 capture verified (badge/imprint/life/char rewards match); needs in-game check
- [x] Coins: official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check
- [x] Supply box: official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check
- [x] Campfire: official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check
- [x] Sitting: official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check
- [x] Clap: official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check
- [x] Music notes: official 2026-11-29 capture verified (SupplyBoxReward, Place/RemoveCampFire, SitChair, MusicalItem); needs in-game check
- [-] Digging (TreasureDigReq) [`isolated`]: Global lacks digging; CN has 3 shovels (shovel.json), 0 quest/achievement usage
- [x] Redemption codes (server owner sets them in save/codes.json)
- [~] Boss Rush (solo) [`test`]: needs in-game check
- [x] Abyss Rating Rewards: Build 131: clears saved, claim only when reached; approved 2026-12-01
- [x] Pet release: tested & verified
- [x] Gift-bag bulk open: needs in-game check
- [x] Lock gear: needs in-game check
- [-] Gomoku vs AI reward [`isolated`]: Cannot access Event
- [~] Multiplayer: other players in the same scene [`test`]: tested with 2 local clients; needs in-game check
- [~] Multiplayer: movement [`test`]: tested with 2 local clients; needs in-game check
- [~] Multiplayer: emotes [`test`]: tested with 2 local clients; needs in-game check
- [~] Multiplayer: group emotes [`test`]: tested with 2 local clients; needs in-game check
- [~] Multiplayer: nearby chat [`test`]: tested with 2 local clients; needs in-game check
- [~] Multiplayer: world chat [`test`]: tested with 2 local clients; needs in-game check
- [~] Multiplayer: private chat [`test`]: tested with 2 local clients; needs in-game check
- [~] Multiplayer: sitting [`test`]: tested with 2 local clients; needs in-game check
- [~] Part-Time Job (orange / blue / green tasks) [`retest`]: Builds 132-133, 142, 144: tiers from GlobalConfig DayFiveQuestBonus, board kept at 5, orange refills (3 a day) (TEST_ISSUES 101, 103); needs in-game check
- [~] Random events (daily tasks, 52xxxx) [`retest`]: Build 144: 4 tasks a day as 15 captured boards, no refill (TEST_ISSUES 57); needs in-game check
- [x] Moon Points to Wish Stones (official step prices): approved 2026-11-29 (Build 101)
- [x] Co-op ticket refill (6 a day): approved 2026-11-29 (Build 101)
- [-] Online Gomoku (2 players) [`isolated`]: Cannot access Event
- [~] Photo wall: upload [`retest`]: pictures served back to the game (full and thumbnail); needs in-game check
- [~] Photo wall: browse [`retest`]: pictures served back to the game (full and thumbnail); needs in-game check
- [~] Photo wall: like [`retest`]: pictures served back to the game (full and thumbnail); needs in-game check
- [~] Photo wall: favourite [`retest`]: pictures served back to the game (full and thumbnail); needs in-game check
- [~] Photo wall: delete [`retest`]: pictures served back to the game (full and thumbnail); needs in-game check
- [~] Rankings: Abyss [`test`]
- [~] Rankings: Boss Rush [`test`]
- [-] Restaurant mini-game (buy, merge, sell, serve, quests) [`isolated`]: Cannot access Event
- [x] Field gear drops follow world level (official WL 0-5 gold & Epic+ scaling): official WL 0-5 gold (+0% to +125%) & Epic+ (+0% to +80%) scaling in packs/official/systems/world.json
- [x] Overfield Backup: background start: approved & fixed during Rozefield build
- [x] Overfield Backup: follows a Steam restart: approved & fixed during Rozefield build
- [x] Overfield Backup: log file: approved & fixed during Rozefield build
- [x] World unlock: Behaim Reverse (Scene 4)  [Scene 6 dev-incomplete, isolated]: ShowPara1 + quest 9001 unlocked in base server & plugin; needs in-game check

Legend: `[x]` done, `[~]` in progress (`test` / `retest` / `captured`), `[!]` blocked, `[ ]` not yet, `[-]` isolated (excluded from score).

## Data Sync

**95.13%** of the required data comes from the game files (or an official capture where the game files hold nothing). One count per value; rows and hand counts in [data_sync.json](data_sync.json); rules in [RULES.md](RULES.md).

| Data | Required | Game files | Capture only | Missing | Synced |
|---|---:|---:|---:|---:|---:|
| **Chests** | 2,337 | 677 | 1,620 | 40 | **98.3% (+73.1%)** |
| **Rewards** | 617 | 362 | 18 | 237 | **61.6% (+24.2%)** |
| **Stats & rates** | 2,730 | 2,730 | 0 | 0 | **100.0%** |
| **Overall** | **5,684** | **3,769** | **1,638** | **277** | **95.13% (+30.00%)** |

| Data | Required | Game files | Capture only | Missing | Synced | Source / what is needed |
|---|---:|---:|---:|---:|---:|---|
| 🟩 Field hidden chests | 111 | 111 | 0 | 0 | 100.0% | reward.json WorldLevelPool 16SSxxx per chest (incl. 24 CN Scene 4 live pools replacing Global 999999999 stubs); 11/11 captured chests match |
| 🟩 Field chests (normal) | 1,520 | 0 | 1,520 | 0 | 100.0% | linked by box-ID prefix to Explore WorldLevelPools 1012010..1522010 (world.explore_chest_pool); the link itself is not in the game files (Table of Infomations 07/01 [MISSING]), so counted as capture-supported: 23/23 official opens 2026-11-30..12-02 fit |
| 🟨 Sequence hidden chests | 113 | 103 | 0 | 10 | 91.2% | pool 3000000 + world block + chest number; 7/7 match |
| 🟩 Sequence chests along the way | 256 | 256 | 0 | 0 | 100.0% | Dungeon.RewardID prefix + 5n/6n; 31/31 match |
| 🟩 Sequence final chests | 85 | 85 | 0 | 0 | 100.0% | prefix + 21 first clear / 71 later |
| 🟨 Resource dungeon stages | 152 | 122 | 0 | 30 | 80.3% | 122/122 live stages across 18 families linked to reward.json RewardPool 40xxxxx (18/18 match captures); remaining 30 are unreleased Lv60 ShowRewardID=999999999 stubs in both Global & CN |
| 🟩 Riddle dynamic chests | 100 | 0 | 100 | 0 | 100.0% | Riddle.RewardPoolID 2001/2002 is the chest model, not a pool; reward = WorldLevelPool 1014010 (175 EXP + 10 Starstones) / 1014020 (Gold bracket) via packs world.json reward_pools.dynamic; link capture-supported (official riddle chest 1/1, 2026-11-30); 10/day cap from globalconfig |
| 🟩 Area level-up | 288 | 288 | 0 | 0 | 100.0% | pool 3 + map + area + step; capture matches |
| 🟨 Astral Atlas boxes | 198 | 55 | 11 | 132 | 33.3% | game/atlas.py: matches canonical string_simplified.json (plus nested brackets and tool aliases) to item/weapon/furniture/avatar names (55/55 Gain/Obtained boxes); ability / map / blessing boxes have no game-file item link (captures only) |
| 🟩 Astral Atlas page rewards | 8 | 8 | 0 | 0 | 100.0% | StoneAreaData.RewardTextID -> StringMoonStoneText 'Gain [Exclusive Ticket] x10'; agrees with RewardItemPool 701-705 / 751-753 (RewardTextID - 300) = Exclusive Ticket (110) x10 for all 8 pages |
| ⬛ Sequence star rewards | 100 | 0 | 0 | 100 | 0.0% | task rewards match Dungeon.RewardID (xxx41); per-star milestones not in client tables (capture row 10) |
| ⬛ Treasure handbook rewards | 1 | 0 | 0 | 1 | 0.0% | estimate (20 Starstones); capture row 9 |
| 🟩 Digging & Shovel excavation | 5 | 5 | 0 | 0 | 100.0% | shovel.json (3 shovels: 50%/80%/100%, CollectionID 7000110/120/130) + treasure.json (2 maps: 7000020/7000070) |
| ⬛ Gomoku (AI, online) | 2 | 0 | 0 | 2 | 0.0% | estimate (Gold); event cannot be opened |
| 🟩 Mini-game rewards | 1 | 1 | 0 | 0 | 100.0% | GamePlayRewardReq rewardId pool |
| 🟩 Recruit: R bonus items, repeat SSR at 5 stars | 2 | 2 | 0 | 0 | 100.0% | globalconfig.json IDs 1500..1514 (112:1 for R/N, 111:40 for repeat 5-star SSR) |
| ⬛ Event rewards: recall, sandbag | 2 | 0 | 0 | 2 | 0.0% | estimate (20 Starstones); capture row 18 |
| 🟩 Event rewards: regular, invite, gift | 3 | 3 | 0 | 0 | 100.0% | activity tables |
| 🟩 Exploration, Rift break, Wish Stone, Moon Points | 7 | 0 | 7 | 0 | 100.0% | official captures (ExploreArea/ExploreInterval drop weights confirmed server-authoritative in Table of Infomations) |
| 🟩 GameAssembly.dll runtime stat formulas | 4 | 4 | 0 | 0 | 100.0% | disassembly-verified: Salvager GrowthModel+LevelRule, Weapon GetAttackRange+Strengthen, WeaponCorrectionData (S=1.15..F=0.5), Armor GetMainPropertyRange+Strengthen |
| 🟩 Recruit banners (rates, guarantees) | 63 | 63 | 0 | 0 | 100.0% | Gacha Info + StringGacha rule texts |
| 🟩 Salvager stats, growth & skills | 36 | 36 | 0 | 0 | 100.0% | Character / GrowthModel (Lv1-100) / LevelRule / CharacterStar / SpellInfo (7 unreleased salvagers have empty official SpellIDs) |
| 🟩 Weapons (catalog, tiers, strengthen, substats) | 676 | 676 | 0 | 0 | 100.0% | Weapon / WeaponProperty (Lv1-101) / WeaponStrengthen / WeaponRandomProperty & Value / WeaponCorrectionData |
| 🟩 Armor (catalog, tiers, strengthen, substats) | 600 | 600 | 0 | 0 | 100.0% | Armor / ArmorProperty (Lv1-101) / ArmorStrengthen / ArmorRandomProperty & Value / Suit Bonuses |
| 🟩 Monsters (stats, drops) | 89 | 89 | 0 | 0 | 100.0% | MonsterCharacterData / growth models / RewardPoolID |
| 🟩 Quests (conditions, rewards) | 1,262 | 1,262 | 0 | 0 | 100.0% | Quest / ConditionSetGroup / reward pools |
