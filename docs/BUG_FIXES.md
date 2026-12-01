# Bug fixes, Build 1 to 143

Every bug fixed in Rozefield, oldest first. Sources: git history (Builds 1–34 predate build numbers, so they are listed by date and commit), [CHANGELOG.md](CHANGELOG.md) (Builds 35–143) and [TEST_ISSUES.md](TEST_ISSUES.md) (`#` column). Keep this file updated with every build.

## Builds 1–34 (before build numbers)

| Date | Commit | Bug | Fix | # |
|---|---|---|---|---|
| 2026-11-24 | 2479c83 | Client setup stopped when the hosts file was locked | Retries, then skips | |
| 2026-11-24 | 70aec0f | Login stub opened the wrong pipe name | Pipe name is `quickpc` + game name | |
| 2026-11-24 | 2e44e87 | Login stub could not find the game's pipe | Finds the `quickpc<pid>` pipe by listing pipes | |
| 2026-11-24 | f7a0b5b | CN patch replaced Global UI art with Chinese baked text | Global UI art kept | |
| 2026-11-24 | 2f98467 | CN patch overwrote Global bundles | Ships renamed copies instead | |
| 2026-11-24 | 040499e | Setup redirected the Steam install away from official | Default target is the backup copy; hosts redirect optional | |
| 2026-11-24 | ed8eb52 | Client setup `-Hosts` switch clashed with `$hosts` | Switch renamed | |
| 2026-11-24 | c04cf8d | .bat files picked a Python with no UnityPy wheels (3.15) | Prefer Python 3.13 / 3.12 | |
| 2026-11-24 | 8a34d6a | CN rows that reuse a Global UI key showed Chinese UI | Those CN rows skipped; CN-only labels translated | |
| 2026-11-24 | 8a34d6a | Chat echoed back to the sender | No echo | |
| 2026-11-24 | 8a34d6a | Friends, mail and energy status handlers lost in an earlier edit | Restored | |
| 2026-11-24 | e73f89f | Player-level condition used the wrong number | `PlayerLv` = 36 | |
| 2026-11-25 | cf80c7a | Game refused the login key (non-digit characters) | Key sent as digits (`@0@<key>@`) | |
| 2026-11-25 | 8c09ebf | Backup copy fell back to the official servers while they were up | Firewall rule keeps it off them | |
| 2026-11-25 | 5648e22 | Firewall rule could fail silently | Setup needs Administrator and reports a failed rule | |
| 2026-11-25 | 97a140a | PowerShell split the firewall address list | `netsh` arguments quoted | |
| 2026-11-25 | ef42b98 | Logins with the older token key format failed | Both formats (`#` and `@0@`) accepted | |
| 2026-11-25 | ac22c14 | Collected collectibles came back | Kept per scene and in the handbook list | |
| 2026-11-25 | ac22c14 | Passwords written to the log | No longer logged | |
| 2026-11-25 | 45d7763 | Backup watch mode lost sync when joining mid-stream | Frame sync on known ids, next header confirmed, lost packets skipped | |
| 2026-11-25 | 9fc8ce5 | Backup "Open game" could be bypassed by Steam / the game's server lookup | Game starts unchanged; connection taken over after login | |
| 2026-11-25 | dd7eed8 | Stories not in any chapter were pushed as the main quest | Optional, never pushed; ones auto-accepted by older builds dropped | |
| 2026-11-25 | 8d40ec6 | Investigator chapter (10009) missing from the story screen | Put back with the two chapter-4 side stories | |
| 2026-11-25 | 5928a09 | Game did not finish its login set-up | Login notices in the official order (stickers, actions, events, wishing tree, chat history) | |
| 2026-11-25 | 5928a09 | No reconnect after a server restart; unclean stop | Reconnect after restart; clean stop | |
| 2026-11-25 | f73fcb0 | Player spawned at another map's coordinates | Position kept per map / garden | |
| 2026-11-25 | 0feeead | Exploration areas looked up by wrong ids | Looked up by their real ids | |
| 2026-11-25 | b3e6fea | Re-import wiped world progress; maps got other maps' dungeons | World data kept on re-import; each map gets only its own dungeons | |
| 2026-11-25 | f10a4ed | Rozefield copy flickered on a second screen | Official game's window settings copied at start | |
| 2026-11-25 | 71aaa41 | Decoration counts wrong | Bag keeps owned total; `furnitureItemInfo` = pieces in use | |
| 2026-11-25 | 09daf95 | Gathering ignored daily limits and lucky gathers | `GatherRule` daily limits, lucky row, field haul kept until back at the plaza | 14 |
| 2026-11-25 | 6c82714 | Placed characters lost the furniture they sit on | Seat kept and sent in the plaza scene data | |
| 2026-11-25 | cdc31db | Talk option did nothing, step stayed 0/1 | Step accepted by scene resource id | 16 |
| 2026-11-25 | 89be88e | Dialogue played and started over | Step accepted by its own condition id | 17 |
| 2026-11-25 | 9c41a28 | Story "Claim reward": no popup | Reply carries the story's last quest | 18 |
| 2026-11-25 | 76a0eb6 | Log Out reconnected to the same account | Reply reason `LOGOUT` | 1 |
| 2026-11-25 | 30ff213 | First login placed the player at random | Login at the official Rota Plaza spawn | 3 |
| 2026-11-25 | ba54f78 | After login part of the data stopped loading (handbook, Boss Rush, manuals) | Login data always carries daily task, buffs, questionnaire, quest bonus parts | 2 |
| 2026-11-25 | ba54f78 | Plaza stopped loading with placed characters | Placed-character outfits in the official format (with dye) | 5 |
| 2026-11-25 | 49fa70c | Decoration count moved by 2 per piece | Change notice is a delta | 7 |
| 2026-11-25 | 49fa70c | Story battle marker missing; story did not continue | Markers follow the quest step | 19 |
| 2026-11-25 | 49fa70c | Furniture instrument: no Play button | Returns the furniture's item id | 10 |
| 2026-11-25 | 49fa70c | Map travel put the player at the wrong place | Official entry point of the map | |
| 2026-11-25 | 26ccaf2 | Seasonal plaza stage could appear | Seasonal rows' dates cleared in the patch | 9 |
| 2026-11-25 | 431dc84 | Placed character never appeared; removed one stayed | `GardenPlaceCharacterNotice` on place and remove | 6 |
| 2026-11-25 | 5746a27 | Channel 1 showed the plaza you came from | Empty garden data for public channels | 8 |
| 2026-11-26 | 90e58fb | Each decoration piece counted twice | No `FurnitureItemChangeNotice` on place / put away; official update / remove notices | 7 |
| 2026-11-26 | 82f8db2 | Event furniture in the home plaza; random entry points | Event furniture group off; plaza / Sequence spawn rules (39 official start points) | 8, 13 |
| 2026-11-26 | 30a84c4 | Building blocks not in the shop | Official pool item index, rotating slots, limits reset | 20 |
| 2026-11-26 | 30a84c4 | Chat messages not kept | World + channel history saved and sent on entering | 12 |
| 2026-11-26 | 30a84c4 | Dye did not use up colorants | 1 colorant per dye with a bag update | 21 |
| 2026-11-26 | 30a84c4 | Quest steps for gold / vitality / energy spent, Sequence passed, garden like, new friend, interaction item never completed | Counted from play | 22 |
| 2026-11-26 | 30a84c4 | Likes went to your own garden | Go to the visited garden | |
| 2026-11-26 | 17e413e | Photo wall pictures never loaded | Pictures served | 23 |
| 2026-11-26 | 17e413e | Field completion % never moved | Computed per map (matches official on 7 maps) | 24 |
| 2026-11-26 | 17e413e | Handbook / achievement screens did not change after claiming | Archived answer plus new play | 25 |
| 2026-11-26 | 17e413e | Friends could not gift from the wish list | Wish list gifting | 26 |
| 2026-11-26 | 17e413e | Friends on other PCs could not join | Per-client server address, friend setup | 27 |
| 2026-11-26 | 120b324 | Co-op invites did nothing; only 2 + 1 layouts | Invite notice; all 10 + 10 layouts | 28 |
| 2026-11-26 | 5dba6c7 | Backups kept login and device details | Left out; dropped from older backups on import | |
| 2026-11-26 | a1fb433 | Login window looked for game files in the wrong place | Paths from the game folder | |
| 2026-11-26 | 46c7e8f | HTTP log lines coloured as logins | Coloured correctly | |
| 2026-11-26 | ba74960 | Rename step missed credit and settings carry-over | Carried over | |
| 2026-11-26 | ba6b909 | Every account could use GM commands from chat | GM only from the panel and server console | |
| 2026-11-26 | 88359da | Failed first start only said "exit code 1" | Output to `start_errors.log`, shown in the live log; packages one by one | |
| 2026-11-26 | a536bf4 | Server without game data exited | Waits for the data | |
| 2026-11-26 | c3a98ea | Link hid the local server; with no server the game said "Failed to download resources" | Link steps aside for a local server; serves the game's own files | |
| 2026-11-26 | 71816ed | Setup opened by itself on first start | Opens only from the sidebar | |

