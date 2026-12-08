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
    from game import atlas as A
    rec = ((p.s.get('records') or {}).get('AbilityBadgeListReq') or {}).get('{}') or {}
    gave = []
    for pg in rec.get('abilityBadgePages', []):
        for b in pg.get('activeBoxIds', []):
            for iid, n in A.rewards(p.d, pg.get('page'), b)[0]:
                # one-of-a-kind items only (tools, unlocks, abilities): Gold or tickets spent must not come back
                if p.d.item_tag(iid) not in KEEP_ONE_TAGS:
                    continue
                if p.owned(iid) < 1:
                    p.add_items([(iid, n)])
                    gave.append(str(iid))
    return ('gave ' + ', '.join(gave)) if gave else ''


KEEP_ONE_TAGS = {'EBagItemTag_Weapon', 'EBagItemTag_UnlockItem', 'EBagItemTag_AbilityItem'}
GATHER_TOOL_TYPES = (4, 5, 6, 7, 8, 18, 22)   # gloves, axe, hammer, bug net, water bottle, fishing rod, shovel (not vehicles, not umbrellas)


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


def chest_states(p):
    """Builds before 76 saved opened field chests as {'refresh': 0} with no chest id, so a normal chest stayed opened
    for good. Each such entry gets its chest id from the map layout; a chest that resets (game files: 4 h) is opened
    again now, a one-time hidden chest stays opened."""
    from game.world import layout, chest_refresh_secs
    fixed = []
    for sid, w in (p.s.get('world') or {}).items():
        boxes = (w or {}).get('boxes') if isinstance(w, dict) else None
        if not boxes:
            continue
        lay = {b['index']: b for b in layout().get(str(sid), {}).get('treasureBoxes', [])}
        for k, st in list(boxes.items()):
            if st.get('boxId') or not str(k).isdigit():
                continue
            b = lay.get(int(k))
            if not b:
                continue
            st['boxId'], st['type'] = b['boxId'], b.get('type', 'ETreasureBoxType_Normal')
            if chest_refresh_secs(p.d, b['boxId']) and not st.get('refresh'):
                del boxes[k]
                fixed.append(f'{sid}:{k}')
    # hidden chests opened before Build 135 gave Starstones / Gold / gear instead of their item: give the item now
    # (only items that can't be duplicated: Crescent Stones are skipped, the player may have spent them)
    from game.world import hidden_chest, field_hidden_pool
    given = []
    for sid, w in (p.s.get('world') or {}).items():
        boxes = (w or {}).get('boxes') if isinstance(w, dict) else None
        if not boxes:
            continue
        lay = {b['index']: b['boxId'] for b in layout().get(str(sid), {}).get('treasureBoxes', [])}
        for k, st in boxes.items():
            bid = st.get('boxId') or (lay.get(int(k)) if str(k).isdigit() else None)
            if not bid or st.get('refresh') or not hidden_chest(p.d, bid):
                continue
            for hc in p.d.reward_items(field_hidden_pool(p.d, bid), p.s.get('level', 1)):   # one-entry groups
                if hc[0] in (1101, 1102, 1103) or p.owned(hc[0]) > 0 or not p.d.row('item', 'Item', hc[0]):
                    continue
                _, ch = p.add_items([hc])
                p.__dict__.setdefault('_qpack', []).extend(ch)
                given.append(hc[0])
    if fixed or given:
        p.dirty = True
    out = []
    if fixed:
        out.append(f'{len(fixed)} field chests reset ({", ".join(fixed[:10])})')
    if given:
        out.append(f'hidden chest items given: {", ".join(map(str, given))}')
    return '; '.join(out)


def char_badges(p):
    """GM /all outfits (before Build 142) gave every Commemorative Badge item (EBagItemTag_CharacterBadge) x1, so the
    character achievement screen showed a medallion and reward 1 as ready before any badge was earned. Official: the
    badge item count is the number of badges claimed (GetCharacterAchievementBadgeAwardReq). Set each count to that."""
    from game.progression import char_ach_info
    fixed = []
    seen = {}
    for cid in list((p.s.get('characters') or {}).keys()):
        cid = int(cid)
        crow = p.d.row('character', 'Character', cid) or {}
        row = p.d.row('character', 'CharacterAchieve', crow.get('CharacterAchieveID', cid)) or {}
        iids = {x.get('ItemID') for x in row.get('AchieveInfo', []) if x.get('ItemID')}
        if len(iids) != 1:
            continue
        iid = iids.pop()
        _c, badges, _i = char_ach_info(p, cid)
        seen[iid] = seen.get(iid, 0) + len(badges)
    for iid in {int(k) for k in (p.s.get('items') or {}) if p.d.item_tag(int(k)) == 'EBagItemTag_CharacterBadge'} - set(seen):
        seen[iid] = 0                       # badge of a character not owned
    for iid, want in sorted(seen.items()):
        have = p.count(iid)
        if have != want:
            p.s['items'][str(iid)] = want
            p.__dict__.setdefault('_qpack', []).append({'mainItem': p.item_info(iid)})
            fixed.append(f'{iid}: {have} -> {want}')
    if fixed:
        p.dirty = True
    return ', '.join(fixed)


def area_levels(p):
    """Builds 88-143 kept area level-ups in misc 'area_levels', apart from the world area entry the game reads, so
    the map and the terminal tasks never saw the new level. Move the levels onto the world entries once."""
    from game.world import area_find
    old = ((p.s.get('misc') or {}).pop('area_levels', None)) or {}
    moved = []
    for k, e in old.items():
        a = area_find(p, int(k))
        if a and int(e.get('level', 1)) > int(a.get('level', 1)):
            a['level'] = int(e['level'])
            moved.append(f"{k} Lv{a['level']}")
    if old:
        p.dirty = True
    return ', '.join(moved)


LEGACY_FLAGS = {}          # key -> older save flag that already means "done"
ONE_TIME = [               # (key, build, title, fn): run once per account, in this order
    ('b123_atlas_weapon_dupes', 123, 'Atlas weapon copies', atlas_weapon_dupes),
    ('b135_chest_states', 135, 'Field chests stuck opened', chest_states),
    ('b142_char_badges', 142, 'Commemorative Badges from GM', char_badges),
    ('b144_area_levels', 144, 'Area levels kept apart from the map', area_levels),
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
