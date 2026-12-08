# Rozefield Fix Directions & Design Notes (Builds 50–148)

This document explains the architectural direction, reasoning, and technical choices behind the fixes, tools, and gameplay features added through **Build 148**, so future maintainers and development sessions have clear context on *why* each change was made and what to inspect next.

> **Mandatory Data & Engine Guides:** Read [`docs/data_management.md`](data_management.md) before modifying any IDs, rewards, stat formulas, drop pools, or config tables. Hikari Engine (map / content editor) notes live in the separate HikariEngine repository, not here.

---

## 1. Guiding Principles
- **Priority order:** `Gameplay > Server > Builder` (GitHub Releases held until testing reaches 100%).
- **Fix the whole class of a bug:** Prefer table-driven or systemic fixes in `server/packs/official/systems/*.json` and reusable tooling over one-off hardcodes.
- **Official-first with intentional QOL:** Match the official game by default, while keeping approved QOL improvements clearly documented and switchable.
- **The game itself decides (owner rule, 2026-12-01; full rules in `docs/RULES.md`):** the game itself means the actual game files (data tables, text tables, protocol, client dump); every value comes from them. Official captures are supporting material: they confirm a game-file rule (match count written down) and never override it; a capture may fill a value only when the game files hold nothing, marked as capture-supported. Guides and videos are pointers only. No estimates: an unknown value gives nothing, is logged, and is listed in `NOT_BUILT.md` and the capture checklist.
- **Zero impact on official installs:** Client resource patches and IL2CPP plugins target only the Rozefield client copy — never Steam or Bilibili installations.

---

## 2. Capture & Play-Test Fixes (Builds 50–53)
- **Official 2026-11-27 captures (~190k messages, Build 50):**
  - Added 7 Astral Atlas boxes (`1:28/29/35/39/40`, `2:1/4`) to `packs/official/systems/atlas.json`.
  - Fixed repeat SSR imprint bonus (`111 x20 + 107 x500`), table-driven `ActivityRegularRewardReq` / `ActivityInviteRewardClaimReq` / `ActivityGiftRewardReq`, `DungeonViewReq.taskDataLst`, `MPTeamDismissNotice` / `MPTeamBeaconNotice`, `CollectMoonReq` (no extra `DailyTaskUpdateNotice`), `GetCollectMoonInfoReq.emotionMoons`, `ChangeNickNameReq.items`, and `GetArchiveInfoReq.value`.
  - *Intentional QOL kept:* Field monster material drops remain direct-to-bag.
- **Live Play-Test Fixes (Builds 51–52):**
  - **New salvagers & outfits (`player.py`):** Newly pulled salvagers and their default outfits are included in `PackNotice` immediately. Dye Slot 0 is reserved/protected for original colors and Slot 1 is unlocked by default (QOL). `scene_outfit` sends saved dye colors so placed plaza NPCs reflect actual dyes live.
  - **World Challenges, Scenic Spots, Riddles (`world.py`):** Scenic Spots (`EMissionType_ScenicSpot`) complete immediately without `battle_state='Finish'`; World Challenges & Riddles set `state='Finish'` and spawn official `boxId=2002`.
  - **Opened chests (`world.py`):** Archived/opened chests always emit `type='ETreasureBoxType_Normal'` + `TreasureBoxState_Open` so claimed chests stay visually open; red/big chests drop 2 gear + 20 Starstones.
  - **Atlas moonstones (`misc.py`):** `551xxxxx` moonstone lookup resolves via `StoneRewardQuestData -> StoneAreaData`.
  - **Starter profile & hygiene (`player.py`, `events.py`, `rozefield_server.py`):** New accounts start with Fei avatar (`41101`), default phone wallpaper (`8000`) & case (`7000`); Battle Pass & Turntable deduplicated to 1 active season; `ConnectionResetError` caught cleanly during HTTP download drain; GM `/set` and `/take` commands added with currency aliases.
- **Official World Level 0–5 Scaling (Build 53):**
  - Added `world_levels` (`0..5`) to `packs/official/systems/world.json` with official chest gold multipliers (`1.00x–2.25x`), Epic+ drop bonuses (`0%–80%`), and max gear levels.

---

## 3. Gameplay Features & QOL (Builds 54–59)

