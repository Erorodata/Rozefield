# Bug fixes, Build 1 to 144

Every bug fixed in Rozefield, oldest first. Sources: git history (Builds 1–34 predate build numbers, so they are listed by date and commit), [CHANGELOG.md](CHANGELOG.md) (Builds 35–143) and [TEST_ISSUES.md](TEST_ISSUES.md) (`#` column). Keep this file updated with every build.

**Cross-check (2026-12-01, rule: game files decide, captures fill only what the game files don't hold).** Source: *Game files* = the client's data tables; *Capture* = official traffic; *Client protocol only* = the message exists in the official client but no capture shows it; *Owner QOL* = a change the owner asked for, not official; *Tool* = Rozefield's own apps, setup, patch or plugin; *None (made up)* = no source. Cross-check: ✓ matches, ✓ re-checked 12-01 (looked up again today), ⚠ only partly sourced, ✗ wrong or made up (fixed in Build 144 or open).

## Builds 1–34 (before build numbers)

| Date | Commit | Bug | Fix | # | Source | Cross-check |
|---|---|---|---|---|---|---|
| 2026-11-24 | 2479c83 | Client setup stopped when the hosts file was locked | Retries, then skips | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | 70aec0f | Login stub opened the wrong pipe name | Pipe name is `quickpc` + game name | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | 2e44e87 | Login stub could not find the game's pipe | Finds the `quickpc<pid>` pipe by listing pipes | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | f7a0b5b | CN patch replaced Global UI art with Chinese baked text | Global UI art kept | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | 2f98467 | CN patch overwrote Global bundles | Ships renamed copies instead | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | 040499e | Setup redirected the Steam install away from official | Default target is the backup copy; hosts redirect optional | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | ed8eb52 | Client setup `-Hosts` switch clashed with `$hosts` | Switch renamed | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | c04cf8d | .bat files picked a Python with no UnityPy wheels (3.15) | Prefer Python 3.13 / 3.12 | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | 8a34d6a | CN rows that reuse a Global UI key showed Chinese UI | Those CN rows skipped; CN-only labels translated | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-24 | 8a34d6a | Chat echoed back to the sender | No echo | | Capture | ✓ re-checked 12-01: 8 sends, no echo |
| 2026-11-24 | 8a34d6a | Friends, mail and energy status handlers lost in an earlier edit | Restored | | Client protocol only | ✓ matches: requests answered |
| 2026-11-24 | e73f89f | Player-level condition used the wrong number | `PlayerLv` = 36 | | Game files | ✓ re-checked 12-01: EAchieveCondition 36 = PlayerLv |
| 2026-11-25 | cf80c7a | Game refused the login key (non-digit characters) | Key sent as digits (`@0@<key>@`) | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | 8c09ebf | Backup copy fell back to the official servers while they were up | Firewall rule keeps it off them | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | 5648e22 | Firewall rule could fail silently | Setup needs Administrator and reports a failed rule | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | 97a140a | PowerShell split the firewall address list | `netsh` arguments quoted | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | ef42b98 | Logins with the older token key format failed | Both formats (`#` and `@0@`) accepted | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | ac22c14 | Collected collectibles came back | Kept per scene and in the handbook list | | Capture | ✓ matches: SceneDataNotice collections |
| 2026-11-25 | ac22c14 | Passwords written to the log | No longer logged | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | 45d7763 | Backup watch mode lost sync when joining mid-stream | Frame sync on known ids, next header confirmed, lost packets skipped | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | 9fc8ce5 | Backup "Open game" could be bypassed by Steam / the game's server lookup | Game starts unchanged; connection taken over after login | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | dd7eed8 | Stories not in any chapter were pushed as the main quest | Optional, never pushed; ones auto-accepted by older builds dropped | | Game files | ✓ matches: story chapter tables |
| 2026-11-25 | 8d40ec6 | Investigator chapter (10009) missing from the story screen | Put back with the two chapter-4 side stories | | Game files | ✓ matches: CN story tables |
| 2026-11-25 | 5928a09 | Game did not finish its login set-up | Login notices in the official order (stickers, actions, events, wishing tree, chat history) | | Capture | ✓ matches: official login notice order |
| 2026-11-25 | 5928a09 | No reconnect after a server restart; unclean stop | Reconnect after restart; clean stop | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | f73fcb0 | Player spawned at another map's coordinates | Position kept per map / garden | | Capture | ✓ matches: per-map positions in backups |
| 2026-11-25 | 0feeead | Exploration areas looked up by wrong ids | Looked up by their real ids | | Game files | ✓ matches: Explore ids |
| 2026-11-25 | b3e6fea | Re-import wiped world progress; maps got other maps' dungeons | World data kept on re-import; each map gets only its own dungeons | | Game files | ✓ matches: Dungeon SceneID |
| 2026-11-25 | f10a4ed | Rozefield copy flickered on a second screen | Official game's window settings copied at start | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-25 | 71aaa41 | Decoration counts wrong | Bag keeps owned total; `furnitureItemInfo` = pieces in use | | Capture | ✓ matches: official used / owned |
| 2026-11-25 | 09daf95 | Gathering ignored daily limits and lucky gathers | `GatherRule` daily limits, lucky row, field haul kept until back at the plaza | 14 | Game files | ✓ matches: GatherRule |
| 2026-11-25 | 6c82714 | Placed characters lost the furniture they sit on | Seat kept and sent in the plaza scene data | | Capture | ✓ matches: backup data |
| 2026-11-25 | cdc31db | Talk option did nothing, step stayed 0/1 | Step accepted by scene resource id | 16 | Game files | ✓ matches: ConditionSetGroup ResourceID |
| 2026-11-25 | 89be88e | Dialogue played and started over | Step accepted by its own condition id | 17 | Game files | ✓ matches: condition id |
| 2026-11-25 | 9c41a28 | Story "Claim reward": no popup | Reply carries the story's last quest | 18 | Game files | ✓ matches: quest table lookup |
| 2026-11-25 | 76a0eb6 | Log Out reconnected to the same account | Reply reason `LOGOUT` | 1 | Capture | ✓ re-checked 12-01: PlayerOfflineRsp reason LOGOUT |
| 2026-11-25 | 30ff213 | First login placed the player at random | Login at the official Rota Plaza spawn | 3 | Capture | ✓ matches: official spawn |
| 2026-11-25 | ba54f78 | After login part of the data stopped loading (handbook, Boss Rush, manuals) | Login data always carries daily task, buffs, questionnaire, quest bonus parts | 2 | Capture | ✓ matches: login data |
| 2026-11-25 | ba54f78 | Plaza stopped loading with placed characters | Placed-character outfits in the official format (with dye) | 5 | Capture | ✓ matches: outfit format |
| 2026-11-25 | 49fa70c | Decoration count moved by 2 per piece | Change notice is a delta | 7 | Capture | ✓ matches |
| 2026-11-25 | 49fa70c | Story battle marker missing; story did not continue | Markers follow the quest step | 19 | Capture | ✓ re-checked 12-01: FlagUnlockAdd 40x / FlagUnLockRemove 33x |
| 2026-11-25 | 49fa70c | Furniture instrument: no Play button | Returns the furniture's item id | 10 | Capture | ✓ matches |
| 2026-11-25 | 49fa70c | Map travel put the player at the wrong place | Official entry point of the map | | Game files | ✓ matches: map born point |
| 2026-11-25 | 26ccaf2 | Seasonal plaza stage could appear | Seasonal rows' dates cleared in the patch | 9 | Owner QOL | n/a: later replaced by qol.json plaza_stage |
| 2026-11-25 | 431dc84 | Placed character never appeared; removed one stayed | `GardenPlaceCharacterNotice` on place and remove | 6 | Client protocol only | ⚠ GardenPlaceCharacterNotice is in the client protocol, not in any capture |
| 2026-11-25 | 5746a27 | Channel 1 showed the plaza you came from | Empty garden data for public channels | 8 | Capture | ✓ matches |
| 2026-11-26 | 90e58fb | Each decoration piece counted twice | No `FurnitureItemChangeNotice` on place / put away; official update / remove notices | 7 | Capture | ✓ re-checked 12-01: place sends SceneGardenFurnitureUpdateNotice only |
| 2026-11-26 | 82f8db2 | Event furniture in the home plaza; random entry points | Event furniture group off; plaza / Sequence spawn rules (39 official start points) | 8, 13 | Capture + owner QOL | ✓ matches: 39 Sequence starts; event furniture off is QOL |
| 2026-11-26 | 30a84c4 | Building blocks not in the shop | Official pool item index, rotating slots, limits reset | 20 | Game files | ✓ matches: shop pool item index |
| 2026-11-26 | 30a84c4 | Chat messages not kept | World + channel history saved and sent on entering | 12 | Game files + capture | ✗ kept 50 lines; game files ChatMsgRecordLimit 100, captures 100 per channel → fixed Build 144 |
| 2026-11-26 | 30a84c4 | Dye did not use up colorants | 1 colorant per dye with a bag update | 21 | Capture | ✓ matches |
| 2026-11-26 | 30a84c4 | Quest steps for gold / vitality / energy spent, Sequence passed, garden like, new friend, interaction item never completed | Counted from play | 22 | Game files | ✓ matches: achieve conditions |
| 2026-11-26 | 30a84c4 | Likes went to your own garden | Go to the visited garden | | Capture | ✓ matches |
| 2026-11-26 | 17e413e | Photo wall pictures never loaded | Pictures served | 23 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | 17e413e | Field completion % never moved | Computed per map (matches official on 7 maps) | 24 | Capture | ✓ matches: 7 maps exact |
| 2026-11-26 | 17e413e | Handbook / achievement screens did not change after claiming | Archived answer plus new play | 25 | Capture | ✓ matches |
| 2026-11-26 | 17e413e | Friends could not gift from the wish list | Wish list gifting | 26 | Client protocol only | ⚠ no capture of wish-list gifting |
| 2026-11-26 | 17e413e | Friends on other PCs could not join | Per-client server address, friend setup | 27 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | 120b324 | Co-op invites did nothing; only 2 + 1 layouts | Invite notice; all 10 + 10 layouts | 28 | Client protocol + game files | ⚠ MPTeamInviteNotice not in any capture; layouts from game prefabs ✓ |
| 2026-11-26 | 5dba6c7 | Backups kept login and device details | Left out; dropped from older backups on import | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | a1fb433 | Login window looked for game files in the wrong place | Paths from the game folder | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | 46c7e8f | HTTP log lines coloured as logins | Coloured correctly | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | ba74960 | Rename step missed credit and settings carry-over | Carried over | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | ba6b909 | Every account could use GM commands from chat | GM only from the panel and server console | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | 88359da | Failed first start only said "exit code 1" | Output to `start_errors.log`, shown in the live log; packages one by one | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | a536bf4 | Server without game data exited | Waits for the data | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | c3a98ea | Link hid the local server; with no server the game said "Failed to download resources" | Link steps aside for a local server; serves the game's own files | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 2026-11-26 | 71816ed | Setup opened by itself on first start | Opens only from the sidebar | | Tool | n/a: Rozefield app / setup / patch, no official file applies |

## Builds 35–143

| Build | Bug | Fix | # | Source | Cross-check |
|---|---|---|---|---|---|
| 36 | playit.gg tunnel creation failed on one request format; UDP tunnel not flagged | Both formats tried; UDP tunnel warned | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 37 | Prologue "Access Area Terminal" never completed | Any terminal visit counts | 29 | Game files | ✓ matches: AreaUlockNum |
| 37 | Tutorial "add a salvager" with no new salvager | First recruit brings a new salvager | 30 | Owner QOL | ✗ forced Shiika has no source (quest 500120 only says Recruit 1 time) → switchable QOL, Build 145 (`qol.json` `first_recruit_salvager`, on) |
| 38 | Server failed to start when the game started first | Link port serves HTTP and game connections itself | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 39 | A server left running from an earlier start; second Start possible while starting | Panel stops the old one (pid file); no second Start | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 42 | Prologue "Unlock Double Jump via Astral Atlas" never completed | Box costs its moonstone and pays Double Jump (page 1 box 31); steps re-checked after every action; repair at login | 31 | Game files + capture | ✓ re-checked 12-01: box text + capture |
| 42 | Quest updates sent with no change | Sent only on real changes | | Capture | ✓ matches |
| 42 | `start_errors.log` filled with UnicodeEncodeError | UTF-8 log output | 33 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 42 | "No port could be opened"; game connected to an older server | Panel asks before stopping the older copy | 32 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 45 | Limited banners gave imprints 11210–11450 | Not on limited banners (official 0 in 180 pulls) | | Capture | ✗ the game files (Global and CN) put these 25 imprints in every banner pool; a capture can't override → removed Build 144 |
| 46 | Game closed ~25 s into Sequence Lakeheart Isle (11106) | Entry lists its chests; chests along the way separate from the final chest | 15 | Capture | ✓ matches |
| 47 | Sequence hidden chest flow wrong; "final chest opened" notice in Sequences | Hidden chest opened once for good, shown on the dungeon list; notice only in resource dungeons | | Capture | ✓ matches |
| 48 | "You can accept new quests here" tutorial stuck after a story reward | Next story starts only from Accept Quest; older auto-started stories reset | 34 | Capture | ✓ matches |
| 49 | Missing or wrong replies and notices versus official captures | All fixed (level / EXP notice, proficiency, emoji, battle EXP, flag removal, Sequence tasks, monster death echo, 4 h chest refresh, Abyss season id) | 35 | Capture | ✓ shape check re-run 12-01 on 20 of 26 captures: differences left are timed notices and test-account limits (top level, no team, no queued drops); fishing result notice confirmed official (10x) |
| 49 | Character achievement badge and reward steps mixed up | Counts, badges and steps sent separately; steps need enough badges | 36 | Game files + capture | ✓ matches |
| 50 | `CollectMoonReq` sent an extra `DailyTaskUpdateNotice`; `GetCollectMoonInfoReq` lacked `emotionMoons` | As official | | Capture | ✓ matches |
| 50 | `ChangeNickNameReq` lacked `items`; `GetArchiveInfoReq` lacked `value`; `DungeonViewReq` lacked `taskDataLst` | Added | | Capture | ✓ re-checked 12-01: ChangeNickNameRsp items, GetArchiveInfoRsp value, DungeonViewRsp |
| 50 | Co-op dismiss / beacon sent no notice | `MPTeamDismissNotice`, `MPTeamBeaconNotice` | | Capture | ✓ re-checked 12-01: MPTeamDismissNotice 2x, MPTeamBeaconNotice 95x |
| 51 | New salvagers missing until relog | Included in `PackNotice` | 37 | Capture | ✓ matches |
| 51 | World Challenges never ended, no reward | `state='Finish'`, `star=3`, reward chest | 38 | Game files + capture | ✗ star was always 3; game files Challenge StarTimer3/2/1 give 4/4 captured stars → fixed Build 144 |
| 51 | Daily regular event claim failed after Day 1 | Claim key includes the date | 39 | Capture | ✓ matches |
| 51 | Archived opened chests showed closed; red chests dropped coins | Opened chests sent Open; red chests 2 gear + 20 Starstones | 40 | None (made up) | ✗ red / big chest contents are an estimate; game pools 1011010-1011036 exist but no chest-to-pool link → open |
| 51 | Duplicate Battle Pass / Turntable; new players missing Fei avatar and wallpaper | One active season; defaults 41101 / 8000 / 7000 | 41 | Game files | ✓ matches: head 41101 has no unlock condition; first wallpaper / case |
| 51 | Placed plaza character did not change outfit | Broadcast on outfit change | 42 | Client protocol only | ⚠ GardenPlaceCharacterNotice not in any capture |
| 51 | `ConnectionResetError` in the HTTP download drain | Handled | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 52 | Scenic Spots did not complete, blocked the story | Finish without `battle_state='Finish'` | 43 | Capture | ✓ matches |
| 52 | Riddle reward box did not spawn | `state='Finish'` and present box | 44 | Game files + capture | ✓ re-checked 12-01: Riddle RewardPoolID 2001 / RepeatRewardPoolID 2002 |
| 52 | Claimed field chest showed closed again | `type='ETreasureBoxType_Normal'` on opened chests | 45 | Capture | ✓ matches |
| 52 | Atlas achievement 551xxxxx gave map 1 moonstone | Map from `StoneRewardQuestData` -> `StoneAreaData` | 46 | Game files | ✓ matches |
| 52 | Plaza character dye wrong or reverted; new salvagers missing outfits and dye slot | Saved dye colours sent; default outfits pushed; slot 0 original, slot 1 dyeable | 47 | Capture + owner QOL | ✓ matches: slot 0 original is QOL |
| 52 | Both optional quest branches marked finished | Only solved conditions finished | 48 | Capture | ✓ matches |
| 58 | Fitting Room "Umbrella updated." / "Fishing Rod updated." toast shown 9 times | Only changed fields returned | | Capture | ✓ matches |
| 59 | Practical Fishing Rod (1006004) not shown / equippable | Missing icon replaced in the patch | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 62 | Steam OverField and Rozefield could not run together (`Setting.es3` lock, Settings crash, start freeze) | Plugin isolates the save folder; delete guarded | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 64–66 | Friendship's Weight + Vehicle could not be used together | Plugin bypass of the sit check in every path | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 68 | Quest 100053 / story 1000005 OR-branches never completed | Condition sets OR across, AND within | | Game files | ✓ matches: ConditionSetGroup |
| 68 | Pulled salvagers missing `OrnID` accessories | Granted, equipped and pushed | | Game files | ✓ matches: Character OrnID |
| 68 | Chat and plaza warp possible during the tutorial | Locked in scene 100; Level 2 guaranteed on exit | | None (made up) | ✗ chat lock and Level 2 gift have no source; game files InitialReward 600 opens chat at start → removed Build 144 |
| 70 | Tutorial `F Leave` pinwheel spun forever | Leaving scene 100 allowed once the tutorial is recorded | | None (made up) | ✗ plaza-warp lock has no source → removed Build 144 |
| 72 | Plugin v0.7.0 Harmony load error | Each patch group loaded separately | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 72 | Bought gathering tools did not unlock on the Tools bar | Auto-equipped into empty slots | | Capture | ✓ matches: official accounts carry the tools |
| 72 | `CollectionRewardReq` returned FAIL on claimed rewards | Returns `Reward` status | | Capture | ✓ re-checked 12-01: 60 CollectionRewardRsp with status Reward |
| 73 | Unindexed field chests had no 4 h countdown, stayed inactive | Countdown and state fixed | | Game files | ✓ matches: CollectionTreasureBox RefreshTime |
| 73 | Astral Atlas unlock items not kept | Saved to `unlock_functions` | | Game files | ✓ matches |
| 74 | Umbrella glider and Double Jump did not activate mid-session | `PlayerUnlockFunctionNotice` on every unlock item; default umbrella 4050 | | Game files + capture | ✓ re-checked 12-01: PlayerUnlockFunctionNotice in captures; Player_Default_Umbrella_ItemID 4050 |
| 75 | Parasol tool clashed with Shovel and Bug Net | Own weapon type 23 and button 2009; Shovel restored | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 76 | Day / Night clock (F9) did not work | Reads the time line directly | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 76 | Parasol Etiquette icon and umbrella mesh wrong | Icon 2009 added; equipped umbrella attached | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 77 | Laplace Tree / Star Sigil quests never counted | `StoneRewardQuestData` indexed; `AbilityBadgeListReq` answered; collect events per type; scene id on chest events | | Game files | ✓ matches: StoneRewardQuestData |
| 77 | Black screen in Build 76 | Initial notices cleared; clock waits for the HUD; hooks removed during scene load; icon atlas fixed | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 77 | Parasol prefab path wrong | YooAsset path fixed | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 79 | Pulled salvagers had no starter weapon | Weapon sent in `PackNotice` | | Game files | ✓ matches |
| 79 | Removed outfit pieces re-equipped | Cleared on preset update | | Capture | ✓ matches |
| 79 | Scenic Spots pushed unrelated quests | Fire `CollectScenic12` instead of `FinishMission` | | Game files | ✓ matches: CollectScenic12 |
| 80 | Scenic Spot quests (e.g. 11000741) did not complete | Fire both `FinishMission` and `CollectScenic12`, not the untyped report | | Game files | ✓ matches |
| 81 | Multi-branch optional quests did not complete | Fixed | | Game files | ✓ matches |
| 81 | Parasol jitter | Moved to LateUpdate | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 84 | Sequence hidden chests empty | Map unlock items given (replaced in Build 136) | | Game files | ✓ matches: superseded by Build 136 pools |
| 86 | Scene 2 (Behaim) and Scene 3 (Garden Night) ids swapped | Swapped back | | Game files | ✓ matches |
| 88 | Garden / channel data leaked between players | Owner and empty-channel isolation | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 93 | Channels 2–12 showed no decorations; channel 1 not a clean default | Garden data schema fixed; empty default for channel 1 | 49 | Capture | ✓ matches |
| 93 | Abyss: dyed outfits missing, team inside the pillar | Full character data with dye; arena floor start (team 2 later by #100) | 51 | Capture | ✓ matches: team 2 by #100 |
| 93 | Campfire did not spawn; instruments did not open Play | Campfire notices; temporary furniture on channels 1–12; 64-bit ids; stop-note reply | 53 | Capture | ✓ re-checked 12-01: Place/RemoveCampFireNotice 5x, PlayMusicNoteRsp 5x |
| 93 | Collectibles, files, tapes, data missing from the official backup | Union of record, owned items and per-scene collections | 55 | Capture | ✓ matches |
| 94 | Overfield Capture split packets wrong | `[2B hl][PacketHead][body]` framing, TCP reassembly | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 94 | Other players' instruments could not be played | Fixed | | Capture | ✓ matches |
| 95 | Own instruments could not be placed / picked up on public channels; wrong stop-note format | Allowed; format fixed | | Capture | ✓ matches |
| 96 | Overfield Capture lost packets | 32 MB queue, PacketHead resync, flow recycling, gap counter | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 97 | Overfield Capture UI mojibake, not DPI-aware | Fixed | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 98 | Team Exploration gave Vitality | Official EXP / Feline Token / Gold rewards | 56 | Capture | ✓ re-checked 12-01: IntervalRewardRsp 3x |
| 100 | Login NRE (`UID 000000`, `AchieveConfigure[10090011]`) | Synthetic quest 9001 removed | | Game files | ✓ matches |
| 100 | Behaim Reverse (Scene 4) `UNAVAILABLE`; DLC fields lost | Scene 4 unlocked alone | 50 | Owner QOL | n/a: unlocks an unreleased world |
| 101 | Abyss start inside the pillar | Arena floor start points | 51 | Capture | ✓ matches: superseded by #100 |
| 101 | Abyss Rating Rewards stuck In Progress | Quest entries updated with `QuestNotice` (real cause fixed by #99) | 52 | Capture | ✓ matches: superseded by #99 |
| 101 | Random events refilled Common tasks | Refill Rare -> Common | 57 | None (made up) | ✗ rare-first refill had no source; 15 captured boards: 4 slots (521 / 522-524 / 522-524 / 522), no refill → fixed Build 144 |
| 102 | Dye menu missing after picking a dye bottle | Official `OutfitColorantSelectRsp` shapes | 54 | Capture | ✓ matches |
| 103 | Backup showed Crystal Ball / Hot Pot / Orison School "Not open" | Longer timeout, retry, map marked Saved on scene data | 59 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 104–107 | Backup showed 100% with empty categories | 40 separate tiles; zero is no tick | 60 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 106 | Imported accounts: claimed collectibles still on maps, failed on claim | `reconcile.py` on import and login | 61 | Game files | ✓ matches: collectible id scheme |
| 108 | Backup window could not resize or go fullscreen; subtitle overlapped status | Resize, maximize, F11, layout fixed | 63 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 109 | Backup showed 0 Life Tools, Vehicles, Plaza Furniture; no hidden chests | Parsers fixed; columns added | 62 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 110 | Opened chests showed closed after re-entering (no layout on hosts without `data/`) | Layout shipped with the server | 64 | Game files | ✓ matches |
| 110 | Wrong Battle Pass; 24 banners listed | Only Global rows; banners while open | 65 | Game files | ✓ matches: Global client ids |
| 110 | Unplayed branch of quest 100053 disappeared | Both conditions Finish as official | 66 | Capture | ✓ matches |
| 110 | Handbook unlock paid nothing | 1000 Gold as official | | Game files | ✓ re-checked 12-01: UnLockRewardID |
| 110 | Claimed collectibles not shown as claimed | Shown | | Capture | ✓ matches |
| 110 | Login stopped when a DLC handler failed | Core handler answers | 67 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 112 | Astral Key boxes stayed locked after Double Jump | Unlock achievements sent once met | 68 | Game files + capture | ✓ matches |
| 113 | Rerun banners and events listed several times | One per salvager / name / art, one per event config | | Owner QOL | n/a: one per salvager / event |
| 113 | Banner salvager wrong on 9 China-only reruns | Read from the pull pool | | Game files | ✓ matches |
| 116 | Plaza stage rotation never changed | Rows no longer overlap | 69 | Owner QOL | n/a |
| 116 | Halloween furniture on public channel 1 | Every item of the group off | 70 | Owner QOL | n/a |
| 119 | Water Bottle and Fishing Rod locked after buying | `CharacterAppearanceUpdateNotice`; new characters get the tools | 71 | Capture | ✓ re-checked 12-01: CharacterAppearanceUpdateNotice 4x |
| 119 | Older accounts lost Double Jump | Key with an active box sent as met | 72 | Game files + capture | ✓ matches |
| 119 | World Challenge reward box green | Red on first clear, green on repeats | 73 | Game files + capture | ✓ re-checked 12-01: challenge 2001 first / 2002 repeat |
| 119 | Dropped connections logged a traceback | No traceback | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 120 | `playitd.exe` kept running after Stop / closing the panel | Ended on Stop, tied to the server; panel always ends | 76 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 121 | Dozens of `playitd.exe` running | playit.gg removed; leftovers ended at start | 78 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 122 | Gear sent with the copy number as item number | `itemId` is the item number | 79 | Capture | ✓ matches |
| 122 | Time of day stuck between 00:00 and 06:00 | Official formula | 80 | Capture | ✓ matches |
| 122 | Weather forecast empty | Forecast sent | 81 | Client protocol only | ⚠ forecast reply not in any capture |
| 122 | Exploration fatigue: chests lowered the chest rate; kills always 1% | As official | 82 | Game files + capture | ✓ re-checked 12-01: GlobalConfig decay 0.01 / floor 0.1; PlayerTiredDropNotice 84x |
| 122 | Co-op beacon not shown to others | Sent to the scene | 83 | Capture | ✓ re-checked 12-01: SceneMPBeaconNotice 90x |
| 122 | EXP message at the top level | Not sent | 84 | Capture | ✓ matches |
| 123 | Penguin Costume missing from the Toy Costume shop | Slot 7 added | 89 | Game files | ✓ matches: shop pool 807 |
| 123 | Event dungeons unreachable | Opened, allowed while the plaza shows their stage | 74 | Owner QOL | n/a |
| 123 | No fireworks | Nightly fireworks | 90 | Game files + capture | ⚠ times from Fireworks_Notice_Info ✓; FireworksStartNotice not in any capture |
| 123 | Only one Wishing Tree open | All 65 open | 91 | Owner QOL | n/a |
| 123 | Accounts kept damage from earlier bugs | Account repairs at login, `/fixme`, panel button | 92 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 123 | Atlas login repair gave 2 weapons at every login since Build 42 | Counted as weapons; extra copies removed | 92 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 123 | "Own item" steps did not count weapons, armor, imprints, pets | Counted by copies | | Game files | ✓ matches |
| 124 | Friendship's Weight could not be obtained | Camellia Moon Memories Shop as a Shop tab | 88 | Game files | ✓ matches: CN shop 18200 |
| 127 | DLC loading lines never reached the console / log | Kept and written once logging starts | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 128 | Folder argument `"C:\dir\"` broke `--dlc-dir` / `--packs-dir` | Argument split back; missing folders logged | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 129 | Login window failed in renamed game copies and closed the game | Names taken from its own folder | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 129 | Instance login requests went to the main server; addresses pointed at 127.0.0.1 | Routed by arrival address; player's address passed | | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 130 | Limited banner gave the non-featured SSR at 70 and reset the count | Limited rules: 50% per SSR, featured within 70, shared count | 96 | Game files | ✓ matches |
| 130 | Standard UP banner SSRs from a missing pool | Standard SSRs with featured at 6x | 96 | Game files | ✓ matches |
| 130 | Banners shared one rule set (Beginner, Standard 300 pick, Footage) | Each banner by its own table row and Details text | 97 | Game files | ✓ matches |
| 131 | Quest reward claims failed; Part-Time slot not refilled (since Build 110) | Missing import fixed; all code checked | 98 | Tool | n/a: Rozefield app / setup / patch, no official file applies |
| 131 | Abyss clears never saved; Rating Rewards claimable any time | Saved on `DungeonFinishReq`; time = both teams; claim only when reached | 99 | Game files + capture | ✓ matches |
| 131 | Abyss team 2 in the wrong place | Official start points | 100 | Capture | ✓ matches |
| 132 | Part-Time Job tasks all grey 1x | Tiers from `DayFiveQuestBonus1..3` | 101 | Game files | ✓ matches |
| 133 | Part-Time tiers drawn by weight; stopped at 18 tasks | Official board and refill order | 101 | Game files + capture | ✗ orange never refilled (followed a player's memory); game files: 3 orange a day → fixed Build 144 |
| 135 | Field chests stuck opened (saves before Build 76) | Normal chests reset every 4 h; saves repaired | 102 | Game files | ✓ matches |
| 135 | Crescent Stones replaced in hidden chests (Build 84 QOL) | Restored | 102 | Game files | ✓ matches |
| 136 | Hidden and Sequence chests paid estimates or wrong items | Each chest pays its own `reward.json` pool | 102 | Game files | ✓ matches: 49/49 captured chests |
| 137 | Area level-up paid a fixed 1000 Gold + 300 EXP + 10 Starstones | Each area and level's own pool | | Game files | ✗ level kept apart from the map, no task check, wrong reply preview → fixed Build 144 (capture area 2008) |
| 137 | Digging paid an estimate | Dug map's own pool | | Game files | ✓ matches |
| 142 | Part-Time Job board stuck at 4 tasks | Filled back to 5 at login and after every claim | 103 | Game files | ✓ matches |
| 142 | Dye: palette reset on every select; discard saved the dye; guarantee count never cycled | Pattern per outfit; discard saves nothing; count 1..5 then guaranteed | 104 | Capture | ✓ matches |
| 142 | Character achievements: rewards open before badges; battles not counted | Won battles counted; badges out of GM `/all`; badge counts repaired | 105 | Game files + capture | ✓ matches |
| 142 | Area Terminal tasks never moved | Counted from `area.AreaRelationData` | 106 | Game files + capture | ✓ matches |
| 142 | Laplace Tree Woodcutting gave no Lumber Axe; boxes paid 2000 Gold | Boxes pay their game-file text, else capture, else nothing; tools given to active boxes | 107 | Game files | ✓ matches |
| 142 | Atlas box cost and Double Jump key check read the wrong page row | Page -> `StoneAreaData.UnlockID` | 107 | Game files | ✓ matches |
| 143 | Guaranteed dye repeated a made-up colour | Removed (not official) | 104 | None (made up) | ✓ matches: removed |
| 143 | Atlas "Starstone" matched "Starstones" (not exact) | Exact names only | 107 | Game files | ✓ matches |
| 143 | Area Terminal collectibles picked by an id range | `CollectionItem` table | 106 | Game files | ✓ matches |
| 143 | Only White and Black dyes had their colour | All 69 fixed dyes from `dyestuff.DyeData` | 104 | Game files | ✓ matches |


## Build 144 (from this cross-check)

| Bug | Fix | Source |
|---|---|---|
| Chat history kept 50 lines | 100, as `GlobalConfig ChatMsgRecordLimit` (captures: 100 per channel) | Game files + capture |
| Area terminal unlock paid 100 EXP (Build 68) | Pays nothing; `area.items` previews the level-1 → 2 reward pool (10 captured `AreaUnlockRsp`) | Game files + capture |
| Area level-up kept its level apart from the map; no task check; reply preview wrong | Level on the world entry; only when the level's tasks are done; pays pool step = old level, previews the next, sends the new tasks (capture area 2008); old saves repaired once | Game files + capture |
| `AreaCloseRsp` shape | `{areaId, level}` as official | Capture |
| World Challenge star always 3 | `Challenge StarTimer3/2/1` by clear time; best star and time kept | Game files (4/4 captures) |
| Limited banners left out 25 imprints | Every banner draws its pools as the game files list them | Game files |
| Server chat lock below Level 2; tutorial plaza-warp lock; 375 EXP on leaving the tutorial | Removed (no source; `InitialReward` 600 opens chat at the start) | Game files |
| Random-event board: 3 slots, rare-first refill on claim | 4 slots per day (521 / 522-524 / 522-524 / 522), no refill | Capture (15 boards) |
| Part-Time Job never refilled orange | Refill order green, blue, orange, then grey (orange 3 a day) | Game files + capture |

| First recruit forced Shiika (no source) | Build 145: switchable QOL `qol.json` `first_recruit_salvager` (owner: on) | Owner QOL |


## Build 146

| Bug | Fix | Source |
|---|---|---|
| Dye: random colour not one of the 5 boxes; 5/5 did not give the picked colour | Boxes computed like the client (swirl shader + base pictures + 5 ruler ticks); guaranteed dye = picked box, others 1 of 5 | Game files (shader, pictures) + capture (2 coefficients, guarantee rule) |

## Open after the cross-check

| Row | What | Why open |
|---|---|---|
| Build 51, #40 | Red / big field chest contents | Estimate; game pools 1011010-1011036 (3 sizes x world level) exist but nothing links a chest to its size |
| 431dc84, Build 51 (#6, #42) | `GardenPlaceCharacterNotice` | In the client protocol, never captured |
| 120b324 (#28) | `MPTeamInviteNotice` | In the client protocol, never captured |
| Build 122 (#81) | Weather forecast reply | Never captured |
| Build 123 (#90) | `FireworksStartNotice` | Never captured (times are from the game files) |
| 17e413e (#26) | Wish-list gifting | Never captured |
| Dynamic reward boxes | `maxQuality` missing from `dynamicTreasureBoxBaseInfo` | Captures send it (best item quality in the box); needs the loot rolled when the box appears |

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