## Builds 35–143

| Build | Bug | Fix | # |
|---|---|---|---|
| 36 | playit.gg tunnel creation failed on one request format; UDP tunnel not flagged | Both formats tried; UDP tunnel warned | |
| 37 | Prologue "Access Area Terminal" never completed | Any terminal visit counts | 29 |
| 37 | Tutorial "add a salvager" with no new salvager | First recruit brings a new salvager | 30 |
| 38 | Server failed to start when the game started first | Link port serves HTTP and game connections itself | |
| 39 | A server left running from an earlier start; second Start possible while starting | Panel stops the old one (pid file); no second Start | |
| 42 | Prologue "Unlock Double Jump via Astral Atlas" never completed | Box costs its moonstone and pays Double Jump (page 1 box 31); steps re-checked after every action; repair at login | 31 |
| 42 | Quest updates sent with no change | Sent only on real changes | |
| 42 | `start_errors.log` filled with UnicodeEncodeError | UTF-8 log output | 33 |
| 42 | "No port could be opened"; game connected to an older server | Panel asks before stopping the older copy | 32 |
| 45 | Limited banners gave imprints 11210–11450 | Not on limited banners (official 0 in 180 pulls) | |
| 46 | Game closed ~25 s into Sequence Lakeheart Isle (11106) | Entry lists its chests; chests along the way separate from the final chest | 15 |
| 47 | Sequence hidden chest flow wrong; "final chest opened" notice in Sequences | Hidden chest opened once for good, shown on the dungeon list; notice only in resource dungeons | |
| 48 | "You can accept new quests here" tutorial stuck after a story reward | Next story starts only from Accept Quest; older auto-started stories reset | 34 |
| 49 | Missing or wrong replies and notices versus official captures | All fixed (level / EXP notice, proficiency, emoji, battle EXP, flag removal, Sequence tasks, monster death echo, 4 h chest refresh, Abyss season id) | 35 |
| 49 | Character achievement badge and reward steps mixed up | Counts, badges and steps sent separately; steps need enough badges | 36 |
| 50 | `CollectMoonReq` sent an extra `DailyTaskUpdateNotice`; `GetCollectMoonInfoReq` lacked `emotionMoons` | As official | |
| 50 | `ChangeNickNameReq` lacked `items`; `GetArchiveInfoReq` lacked `value`; `DungeonViewReq` lacked `taskDataLst` | Added | |
| 50 | Co-op dismiss / beacon sent no notice | `MPTeamDismissNotice`, `MPTeamBeaconNotice` | |
| 51 | New salvagers missing until relog | Included in `PackNotice` | 37 |
| 51 | World Challenges never ended, no reward | `state='Finish'`, `star=3`, reward chest | 38 |
| 51 | Daily regular event claim failed after Day 1 | Claim key includes the date | 39 |
| 51 | Archived opened chests showed closed; red chests dropped coins | Opened chests sent Open; red chests 2 gear + 20 Starstones | 40 |
| 51 | Duplicate Battle Pass / Turntable; new players missing Fei avatar and wallpaper | One active season; defaults 41101 / 8000 / 7000 | 41 |
| 51 | Placed plaza character did not change outfit | Broadcast on outfit change | 42 |
| 51 | `ConnectionResetError` in the HTTP download drain | Handled | |
| 52 | Scenic Spots did not complete, blocked the story | Finish without `battle_state='Finish'` | 43 |
| 52 | Riddle reward box did not spawn | `state='Finish'` and present box | 44 |
| 52 | Claimed field chest showed closed again | `type='ETreasureBoxType_Normal'` on opened chests | 45 |
| 52 | Atlas achievement 551xxxxx gave map 1 moonstone | Map from `StoneRewardQuestData` -> `StoneAreaData` | 46 |
| 52 | Plaza character dye wrong or reverted; new salvagers missing outfits and dye slot | Saved dye colours sent; default outfits pushed; slot 0 original, slot 1 dyeable | 47 |
| 52 | Both optional quest branches marked finished | Only solved conditions finished | 48 |
| 58 | Fitting Room "Umbrella updated." / "Fishing Rod updated." toast shown 9 times | Only changed fields returned | |
| 59 | Practical Fishing Rod (1006004) not shown / equippable | Missing icon replaced in the patch | |
| 62 | Steam OverField and Rozefield could not run together (`Setting.es3` lock, Settings crash, start freeze) | Plugin isolates the save folder; delete guarded | |
| 64–66 | Friendship's Weight + Vehicle could not be used together | Plugin bypass of the sit check in every path | |
| 68 | Quest 100053 / story 1000005 OR-branches never completed | Condition sets OR across, AND within | |
| 68 | Pulled salvagers missing `OrnID` accessories | Granted, equipped and pushed | |
| 68 | Chat and plaza warp possible during the tutorial | Locked in scene 100; Level 2 guaranteed on exit | |
| 70 | Tutorial `F Leave` pinwheel spun forever | Leaving scene 100 allowed once the tutorial is recorded | |
| 72 | Plugin v0.7.0 Harmony load error | Each patch group loaded separately | |
| 72 | Bought gathering tools did not unlock on the Tools bar | Auto-equipped into empty slots | |
| 72 | `CollectionRewardReq` returned FAIL on claimed rewards | Returns `Reward` status | |
| 73 | Unindexed field chests had no 4 h countdown, stayed inactive | Countdown and state fixed | |
| 73 | Astral Atlas unlock items not kept | Saved to `unlock_functions` | |
| 74 | Umbrella glider and Double Jump did not activate mid-session | `PlayerUnlockFunctionNotice` on every unlock item; default umbrella 4050 | |
| 75 | Parasol tool clashed with Shovel and Bug Net | Own weapon type 23 and button 2009; Shovel restored | |
| 76 | Day / Night clock (F9) did not work | Reads the time line directly | |
| 76 | Parasol Etiquette icon and umbrella mesh wrong | Icon 2009 added; equipped umbrella attached | |
| 77 | Laplace Tree / Star Sigil quests never counted | `StoneRewardQuestData` indexed; `AbilityBadgeListReq` answered; collect events per type; scene id on chest events | |
| 77 | Black screen in Build 76 | Initial notices cleared; clock waits for the HUD; hooks removed during scene load; icon atlas fixed | |
| 77 | Parasol prefab path wrong | YooAsset path fixed | |
| 79 | Pulled salvagers had no starter weapon | Weapon sent in `PackNotice` | |
| 79 | Removed outfit pieces re-equipped | Cleared on preset update | |
| 79 | Scenic Spots pushed unrelated quests | Fire `CollectScenic12` instead of `FinishMission` | |
| 80 | Scenic Spot quests (e.g. 11000741) did not complete | Fire both `FinishMission` and `CollectScenic12`, not the untyped report | |
| 81 | Multi-branch optional quests did not complete | Fixed | |
| 81 | Parasol jitter | Moved to LateUpdate | |
| 84 | Sequence hidden chests empty | Map unlock items given (replaced in Build 136) | |
| 86 | Scene 2 (Behaim) and Scene 3 (Garden Night) ids swapped | Swapped back | |
| 88 | Garden / channel data leaked between players | Owner and empty-channel isolation | |
| 93 | Channels 2–12 showed no decorations; channel 1 not a clean default | Garden data schema fixed; empty default for channel 1 | 49 |
| 93 | Abyss: dyed outfits missing, team inside the pillar | Full character data with dye; arena floor start (team 2 later by #100) | 51 |
| 93 | Campfire did not spawn; instruments did not open Play | Campfire notices; temporary furniture on channels 1–12; 64-bit ids; stop-note reply | 53 |
| 93 | Collectibles, files, tapes, data missing from the official backup | Union of record, owned items and per-scene collections | 55 |
| 94 | Overfield Capture split packets wrong | `[2B hl][PacketHead][body]` framing, TCP reassembly | |
| 94 | Other players' instruments could not be played | Fixed | |
| 95 | Own instruments could not be placed / picked up on public channels; wrong stop-note format | Allowed; format fixed | |
| 96 | Overfield Capture lost packets | 32 MB queue, PacketHead resync, flow recycling, gap counter | |
| 97 | Overfield Capture UI mojibake, not DPI-aware | Fixed | |
| 98 | Team Exploration gave Vitality | Official EXP / Feline Token / Gold rewards | 56 |
| 100 | Login NRE (`UID 000000`, `AchieveConfigure[10090011]`) | Synthetic quest 9001 removed | |
| 100 | Behaim Reverse (Scene 4) `UNAVAILABLE`; DLC fields lost | Scene 4 unlocked alone | 50 |
| 101 | Abyss start inside the pillar | Arena floor start points | 51 |
| 101 | Abyss Rating Rewards stuck In Progress | Quest entries updated with `QuestNotice` (real cause fixed by #99) | 52 |
| 101 | Random events refilled Common tasks | Refill Rare -> Common | 57 |
| 102 | Dye menu missing after picking a dye bottle | Official `OutfitColorantSelectRsp` shapes | 54 |
| 103 | Backup showed Crystal Ball / Hot Pot / Orison School "Not open" | Longer timeout, retry, map marked Saved on scene data | 59 |
| 104–107 | Backup showed 100% with empty categories | 40 separate tiles; zero is no tick | 60 |
| 106 | Imported accounts: claimed collectibles still on maps, failed on claim | `reconcile.py` on import and login | 61 |
| 108 | Backup window could not resize or go fullscreen; subtitle overlapped status | Resize, maximize, F11, layout fixed | 63 |
| 109 | Backup showed 0 Life Tools, Vehicles, Plaza Furniture; no hidden chests | Parsers fixed; columns added | 62 |
| 110 | Opened chests showed closed after re-entering (no layout on hosts without `data/`) | Layout shipped with the server | 64 |
| 110 | Wrong Battle Pass; 24 banners listed | Only Global rows; banners while open | 65 |
| 110 | Unplayed branch of quest 100053 disappeared | Both conditions Finish as official | 66 |
| 110 | Handbook unlock paid nothing | 1000 Gold as official | |
| 110 | Claimed collectibles not shown as claimed | Shown | |
| 110 | Login stopped when a DLC handler failed | Core handler answers | 67 |
| 112 | Astral Key boxes stayed locked after Double Jump | Unlock achievements sent once met | 68 |
| 113 | Rerun banners and events listed several times | One per salvager / name / art, one per event config | |
| 113 | Banner salvager wrong on 9 China-only reruns | Read from the pull pool | |
| 116 | Plaza stage rotation never changed | Rows no longer overlap | 69 |
| 116 | Halloween furniture on public channel 1 | Every item of the group off | 70 |
| 119 | Water Bottle and Fishing Rod locked after buying | `CharacterAppearanceUpdateNotice`; new characters get the tools | 71 |
| 119 | Older accounts lost Double Jump | Key with an active box sent as met | 72 |
| 119 | World Challenge reward box green | Red on first clear, green on repeats | 73 |
| 119 | Dropped connections logged a traceback | No traceback | |
| 120 | `playitd.exe` kept running after Stop / closing the panel | Ended on Stop, tied to the server; panel always ends | 76 |
| 121 | Dozens of `playitd.exe` running | playit.gg removed; leftovers ended at start | 78 |
| 122 | Gear sent with the copy number as item number | `itemId` is the item number | 79 |
| 122 | Time of day stuck between 00:00 and 06:00 | Official formula | 80 |
| 122 | Weather forecast empty | Forecast sent | 81 |
| 122 | Exploration fatigue: chests lowered the chest rate; kills always 1% | As official | 82 |
| 122 | Co-op beacon not shown to others | Sent to the scene | 83 |
| 122 | EXP message at the top level | Not sent | 84 |
| 123 | Penguin Costume missing from the Toy Costume shop | Slot 7 added | 89 |
| 123 | Event dungeons unreachable | Opened, allowed while the plaza shows their stage | 74 |
| 123 | No fireworks | Nightly fireworks | 90 |
| 123 | Only one Wishing Tree open | All 65 open | 91 |
| 123 | Accounts kept damage from earlier bugs | Account repairs at login, `/fixme`, panel button | 92 |
| 123 | Atlas login repair gave 2 weapons at every login since Build 42 | Counted as weapons; extra copies removed | 92 |
| 123 | "Own item" steps did not count weapons, armor, imprints, pets | Counted by copies | |
| 124 | Friendship's Weight could not be obtained | Camellia Moon Memories Shop as a Shop tab | 88 |
| 127 | DLC loading lines never reached the console / log | Kept and written once logging starts | |
| 128 | Folder argument `"C:\dir\"` broke `--dlc-dir` / `--packs-dir` | Argument split back; missing folders logged | |
| 129 | Login window failed in renamed game copies and closed the game | Names taken from its own folder | |
| 129 | Instance login requests went to the main server; addresses pointed at 127.0.0.1 | Routed by arrival address; player's address passed | |
| 130 | Limited banner gave the non-featured SSR at 70 and reset the count | Limited rules: 50% per SSR, featured within 70, shared count | 96 |
| 130 | Standard UP banner SSRs from a missing pool | Standard SSRs with featured at 6x | 96 |
| 130 | Banners shared one rule set (Beginner, Standard 300 pick, Footage) | Each banner by its own table row and Details text | 97 |
| 131 | Quest reward claims failed; Part-Time slot not refilled (since Build 110) | Missing import fixed; all code checked | 98 |
| 131 | Abyss clears never saved; Rating Rewards claimable any time | Saved on `DungeonFinishReq`; time = both teams; claim only when reached | 99 |
| 131 | Abyss team 2 in the wrong place | Official start points | 100 |
| 132 | Part-Time Job tasks all grey 1x | Tiers from `DayFiveQuestBonus1..3` | 101 |
| 133 | Part-Time tiers drawn by weight; stopped at 18 tasks | Official board and refill order | 101 |
| 135 | Field chests stuck opened (saves before Build 76) | Normal chests reset every 4 h; saves repaired | 102 |
| 135 | Crescent Stones replaced in hidden chests (Build 84 QOL) | Restored | 102 |
| 136 | Hidden and Sequence chests paid estimates or wrong items | Each chest pays its own `reward.json` pool | 102 |
| 137 | Area level-up paid a fixed 1000 Gold + 300 EXP + 10 Starstones | Each area and level's own pool | |
| 137 | Digging paid an estimate | Dug map's own pool | |
| 142 | Part-Time Job board stuck at 4 tasks | Filled back to 5 at login and after every claim | 103 |
| 142 | Dye: palette reset on every select; discard saved the dye; guarantee count never cycled | Pattern per outfit; discard saves nothing; count 1..5 then guaranteed | 104 |
| 142 | Character achievements: rewards open before badges; battles not counted | Won battles counted; badges out of GM `/all`; badge counts repaired | 105 |
| 142 | Area Terminal tasks never moved | Counted from `area.AreaRelationData` | 106 |
| 142 | Laplace Tree Woodcutting gave no Lumber Axe; boxes paid 2000 Gold | Boxes pay their game-file text, else capture, else nothing; tools given to active boxes | 107 |
| 142 | Atlas box cost and Double Jump key check read the wrong page row | Page -> `StoneAreaData.UnlockID` | 107 |
| 143 | Guaranteed dye repeated a made-up colour | Removed (not official) | 104 |
| 143 | Atlas "Starstone" matched "Starstones" (not exact) | Exact names only | 107 |
| 143 | Area Terminal collectibles picked by an id range | `CollectionItem` table | 106 |
| 143 | Only White and Black dyes had their colour | All 69 fixed dyes from `dyestuff.DyeData` | 104 |

## Reported, not fixed

| # | Report | Status |
|---|---|---|
| 4 | UID stayed the old one after switching accounts | Checked in game: changes with the account (no code change) |
| 11 | Channel change kept position / could not change channel | Checked in game: works (no code change) |
| 58 | Monster-kill achievement at 50/50 after a few kills | Verified correct (+1 per kill) |
| 75 | Mouse wheel zooms the camera while chat is open | Open: needs a client patch |
| 77 | Game looks frozen after collecting with the UI hidden (F12) | Open: waiting for test |
| 85 | Dungeon monsters hardly ever drop loot | Open: needs a drop table from captures |
| 86 | No rain | Open: needs a rain schedule |
| 87 | Phone cases show a question mark | Official game issue (no pictures in any client) |
| 93 | Season out of step with official? | Matches official |
| 94 | Quest tracker shows two "(Optional)" steps | Official behaviour |
| 95 | Items already bought on a new account | GM test account owns them |