### Co-op Minimum Players & Fishing Rod Shop Rework (Builds 54–55, 59)
- **Co-op min players (`3 -> 2`):** Updated `packs/official/systems/coop.json`, `game/coop.py`, and client `teamgameplay.bytes` so small groups can launch Game Hall co-op modes (Pop Balloons, Aerial Adventure) with 2 players.
- **New player first recruit:** the first recruit brings Shiika (`102001`) while the player has fewer than 2 Salvagers (`packs/official/systems/gacha.json first_recruit`). Game files: Recruit unlocks at prologue quest 100013 on banner 2000 (`GlobalConfig Gacha_QuestUnlock`), and 100013 is where Shiika introduces herself; the official pull result itself was not recorded, so this stays listed as QOL.
- **Chang's Lifestyle Store (`16000`) & Sherry (`15000`):** Moved all 10 Fishing Rods (`1006001–1006010`) into Chang's Store via `packs/official/systems/shops.json` and removed rods from Sherry, keeping official currencies and pricing the 3 unpriced rods (`1006004/1006007/1006008`) in Feline Tokens (`109`: `5,000 / 8,000 / 12,000`) to encourage co-op play.
- **Practical Fishing Rod (`1006004`) icon fix (Build 59):** Investigation showed `1006004` had its 3D prefab (`weapon_fishingrod_04.prefab`) and saved correctly in player inventory, but `icon_caijidaoju_yugan_04` was the **only** rod icon missing from the client YooAsset manifest (`0/3` PNGs vs `3/3` for the other 9 rods). Patched `Icon 1006004` in `ui.bytes` to reuse `icon_caijidaoju_yugan_01` so it renders and equips cleanly.

