"""Replay one player's requests from server.log on a fresh account and list every reply that was not OK.

  python devtools/replay_log.py <server.log> <player name> [--from HH:MM:SS] [--save <account.json>] [--all]

The log only shows request names and (cut) bodies, never reply statuses; this re-runs them so failures show.
Works on a temporary copy; nothing is saved. Requests whose body was cut in the log are skipped.
"""
import collections, copy, json, os, re, sys, tempfile

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'server')
sys.path.insert(0, HERE); os.chdir(HERE)
from game.data import Data              # noqa: E402
from game import player as P            # noqa: E402
from game import handlers as Hm         # noqa: E402
from game import quests as Q            # noqa: E402

args = sys.argv[1:]
logf, who = args[0], args[1]
start = args[args.index('--from') + 1] if '--from' in args else None
save = args[args.index('--save') + 1] if '--save' in args else None
show_all = '--all' in args

d = Data()
tmp = tempfile.mkdtemp()
if save:
    st = json.load(open(save, encoding='utf-8'))
    p = P.Player(d, st, os.path.join(tmp, 'p.json'))
else:
    p = P.Player(d, P.Player.new_state(d, 'replay', 9999999, who), os.path.join(tmp, 'p.json'))
    p.s['furniture_bag_v2'] = True
    p.grant_initial()
p.save = lambda *a, **k: None


_tp = os.path.join('data', 'scene_templates.json')
TEMPLATES = json.load(open(_tp, encoding='utf-8')) if os.path.exists(_tp) else {}


class Args:
    all_banners = False
    def __getattr__(self, k): return None


class Srv:
    sessions, channels, pending_names = {}, {}, {}
    args = Args()
    def scene_template(self, sid): return TEMPLATES.get(str(sid), {})
    def broadcast(self, ctx, name, body, *a, **k): ctx.push(name, body)
    def is_online(self, pid): return False
    def player_by_id(self, pid): return None
    def __getattr__(self, k): return lambda *a, **kw: None


class Ctx:
    pass


c = Ctx(); c.p, c.d, c.server, c.chan = p, d, Srv(), None
out, pushes = [], []
c.reply = lambda x: out.append(x)
c.push = lambda n, x: pushes.append((n, x))
c.cur = None

pat = re.compile(r'^(\d\d:\d\d:\d\d) \[' + re.escape(who) + r'\] <- (\w+) (.*)$')
fails, skipped, ran = [], collections.Counter(), 0
for line in open(logf, encoding='utf-8', errors='replace'):
    m = pat.match(line.rstrip('\n'))
    if not m:
        continue
    t, name, body = m.groups()
    if start:
        if t < start:
            continue
        start = None          # from here on take every line (the log wraps past midnight)
    if name in ('PlayerLoginReq', 'VerifyLoginTokenReq', 'PlayerSceneRecordReq', 'HeartBeatReq', 'SendChatMsgReq'):
        continue
    try:
        req = json.loads(body)
    except Exception:
        skipped[name] += 1
        continue
    fn = Hm.H.get(name)
    out.clear(); pushes.clear()
    c.cur = (name, None)
    err = None
    try:
        if fn:
            fn(c, req)
        Q.flush(c)
    except Exception as e:
        err = f'{type(e).__name__}: {e}'
    ran += 1
    status = (out[0].get('status') if out else ('no handler' if not fn else 'no reply'))
    bad = err or status not in ('StatusCode_OK', None)
    if bad or show_all:
        fails.append((t, name, body[:120], err or status, [n for n, _ in pushes]))

print(f'{ran} requests replayed for {who}; {len(fails)} not OK; skipped (body cut in log): {dict(skipped)}')
for t, name, body, st, pu in fails:
    print(f'{t}  {name:34} {st:26} {body}')
