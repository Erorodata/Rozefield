# Host your own Rozefield server

| Who | What to do |
|---|---|
| Host | Open **Overfield Server** and press **Start**. That's all. |
| Players on your Wi-Fi | Start `launcher.exe`, then **Find on my network** in the login window. |
| Players anywhere | Start `launcher.exe` and type the server's internet address (Share shows it). Players who download the game from your server's page are already set to it. |

## The control panel

`Overfield Server.exe` (in `server_panel`) runs and watches the server.

| Part | What it does |
|---|---|
| Window | Resize from any edge or corner, maximize (button or double-click the top bar), Windows Snap; size and place are remembered |
| Theme | Top bar button: Auto (follows Windows), Light, Dark |
| Players | Find by name or UID; choose a player to see their level, status and traffic, and the 13 actions (password, rename, GM, mail, chat log, re-check account, kick, ban, mute, old ID, new ID, delete) |
| Live log | Filters: All, Logins, Errors, Bugs, Chat, Admin, HTTP, Player (the chosen player's lines); search box |
| Bug reports | Players type `/bug <what happened>` (or `/feature <idea>`) in any chat. Other players don't see it; it shows in the live log (Bugs filter, purple) and is kept in `save/bug_reports.log` with the player, UID, level, map and channel. Tools > Bug reports opens the file |
| Account repairs | If a player lost something to an older bug (an ability, a tool on the Tools bar), they type `/fixme` in any chat, or you choose them and press **Re-check account**. The same checks run at every login. Each change shows in the live log as `[repair]` (Bugs filter). |
| Footer | Traffic now, today and downloads, with a 10-minute graph |

## A second server on the same PC (instances)

One Server folder can run a second server with different rules (for example for a modified game build), sharing the code and game tables so every fix reaches both:

```
py -3.13 rozefield_server.py --instance <name> --http-port 18891 --gate-port 11011 --link-port 0 --dns-port 0 [--packs-dir <folder>] [--dlc-dir <folder>] [--patch-dir <folder>]
```

| Part | Main server | Instance `<name>` |
|---|---|---|
| Accounts, chat, photos, settings | `save/` | `save_<name>/` |
| Client patch | `patch/` | `patch_<name>/` or `--patch-dir` |
| DLC packs | `dlc/` | `dlc_<name>/` or `--dlc-dir` |
| Content packs | `packs/` | `packs/` plus `--packs-dir` (its own packs, loaded after) |
| Logs | `logs/` | `logs_<name>/` |
| New account ids | 9000001 up | 9500001 up (never meet the main server's) |

- **First login copies the account.** The first time a player logs in to the instance, their save and password are copied from the main server once; after that the two are separate (`save_<name>/instance.json` `{"copy_on_first_login": false}` turns it off).
- **Reaching the instance.** The game always asks port 18881 for its server list and patch. Point that game build at another loopback address such as `127.0.0.2`: `Config.txt` `RemoteServerIP`, the address lookup in `global-metadata.dat` (the login window does both when you pick that server; it restarts the game) and the login window's address. Add `save/instance_routes.json` to the main server: `{"127.0.0.2": "127.0.0.1:18891"}`. The main server passes on every request that names that address or arrives on it (the login window's requests name no address), and tells the instance which address the player used, so the addresses and the gate port the instance hands out lead back to it.
- **Control panel.** The panel starts and stops the main server only; it never stops an instance (started from its own .bat).
- **Patch for the instance.** `py -3.13 devtools\build_rozefield_patch.py <patch folder> <version> --packs-dir <folder>`: the same content packs the instance loads also go into its client tables.

## Players from anywhere (router port forward)

Everything the game needs goes through one TCP port, 18880 (the link port). UDP is only used on the home network (finding servers, asking the router to open the port), so players from the internet need nothing but that TCP port. Players install nothing.

| Step | What to do |
|---|---|
| 1. Automatic | Start asks the router to open TCP 18880 (UPnP). Share shows `Router: open ...` when it worked |
| 2. By hand | If not: Share > Router page, then Port Forwarding (or Virtual Server): TCP 18880 to this PC's home address (Share shows it). Give this PC a fixed address in the router too. Then Share > Check router again |
| 3. Test | On a phone with Wi-Fi off, open `http://<public address>:18880/` or the server's download page |
| CGNAT | If it still fails, the internet provider may share one address between homes. Ask them for a public IP, or run the server on a VPS |
| Own name | Hosting > Internet address: a domain or DDNS name that points at your public address (optional). The invite message uses it |

playit.gg was removed in Build 121. It needed a playit account, and its program (`playitd.exe`) kept running in the background after the server stopped (one more copy after every stop or restart). The server ends any copy an older build left behind when it starts.

## Windows Firewall

The first Start asks Windows once (press **Yes**) to let players in on TCP 18880.

## Another PC as the server

Copy the Server folder to that PC and press **Start** there. Control it from your own PC with **Connect…**
(set an admin password in Hosting on the server PC first).