### Co-op: Snakes & Ladders in Rota Plaza (Build 56)
- **Direction:** Rather than hacking a 3rd compiled mode into the official Game Hall UI (which only handles `1001` Balloon and `1002` Platform in C#), we built Snakes & Ladders (`server/game/snakes_ladders.py`) directly in Rota Plaza using **in-game Special Dice (`item 2020`)**.
- **How it works:** `ThrowDiceReq` (`game/events.py`) already sends the exact rolled pip face (`req['pips']`, 1–6) from the client's 3D dice throw. Players use `/sl start`, `/sl join`, `/sl status`, `/sl board`, `/sl leave` in chat; Special Dice are auto-topped-up and not consumed during a match. Reaching Tile 30 awards **10,000 Feline Tokens** to the winner and **5,000** to each participant.

### Rota Plaza Park Invisible Wall & Resource Patch Pipeline (Build 56, 57, 59)
- **Unified patch builder (`devtools/build_rozefield_patch.py`):** Consolidates all Rozefield client resource edits into one repeatable script that updates the two patched bundles and regenerates the YooAsset 2.x manifest (`devtools/yoo.py`):
  1. `assets_scenes_home_scene.bundle`: Keeps `活动家具` (event furniture) off AND disables `包围盒v1` (the active plaza perimeter `MeshCollider` invisible wall) so players can walk freely behind the park area.
  2. `pbstaticconfigure.bundle`: Applies default stage (`scene.bytes`), Chang/Sherry shop overrides (`shop.bytes`), Co-op `PlayerMin = 2` (`teamgameplay.bytes`), Shovel-slot Umbrella Tools (`weapon.bytes` + `item.bytes`), and Practical Fishing Rod icon fallback (`ui.bytes`).

### Umbrella Tool in Temporary Shovel Slot (Build 57) & Toast Fix (Build 58)
- **Why Shovel slot (`NewWeaponType = 22`) instead of Bug Net (`7`):** Replacing Bug Net would make bug-catching use an umbrella. The unused Shovel slot (`22`) keeps Bug Net 100% intact until a dedicated IL2CPP tool slot is added.
- **How it works:** `build_rozefield_patch.py` injects 203 umbrella weapon models (`1070000 + umbrellaId`, `NewWeaponType = 22`, `NormalSpellID = 1004000` Bug Net over-the-shoulder idle pose) and 240 items into `weapon.bytes` / `item.bytes`. On login and on `UpdateCharacterAppearanceReq`, `player.sync_umbrella_tool()` automatically creates/equips the matching `shovelInstanceId` for whichever Umbrella is selected in **Fitting Room → Skin → Umbrella**.
- **9× Toast Spam Fix (Build 58):** Returning the entire 9-field `characterAppearance` dict in `UpdateCharacterAppearanceRsp` caused the client to fire 1 toast per field (9× `"Umbrella updated."` / `"Fishing Rod updated."`). Fixed by returning only the changed field(s) (`req.get('appearance', {})`) while persisting the full `characterAppearance` on the server.

### Official Exploration Fatigue (`探索疲労`, Build 58)
- **Direction:** Replaced hardcoded `playerDropRateInfo: {100, 100}` in `game/player.py` with the real `GlobalConfig` decay system:
  - `TreasureDrop_Decay_Ratio = 0.01` (`-1%` per field chest, floor `10%`), `BattleDrop_Decay_Ratio = 0.01` (`-1%` per field kill, floor `10%`), configurable in `packs/official/systems/world.json`.
  - Resets daily to `100% / 100%`, pushes live updates via official `PlayerTiredDropNotice` (`msg_id 2018`), scales field chest & monster kill drops in `game/world.py`, and stops bonus field materials at `<= 20%` kill conversion rate.

---

## 4. Client Binary Plugin Direction (Track A — BepInEx 6 IL2CPP) — superseded

> **Superseded (Build 149):** BepInEx was removed from the Rozefield game folder (kept only in the separate Hikari Engine editor client). Kept below as history; do not follow it for Rozefield.

- **Why needed:** Some mechanics are enforced strictly inside `GameAssembly.dll` (Unity `2021.3.45f2c1` IL2CPP x64), such as:
  1. Preventing `Friendship's Weight` (`4645001`, `NewFashionType = 6`, `IsCanSit = 1`) from being used together with a Vehicle (`VehicleSystem` / `IsInVehicle` / `ReqSceneSitVehicle`).
  2. Adding a true dedicated `NewWeaponType` slot for the Umbrella Tool without borrowing the Shovel slot.
- **Critical proxy rule (`winhttp.dll` → `doorstop.dll` chain):** The Rozefield client already uses `winhttp.dll` as its SDK/login proxy, and Windows maps `System32\version.dll` early via system DLLs (bypassing a local `version.dll`). Therefore, `server/link_relay/rozefield_link.c` now optionally chain-loads `doorstop.dll` right inside `DllMain` when present next to `winhttp.dll` (zero overhead when absent). Rename BepInEx's `winhttp.dll` to `doorstop.dll` so both Rozefield login and BepInEx 6 load cleanly together.
- **Workflow:** First launch generates `BepInEx/interop/` from `GameAssembly.dll`, after which small surgical Harmony hooks can be compiled with `.NET SDK` without corrupting base game binaries or mechanics.

---

## 5. Native Client & World Unlock Direction (`overfield_native.dll`, Builds 89–101)
- **Injection-free native vanilla client:** `launcher.exe` + `overfield_native.dll` keeps the public Rozefield repo strictly pure vanilla (no DLC hardcodes; optional DLCs load dynamically via `server/game/dlc.py` only when present).
- **World Selection (`Scene 4` Behaim Reverse vs `Scene 6` Cake Night):**
  - **Root cause of `UID 000000` / `AchieveConfigure[10090011]` NRE (Build 100):** Injecting a synthetic `Quest 9001` into `handlers.py` caused `ConditionSystem` to crash on login. Removed completely.
  - **Root cause of `DLC Field` losing `1001/1002/1003`:** Globally NOPing `ShowPara1` exposed unreleased `Scene 1000` (`UNAVAILABLE`) and hid DLC Fields.
  - **Solution (`overfield_native.dll`):** Selectively clear `Para1` / `ShowPara1` / `NewSceneUnlockType` / `NewSceneShowType` **only for `Scene 4` (Behaim Reverse)**. Confirmed **`Scene 6` (Cake Night)** is dev-unfinished (`0` dungeons, `0` flags, `0` layout) and marked `isolated` in `docs/checklist.json`.
- **Quick Raid Multiplier QOL (`x1–x3`):** Implemented in `overfield_native.dll` (`UIMissionCardSystem.OnClickSweepButton`) alongside 152 calibrated Resource Dungeon stages (`server/game/world.py`).

---

## 6. Live Gameplay, Plaza, Abyss & Dye Fixes (Builds 81–102)
- **Fixed Seasonal Plaza Channels (`Ch 1` Default Garden + `Ch 2–12` Seasonal):** `enter_scene` in `handlers.py` sends `SceneGardenData.gardenFurnitureInfoMap` (ordered `Seasonal Based > Theme World` in `packs/official/systems/world.json`, `Ch 1` clean default garden).
- **Campfire & Musical Instruments (Build 95):** `Place/RemoveCampFireReq` broadcasts `Place/RemoveCampFireNotice`; `PlaceFurnitureReq` allows temporary placed instruments on Public Plaza Ch 1–12, caches 64-bit `scene_furniture` IDs, and returns exact stop-note `PlayMusicNoteRsp`.
- **Abyss (Builds 93, 101, corrected in 131):**
  - **Entry:** `DungeonEnterReq` sends the full `SceneCharacter` (saved `dyeSchemes`) at the official start points (`dungeon_starts.json`, arena floor `y = 897`).
  - **Team 2:** `AbyssTeamSwitchRsp` gives team 2 the same start points as the entry (official capture 2026-11-25). Builds 93-130 sent no position (team 2 appeared in the wrong place).
  - **Clears and Rating Rewards (`17100101-17100106`):** `DungeonFinishReq` has no fields (protocol), so a clear is saved when it arrives; the time is team 1 + team 2 (each `DungeonOperateReq END`). Builds 93-130 waited for an `is_success` field that does not exist, so no clear was saved. The Rating Rewards popup reads id-less `Quest` entries (`QuestNotice`); a rating can only be claimed once reached.
- **Part-Time Job (daily quests 500xxx, Build 133; Build 101's "Rare -> Common" note was about the random events 52xxxx, a different system):** game files: `GlobalConfig DayFiveQuestBonus1..3` = [multiplier, tasks a day, tasks on the start-of-day board] = orange 20x (3, 1), blue 10x (5, 2), green 5x (10, 5); `DayFiveQuestMaxNum` 5; `DayFiveQuestMaxAdd` 99999. Start of day 1 orange, 2 blue, 2 green; reward x multiplier; a claim takes 1 from its tier and a new task appears: green, then blue, then grey 1x without limit (captures: 4 of 4 refills green; owner on official: 1 orange a day). Refill order in `packs/official/systems/quests.json parttime_refill_order`.
- **Official Dye Menu (`OutfitColorantSelectRsp`, Build 102):** Verified against `capture_20261129_214912.rzcap`:
  - Random Dye (`401`) MUST return `param = {pictureId: 1|2, params: [64 floats in -0.9..0.99]}` with **no `isDye` field**.
  - Pure White (`402`) & Pure Black (`403`) MUST return `{"status": "StatusCode_OK"}` with **no `param`**.
- **2026-11-29 Official Captures (`178/178` seen C2S = 100%):**
  - `IntervalRewardReq` (`183618.rzcap`): `150` EXP, `240` currency `109`, `2,288` Gold for 8h (`103`), scaled by duration + Captain bonus.
  - `AreaLevelUpRsp` (`1000 Gold + 300 EXP + 10 StarStone`), `ExploreRewardReq` (`100×` currency `109`), `DailyTaskExchangeReq` (`Wish Stone 125`), `dungeon_starts.json` / `dungeon_boxes.json` for `31104` & `31108`.
  - Upgraded **`Overfield Capture.exe` v1.2** (`172 KB`, GitHub Release `capture-v1.2`): exact `[2B hl][PacketHead][body]` wire splitter, 32 MB WinDivert kernel queue, `SEGMAX=32` TCP reassembly, `FLOWMAX=32` LRU recycling, loopback dedup, `rzcap/2` UTC header, PII redaction.

---

## 7. Overfield Backup Tool v2 & Standardized Save Reconciliation (Builds 103–109)
- **Why redesigned:** Older backup versions grouped multiple systems into one box and marked `100%` even when responses returned `0`, hiding failed look-ups and causing unsynced collectibles on import.
- **`Overfield Backup.exe` (`backup/rozefield_backup.c`, `266 KB`, Builds 103–109):**
  - **40 completely separate checklist tiles (`8 × 5` grid, zero `/` combined labels):** Every sub-system has its own box (`Salvagers`, `Star-Up Tokens`, `Bag Items`, `Weapons`, `Life Tools`, `Armors`, `Imprints`, `Imprint Album`, `Hat`, `Hairstyle`, `Outfit`, `Accessory`, `Umbrella`, `Vehicle`, `Avatar Frame`, `Pendant`, `Phone Case`, `Wallpaper`, `Title Badge`, `Head Icon`, `Laplace Activate`, `Laplace Sigils`, `Laplace Ability`, `Quests`, `Life Levels`, `Life Quests`, `Life Skills`, `Life Catalog`, `Achievements`, `Salvager Records`, `Collectibles`, `Manual`, `Exploration`, `Abyss`, `Boss Rush`, `Friends`, `Mail`, `Plaza Furniture`, `Plaza Presets`, `Treasure Album`).
  - **Strict zero-value rule:** If any item or realm count is `0`, it shows **no green tick** and is **not counted** toward the backup `%` pill beside `Play on Rozefield`.
  - **Exact packet field mappings verified against an archived account backup (`.rzsave`):**
    - `Life Tools` (`1001xxx–1007xxx`, `1019xxx`) & `Vehicle` (`1009xxx`, `NewWeaponType=21`): in `PackNotice (1400)` under `EBagItemTag_Weapon (2)` (+ `EBagItemTag_Vehicle 52`), NOT `GetWeaponRsp (1402)`.
    - `Fashion` (`EBagItemTag_Fashion 21`): split by `p3 = id // 10000`, `d = id % 10` (`p3==464 || d>=4` → Accessory, `d==2 || p3==462` → Hairstyle, `d==3 || p3==463` → Outfit, else Hat).
    - `Plaza Furniture`: `EBagItemTag_Furniture (34)` in `1400` (+ packed `2620` field 3 fallback); `Plaza Presets`: `GardenFurnitureSchemeRsp (2624)` field 2.
    - `Realms & Collections Detail` (10 columns): `Realm | Crystal (8) | Document (1) | Tape (4) | Book (5) | Collectible (2) | File (6) | Chests (f8) | Hidden (f17→f17 isOpenSecretBox) | Status`.
  - **Multi-pass `Try again (P2/P3)` verification:** Re-queries all 480 look-ups & 8 realms live without disconnecting, displays `P1 -> P2 -> P3 [Match / +Δ]` on the status bar, and annotates any changed tile/realm inline.
  - **Native Resize / Maximize / `F11` Fullscreen:** 8-edge/corner drag resize (`MIN 1020×740`), title-bar `□` Maximize/Restore, Windows Snap, `F11`/`Esc` borderless fullscreen, and responsive grid/table scaling.
- **Standardized Save Reconciler (`server/game/reconcile.py`, Build 106):**
  - Runs automatically on `.rzsave` import (`import_extras.py`) and player login (`player.py`).
  - Uses the exact 8-digit collection bijection **`10{type}{scene_code}{seq}`** (`type`: `1=Doc, 2=Collectible, 3=Landmark, 4=Tape, 5=Book, 6=File, 7=Scenic, 8=Crystal`; `scene_code`: `01–05 → 1–5`, `51–53 → 1001–1003`, `99 → 9999`) to 3-way sync `items` ↔ `records['GetCollectItemIdsReq']` ↔ `world[sid]['collections']`, preventing already-claimed collectibles from respawning on maps or failing when re-claimed.
  - Cross-checks Abyss clears ↔ id-less Rating Reward quests (`17100101–17100106`).

---

## 8. Inspection & Next-Step Directions for Claude (13 `partial` Items Left to 100%)
Current progress: **`91.67%` overall** (`178/178` seen C2S requests = `100%`). Remaining `partial` items in `docs/checklist.json`:

| Checklist Item | Current Status | What Claude Should Inspect / Verify Next |
|---|---|---|
| **Abyss spawn (`#2`) & Rating Rewards (`#3`)** | Fixed in Build 101, needs in-game retest | Verify `99031901` spawn (`y=897`) and `QuestNotice` reward popup on `17100101–17100106` |
| **Dye Menu (`#6`)** | Fixed in Build 102, needs in-game retest | Verify `Part to Dye (A–G)`, marble slider, `Color Preview`, `Start Dyeing` after picking `401/402/403` |
| **Exploration & Team Exploration (`#5`)** | `IntervalRewardReq` fixed in Build 98 | Verify solo exploration collect + friend rift join (`IntervalJoinReq`) |
| **Character lv / break / star / skill (`#7`)** | Partial | Audit break/star/skill upgrade costs & notices against captures; verify Star-Up Token (`tag 4`) consumption |
| **Quest engine (`#9`)** | Partial | Verify full story & side-quest chains (`STORY_CHECKLIST.md`); Issue #58 (`50/50` monster kill) was verified as already-`50/50` unclaimed official backup data (`60060061`) — live kills increment strictly `+1` |
| **Handbook / imprint / treasure / badge / char rewards (`#12`)** | Partial | Verify `TreasureIllustrationRewardReq`, `AbilityBadgePageRewardReq`, and `reconcile.py` after re-importing a `.rzsave` |
| **Co-op games (`#16`) / Photo wall (`#17`) / Rankings (`#18`)** | Partial | Test 2-player co-op rooms, photo wall upload/thumb serving, and challenge/abyss rankings |
| **English UI after CN patch (`#19`) / Multiplayer (`#20`) / Online 2nd PC (`#21`)** | Partial | Verify English string coverage and 2-PC LAN/online join via `setup_client.ps1` |

### Hard Constraints for Future Sessions
- **Pure vanilla public repo:** Keep `Rozefield` (`H:\Backup\Overfield Archive\Server` + `H:\Backup\Overfield Archive\Game`) strictly pure vanilla preservation. **Overfield Builder** lives in its own separate repository (**https://github.com/Erorodata/HikariEngine**, local workspace `H:\Backup\Tools\Builder`) and must never be mixed into `Rozefield`.
- **Always run `devtools/progress.py` before every push** so `docs/progress.png`, `docs/progress.svg`, `docs/PROGRESS.md`, and `README.md` stay in sync.
- **Never combine unrelated items in `Overfield Backup.exe`** and always preserve the strict `0 = no tick` rule.

---

## 9. Review of Builds 50–109 (Build 110)
- **Data the server needs ships with it.** `server/data/` is not part of a server copy (it is extracted from the client). Files Rozefield made from captures now live in `server/game/`: `scene_layout.json`, `dungeon_rewards_observed.json`, `global_ids.json`. Without the layout a host had no chest list, which is why opened chests kept showing closed (issues 40, 45 treated the symptom).
- **Global only.** `data-merged` adds China-only rows. Lists shown to players (events, Battle Pass, banners, map flags) use `game.data.is_global()`; "pick the newest" chose a China-only Pass.
- **No values in code.** Rewards, formulas and ids are in packs: `world.json` (`field_chests`, `field_kill_drops`, `resource_stage_qty`, `rift_rewards`, `collection_scene_codes`), `gacha.json` (`first_recruit`), `progression.json` (`new_player_look`, `parasol_tool`), `events.json` (`parttime_group_order`, `one_season_types`), `coop.json` (`snakes_ladders`).
- **QOL is a switch, official is the reference.** Every non-official change is in `packs/official/systems/qol.json`. Switches marked `patch` change the client patch too: `devtools/build_rozefield_patch.py` reads the same file, so rebuild the patch after changing one. The old `hidden_chest_unowned_items` switch was removed in Build 135: hidden chests now give their official item (captured, else the guide list).
- **Check fixes with the log, not by reading code.** `devtools/replay_log.py <server.log> <player>` replays a session on a fresh account and lists every reply that was not OK.
- **Public docs stay anonymous.** No account names or UIDs (use "an archived account").

## 10. After the Shutdown: Everything Available (Build 111)
- **Banners and events are switches in `qol.json`** (`permanent_banners`, `permanent_events`). On: every row of the merged tables (Global + China-only) is open, sent without times. The patch builder removes the same rows' dates from the game's tables; both are needed for "no countdown".
- **One banner per salvager:** reruns and China-only copies of a featured salvager are dropped (the Global banner wins, else the first run).
- **Battle Pass is one season at a time in the game** (`OnOpenBattlePass` takes no season, `IsBuyBattlePass` is static), so all seasons at once would overlap. Seasons run as a chain instead (`events._passes`). Turntables open per event (`OnOpenActivityTurntable(ActivityData)`), so all of them are listed.
- **Plaza stages** (`SceneTheme` table: 10 full stages) are chosen by the game by date for every channel; a stage per channel needs a client hook (SceneThemeSwitcher / `UpdateSceneTheme`), not built yet.

## 11. GitHub Progress Table Date-Rollover Rules (`README.md`)
When updating the `Rozefield progress` table in `README.md` on a push:
1. **Same day** (`new_date == current_date`): Keep `Before` unchanged; only update `Now` (or `On-going` if in 3-column mode).
2. **Next day (`+1 day`)**: Show 3 date columns: **`Before` | `Latest` | `On-going`** (previous `Before` stays, yesterday's `Now` becomes `Latest`, today becomes `On-going`).
3. **Gap of 2+ days (`>= +2 days`)**: Collapse back to 2 date columns — the previous `Now` (or `On-going`) becomes the new **`Before`**, and the new date becomes **`Now`**.
