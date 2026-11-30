"""Account repairs: put right what an older build got wrong on existing saves.

Two kinds, both run at every login (quests.login) and on demand (/fixme in chat, panel "Re-check account"):

  * RECHECKS: rebuilt from the account's own records every time, so a fix reaches every old account without
    touching saves by hand (abilities from Astral Atlas boxes, unlock items, life tools in the tool slots).
  * ONE_TIME: a change that must happen once per account (keyed by build). Done keys are kept in save
    `repairs` {key: date}; older builds' own flags (story_accept_fix, extra_story_cleanup) count as done.

Each repair returns a short text of what it changed (or '' when nothing was wrong); every change is logged as
"[repair] <name>: <what>" (panel Bugs filter shows them with the player's reports).
How to add one: write fn(p) -> str, append (key, build, title, fn) to ONE_TIME or (title, fn) to RECHECKS.
"""
import logging
import time

from game import packs as _pk

log = logging.getLogger('rozefield')


# ------------------------------------------------------------ re-checks (every login)
def atlas_unlocks(p):
    """Astral Atlas boxes already active pay their unlock items (e.g. page 1 box 31 = Double Jump) - Build 42/112.
    Build 123: weapons counted as weapons (Build 42-122 counted them in the bag, saw none, and gave one every login)."""
    rewards = _pk.system('atlas', 'box_rewards', {}) or {}
    rec = ((p.s.get('records') or {}).get('AbilityBadgeListReq') or {}).get('{}') or {}
    gave = []
    for pg in rec.get('abilityBadgePages', []):
        for b in pg.get('activeBoxIds', []):
            for iid, n in rewards.get(f"{pg.get('page')}:{b}", []):
                if p.owned(iid) < 1:
                    p.add_items([(iid, n)])
                    gave.append(str(iid))
    return ('gave ' + ', '.join(gave)) if gave else ''


GATHER_TOOL_TYPES = (5, 6, 7, 8, 18)   # axe, hammer, bug net, water bottle, fishing rod (not vehicles, not umbrellas)


def life_tools(p):
    """Owned gathering tools (Water Bottle, Fishing Rod, Bug Net...) sit in the empty tool slots - Build 119
    (tools bought before it never reached the Tools bar). A slot is filled only if no character has that tool type."""
    before = dict(p.__dict__.get('_appearance_changed') or {})
    fields = {p._LIFE_TOOL_AP_FIELD[t] for t in GATHER_TOOL_TYPES if t in p._LIFE_TOOL_AP_FIELD}
    used = {f for ch in (p.s.get('characters') or {}).values() for f in fields if (ch.get('characterAppearance') or {}).get(f)}
    for inst in sorted((p.s.get('weapons') or {}).values(), key=lambda w: w.get('instanceId', 0)):
        wid, iid = inst.get('weaponId'), inst.get('instanceId')
        w = p.d.row('weapon', 'Weapon', wid) or {}
        f = p._LIFE_TOOL_AP_FIELD.get(w.get('NewWeaponType'))
        if wid and iid and f in fields and f not in used:
            p._auto_equip_life_tool(int(wid), iid)
            used.add(f)
    after = p.__dict__.get('_appearance_changed') or {}
    new = sorted(k for k in after if k not in before)
    return ('tool slots ' + ', '.join(new)) if new else ''


RECHECKS = [
    ('Atlas unlocks', atlas_unlocks),
    ('Life tools', life_tools),
]

# ------------------------------------------------------------ one-time repairs (once per account)
def atlas_weapon_dupes(p):
    """Build 42-122 gave the Atlas page 2 weapons (1004001, 1001001) again at every login. Keep the oldest copy (the
    one the box gave) and any copy that is equipped; remove the rest."""
    rewards = _pk.system('atlas', 'box_rewards', {}) or {}
    wids = {int(i) for v in rewards.values() for i, n in v if p.d.item_tag(int(i)) == 'EBagItemTag_Weapon'}
    used = {pr.get('weapon') for ch in (p.s.get('characters') or {}).values() for pr in (ch.get('equipmentPresets') or [])}
    used |= {v for ch in (p.s.get('characters') or {}).values() for v in (ch.get('characterAppearance') or {}).values()}
    gone = []
    for wid in sorted(wids):
        copies = sorted((w for w in (p.s.get('weapons') or {}).values() if w.get('weaponId') == wid), key=lambda w: w.get('instanceId', 0))
        for w in copies[1:]:
            if w.get('instanceId') not in used:
                del p.s['weapons'][str(w['instanceId'])]
                gone.append(wid)
    return ', '.join(f'{gone.count(w)} extra {w}' for w in sorted(set(gone)))


LEGACY_FLAGS = {}          # key -> older save flag that already means "done"
ONE_TIME = [               # (key, build, title, fn): run once per account, in this order
    ('b123_atlas_weapon_dupes', 123, 'Atlas weapon copies', atlas_weapon_dupes),
]


def run(p, why='login'):
    """Run the re-checks and any pending one-time repairs. Returns [(title, what)] for what changed."""
    out = []
    done = p.s.setdefault('repairs', {})
    for key, build, title, fn in ONE_TIME:
        if key in done or p.s.get(LEGACY_FLAGS.get(key, '\0')):
            done.setdefault(key, 'legacy') if key not in done else None
            continue
        try:
            what = fn(p)
        except Exception:
            log.exception('[repair] %s', title)
            continue
        done[key] = time.strftime('%Y-%m-%d')
        p.dirty = True
        if what:
            out.append((f'{title} (build {build})', what))
    for title, fn in RECHECKS:
        try:
            what = fn(p)
        except Exception:
            log.exception('[repair] %s', title)
            continue
        if what:
            out.append((title, what))
    if out:
        p.dirty = True
        for title, what in out:
            log.info('[repair] %s (%s, %s): %s: %s', p.s.get('name'), p.s.get('player_label', p.s.get('player_id')), why, title, what)
    return out
