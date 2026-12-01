# Gameplay not built yet

Everything the game can ask for that Rozefield does not do (yet), or does only with a guess.
Kept up to date with every build; the capture rows that would fix each line are in
[OFFICIAL_CAPTURE_CHECKLIST.md](OFFICIAL_CAPTURE_CHECKLIST.md) (`#` column).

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
| Astral Atlas boxes: 22 "Gain [X]" boxes from the game files (Build 142), 10 more from captures (page 1 boxes 5, 24, 28, 29, 31, 34, 35, 38, 39, 40); about 150 ability / map / blessing boxes and 14 "Gain" boxes whose name matches no item exactly (e.g. 1:4 Mining Pick, 3 x "Starstone" where the item is "Starstones") | Nothing (logged `[atlas]`; no estimate) | 1 |
| Astral Atlas page reward | Starstone | 2 |
| Dye: the colour of a random dye (401), guaranteed 5/5 included | Random, not official: made by the client's dye shader from the pattern (pictureId + 64 params), not in the game tables or captures; needs the shader decoded from the client bundles. Fixed dyes (402-470) are official (dyestuff.DyeData) | 1 |
| Area level-up | **Official** (game reward pool 3 + map + area + step per level, Build 137; capture area 2008 Lv 2 matches) | 4 |
| Exploration reward | **Official** (`100×` currency `109` via `ExploreRewardReq`, Build 83) | 5 |
| Rift (exploration break) reward | **Official** (`150` EXP, `240` currency `109`, `2,288` Gold for 8h `103` scaled by duration + Captain bonus, Build 98) | 6, 7 |
| Treasure handbook rewards | Starstone | 9 |
| Sequence star / task rewards | Starstone, Gold (task rewards match `RewardID`) | 10 |
| Digging | **Game files** (Treasure.CollectionID pool: Ordinary map 30 Starstones; Advanced map an Ordinary map + 30 Starstones; Build 137; no capture yet) | 11 |
| Field chest amounts | Small chests **official** (13 samples, `world.json field_chests.small`); hidden chests and all Sequence chests **official** (game reward pools, Build 136); big chests estimated | 12 |
| Gomoku (AI and online) | Gold | 14, 15 |
| Mini-game rewards | Starstone | 16 |
| Recruit bonus items for R, and a repeat SSR at 5 stars | Estimate | 17 |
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
