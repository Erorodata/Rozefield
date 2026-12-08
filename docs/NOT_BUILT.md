# Gameplay not built yet

Everything the game can ask for that Rozefield does not do (yet), or does only with a guess.
Kept up to date with every build; the capture rows that would fix each line are in
[OFFICIAL_CAPTURE_CHECKLIST.md](OFFICIAL_CAPTURE_CHECKLIST.md) (`#` column).
For the full audited list of build-vs-official ID, reward, formula, and config discrepancies against `H:\Backup\Tools\Table of Infomations`, agents MUST read [data_management.md](data_management.md).

## Not built (the game gets "failed" or nothing happens)

| Feature | What happens now | Capture row |
|---|---|---|
| Photo share: buy an upload slot, copy an outfit dye | Accepted, nothing happens | 29 |
| Selector banners (8000-8002 footage selectors, 9000 / 9001 Salvager selectors: pick a featured item, 50% per SSR, guaranteed within 70, banner closes once obtained) | Not listed; their table rows have no pull pools, so a pull would fail | — |
| Rota Featured (4000) wishlist: +5% for wishlisted items, +5% more after each 10-pull without one | Pulls are uniform over the banner's pools; the wishlist is ignored | — |
| Plaza theme stage per channel (Ch 2 Spring Festival, Ch 3 Sakura, Ch 4 Ferris Wheel, Ch 5 Cake, Ch 6 Band Recruit, Ch 7 Half-Anniversary, Ch 8 Halloween, Ch 9 Christmas, Ch 10 Christmas 2.0, Ch 11 Hot Pot) | The game picks the stage itself, by date, the same for every channel; needs a hook in the game client that picks it by channel. Ch 2–12 show placed decorations for now | — |
| New story content made with Overfield Builder | Server side ready (content packs); the game-side files (dialogue, NPC spots, areas) need the Builder | — |

## Built, but amounts are estimates

| Feature | Estimate now | Capture row |
|---|---|---|
| Astral Atlas boxes: **55/55** "Gain / Obtained [X]" boxes from the game files (Build 148, via canonical `string_simplified.json` + nested-bracket & furniture disambiguation), 10 more from captures (page 1 boxes 5, 24, 28, 29, 31, 34, 35, 38, 39, 40); about 133 ability / map / blessing boxes have no item link in game files | Nothing (logged `[atlas]`; no estimate) | 1 |
| Astral Atlas page reward | **Official game files** (`StoneAreaData.RewardTextID` -> `StringMoonStoneText`: `Exclusive Ticket (110) × 10` for all 8/8 pages via `atlas.page_rewards()`, gated by `StoneAreaData.UnlockCount`) | — |
| Area level-up | **Official** (game reward pool 3 + map + area + step per level, Build 137; capture area 2008 Lv 2 matches) | 4 |
| Exploration reward | **Official** (`100×` currency `109` via `ExploreRewardReq`, Build 83; `Explore_ProcessIng_MaxCount = 1` enforced in Build 148) | 5 |
| Rift (exploration break) reward | **Official** (`150` EXP, `240` currency `109`, `2,288` Gold for 8h `103` scaled by duration + Captain bonus, Build 98; Vitality entry costs enforced in Build 148) | 6, 7 |
| Treasure handbook rewards | Starstone | 9 |
| Sequence star / task rewards | Starstone, Gold (task rewards match `RewardID`) | 10 |
| Digging | **Game files** (`Treasure.CollectionID` maps + `Shovel.CollectionID` fallback + equipped shovel success rate `50%/80%/100%` + map consumption, Build 148) | 11 |
| Field chest amounts | **Capture-supported link** (normal field chests linked by box-ID prefix to `WorldLevelPool 1012010..1522010`; the chest -> pool link is not in the game files, Table of Infomations 07/01 `[MISSING]`; 23/23 official opens 2026-11-30..12-02 fit; pool contents themselves are game files with `CollectionTreasureBox.RelateID` 4h refresh & `Treasure_Armor_Rarity = 10` pity, Build 148; hidden chests & Sequence chests Build 136; `122/122` live resource dungeon stages linked to `40xxxxx` `RewardPool`s, Build 148) | 12 |
| Riddle / challenge / field battle chests | **Game-file pools, capture-supported link** (Build 149): riddle & challenge chest 2001 -> `WorldLevelPool 1014010` / `1015010` (175 EXP + 10 Starstones, 1/1 + 1/1 official), repeat 2002 -> `1014020` / `1015020` (Gold bracket, never captured), field battle / flag chest -> `1016010..1016016` (40 Gold + 1-2 weapons, 6/6 official); per-group chances for battle chests are capture-only (`reward_pools.dynamic_group_chance`) | — |
| Normal field chest group chances | **Capture-only** (`field_chests.explore_group_chance`: armor 68% / 10%, weapon 30%, materials 65% / 25%, fitted on 117 official opens); the game files hold no drop chance per group | — |
| Gold in level-bracket groups | **Game files + captures** (Build 149): the row for the player's level bracket (`1000001` / `1000002`: 10 / 20 / 30 / 40 Gold), never the extra 50..90 rows (29/29 official opens) | — |
| Recruit R result Skin Coupons | `107 x10` for an R imprint/Salvager is not confirmed (no R result in any capture; SR/SSR extras 270/270 match) | 17 |
| Gomoku (AI and online) | Gold | 14, 15 |
| Mini-game rewards | Starstone | 16 |
| Recruit bonus items for R, and a repeat SSR at 5 stars | **Official game files** (`globalconfig.json` IDs `1500..1514`: `111:40` repeat 5★ SSR, `112:1` R/N, Build 148) | 17 |
| Event rewards (recall, sandbag; regular, invite and gift now read from game tables) | 20 Starstones | 18 |
| Wish Stone income, Moon Points per activity | **Official** (`MOON_POINTS 5/10/20/25`, `DailyTaskExchangeReq` Wish Stone `125`, Build 83) | 20, 21 |

## Built from the game's tables / protocol, never compared with official

Rifts with friends (join / `IntervalJoinReq`), moon spots, voice regions, room decor, pop emoji, clap (high five), vehicle seats, event sandbag hits, wish text, restaurant mini-game, co-op invite / dismiss, beacon ready, Boss Rush. (Abyss Rating Rewards, Dye `OutfitColorantSelectRsp`, and `IntervalRewardReq` were compared & fixed against 2026-11-29 captures.)

## Isolated (Dev-Unfinished in Official Client)

| Feature | Reason |
|---|---|
| **Scene 6 (Cake Night)** | Confirmed dev-unfinished in official game tables (`0` dungeons, `0` flags, `0` layout); isolated in `docs/checklist.json` |
| **Scene 1000** | Unreleased placeholder scene; kept hidden in `overfield_native.dll` so DLC Fields (`1001/1002/1003`) stay intact |

## Not planned

| Feature | Why |
|---|---|
| Shop top-up / payment | Real money |
| Month card daily reward | Only exists after a real-money purchase |
| Koi event item use | Counts real-money payments |
| Report a player | Not used on a private server |
| GM code redeem | Replaced by the server owner's codes (`save/codes.json`) |

## Built from the CN tables (not official Global)

| Feature | Source |
|---|---|
| Scene 4 field hidden chests (24 pools `1604001..1604016`, `1604101..1604108`) | Global client has `999999999` stubs; the CN v1.1.12 client's pools are used (`devtools/merge_cn_config.py`). CN-ported, not Global official |
