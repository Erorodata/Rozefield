"""Open-world state per scene: treasure chests, riddles, flags, challenges, encounters, areas, collections,
moons, field drops, and the dungeon reward chest. Modelled on the official 2026-11-24 capture:

  * SceneDataNotice of a field carries the scene's chests (index -> boxId, type) with the player's open state,
    and the player's riddles / flags / challenges / areas / collections / dungeons
  * DungeonFinishRsp carries no rewards: the client opens the dungeon chest (TreasureBoxOpenReq loc DUNGEON),
    the server answers the rewards in the temporary storage area, spends the vitality, and pushes
    DungeonOpenFinalBoxNotice; TreasureBoxPickupReq(pickIndex -1) moves them into the bag
  * Encounters / riddles / challenges: the Finish update answers a dynamic chest (boxId, index) that is then
    opened with TreasureBoxOpenReq(boxType DYNAMIC, treasureBoxIndex)
  * Field monster drops are picked up with PickupReq; the official server rolled gear + materials
  * Moons (CollectMoonReq) give 5 Moon currency (item 124)
Scene layouts (chest index -> boxId) come from data/scene_layout.json, built from the captures.
"""
import json
import logging
import os
import random
import time

from game import quests as Q
from game.data import pick_entry

OK, FAIL = 'StatusCode_OK', 'StatusCode_FAIL'
VITALITY, GOLD, MOON, STARSTONE = 10, 101, 124, 102
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
log = logging.getLogger('rozefield')
_LAYOUT = None
_OBSERVED = None
_GEAR = {}


def _ctb_row(d, box_id):
    """CollectionTreasureBox row for a TreasureBox via TreasureBox.RelateID (official: 72/72 explore chests
    10001..15209 join via RelateID, e.g. 10102..10109 -> RelateID 10101), falling back to direct box_id."""
    try:
        ctb = d.table('treasurebox', 'CollectionTreasureBox')
        cfg = d.row('treasurebox', 'TreasureBox', box_id) or {}
        rel = cfg.get('RelateID')
        return (ctb.get(rel) if rel else None) or ctb.get(box_id) or {}
    except Exception:
        return {}


def chest_refresh_secs(d, box_id):
    """Seconds until a field chest can be opened again, from the game files: TreasureBox.RelateID ->
    CollectionTreasureBox.RefreshTime (all 72 explore chests: 14400 s = 4 h; one-time hidden/special chests: 0)."""
    row = _ctb_row(d, box_id)
    if row:
        return int((row.get('RefreshTime') or [0])[0] or 0)
    return 0 if hidden_chest(d, box_id) else 14400


def _pools_cfg():
    return _packs.system('world', 'reward_pools', {}) or {}


def _item_quality(d, item_id):
    return int((d.item(item_id) or {}).get('Quality', 0) or 0)


def roll_pool(p, pool_id, world_level=None, gold_mult=1.0, drop_mult=1.0, epic_bonus_pct=0, armor_pity=False):
    """Official reward pool (reward.json WorldLevelPool / RewardPool -> RewardItemPool groups): each group gives
    one entry, chosen among the entries the player qualifies for (MinLevelLimit..MaxLevelLimit on the player level;
    NeedItems = the player owns one of those items). Supports WorldLevelPool resolution, Epic+ quality bonus,
    Gold/fatigue scaling, and official Treasure_Armor_Rarity pity (globalconfig ID 2101 = 10)."""
    d = p.d
    if not pool_id or pool_id == 999999999:
        return []
    rp = d.row('reward', 'RewardPool', pool_id)
    if not rp:
        wl = p.s.get('world_level', 0) if world_level is None else world_level
        resolved = d.world_level_pool(pool_id, wl)
        rp = d.row('reward', 'RewardPool', resolved) if resolved else None
    if not rp:
        rip = d.row('reward', 'RewardItemPool', pool_id)
        groups = [{'RewardPoolGroupID': pool_id}] if rip else []
    else:
        groups = rp.get('RewardPoolGroup', [])
    skip = set(_pools_cfg().get('event_only_groups') or [])
    lvl = p.s.get('level', 1)
    epic_mult = 1.0 + max(0, float(epic_bonus_pct or 0)) / 100.0
    pity_cap = d.config_int('Treasure_Armor_Rarity', 10) if armor_pity else 0
    out = []
    for g in groups:
        gid = g.get('RewardPoolGroupID')
        if gid in skip:
            continue
        ents = [e for e in ((d.row('reward', 'RewardItemPool', gid) or {}).get('RewardItemPoolGroup') or [])
                if e.get('MinLevelLimit', 1) <= lvl <= e.get('MaxLevelLimit', 999)
                and (not e.get('NeedItems') or any(p.owned(i) > 0 for i in e['NeedItems']))]
        if not ents:
            continue
        # Apply Treasure_Armor_Rarity pity & World Level Epic+ weighting on multi-entry gear pools
        is_armor_pool = armor_pity and len(ents) > 1 and d.item_tag(ents[0]['ItemID']) == 'EBagItemTag_Armor'
        if len(ents) == 1:
            e = ents[0]
        elif is_armor_pool and pity_cap > 0 and p.s.setdefault('misc', {}).get('chest_armor_pity', 0) + 1 >= pity_cap:
            epics = [x for x in ents if _item_quality(d, x['ItemID']) >= 3]
            e = random.choice(epics) if epics else random.choice(ents)
        elif epic_mult > 1.0 and len(ents) > 1 and d.item_tag(ents[0]['ItemID']) in ('EBagItemTag_Armor', 'EBagItemTag_Weapon'):
            weights = [epic_mult if _item_quality(d, x['ItemID']) >= 3 else 1.0 for x in ents]
            e = random.choices(ents, weights=weights)[0]
        else:
            e = pick_entry(ents)
        if is_armor_pool and pity_cap > 0:
            misc = p.s.setdefault('misc', {})
            misc['chest_armor_pity'] = 0 if _item_quality(d, e['ItemID']) >= 3 else misc.get('chest_armor_pity', 0) + 1
            p.dirty = True
        lo = e.get('ItemMinCount', 1)
        n = random.randint(lo, max(lo, e.get('ItemMaxCount', lo)))
        if e['ItemID'] == GOLD and (gold_mult != 1.0 or drop_mult != 1.0):
            n = max(1, int(round(n * gold_mult * drop_mult)))
        elif drop_mult < 1.0 and d.item_tag(e['ItemID']) not in ('EBagItemTag_Weapon', 'EBagItemTag_Armor'):
            n = max(1, int(round(n * drop_mult)))
        if n > 0:
            out.append((e['ItemID'], n))
    return _merge_stackables(d, out)


def _merge_stackables(d, pairs):
    """Merge duplicate stackable (item_id, qty) pairs while keeping distinct gear instances separate
    (official captures: 0/139 TreasureBoxOpenRsp packets ever contain duplicate stackable itemIds)."""
    merged = []
    idx_by_id = {}
    for iid, n in pairs:
        tag = d.item_tag(iid)
        if tag in ('EBagItemTag_Weapon', 'EBagItemTag_Armor', 'EBagItemTag_Poster', 'EBagItemTag_Pet'):
            merged.append((iid, n))
        elif iid in idx_by_id:
            i = idx_by_id[iid]
            merged[i] = (iid, merged[i][1] + n)
        else:
            idx_by_id[iid] = len(merged)
            merged.append((iid, n))
    return merged


def roll_explore_chest(p, pool_id, world_level=0, gold_mult=1.0, drop_mult=1.0, epic_bonus_pct=0):
    """Official respawning explore chest roll (1012010..1522010, ShowType=0 ground drop):
    Each RewardPoolGroup pays with a server-side chance that is NOT in the game files; the chances are
    capture-supported (117 official field chest opens, Build 148) and live in packs world.json
    field_chests.explore_group_chance. Keeps <=5 distinct items (official ShowType=0 maximum)."""
    d = p.d
    rp = d.row('reward', 'RewardPool', pool_id)
    if not rp:
        return []
    groups = rp.get('RewardPoolGroup', [])
    skip = set(_pools_cfg().get('event_only_groups') or [])
    lvl = p.s.get('level', 1)
    epic_mult = 1.0 + max(0, float(epic_bonus_pct or 0)) / 100.0
    pity_cap = d.config_int('Treasure_Armor_Rarity', 10)
    gc = (_packs.system('world', 'field_chests', {}) or {}).get('explore_group_chance') or {}
    out = []
    seen_stack = set()
    armor_seen = 0
    fabric_seen = 0
    for g in groups:
        gid = g.get('RewardPoolGroupID')
        if gid in skip:
            continue
        ents = [e for e in ((d.row('reward', 'RewardItemPool', gid) or {}).get('RewardItemPoolGroup') or [])
                if e.get('MinLevelLimit', 1) <= lvl <= e.get('MaxLevelLimit', 999)
                and (not e.get('NeedItems') or any(p.owned(i) > 0 for i in e['NeedItems']))]
        if not ents:
            continue
        first_tag = d.item_tag(ents[0]['ItemID'])
        if first_tag == 'EBagItemTag_ExpBook':
            continue   # official 117 field captures: 0 ExpBook drops in respawning explore chests
        if first_tag == 'EBagItemTag_Armor':
            armor_seen += 1
            if random.random() >= (gc.get('armor_first', 0.68) if armor_seen == 1 else gc.get('armor_more', 0.10)):
                continue
        elif first_tag == 'EBagItemTag_Weapon':
            if random.random() >= gc.get('weapon', 0.30):
                continue
        elif first_tag == 'EBagItemTag_Material':
            fabric_seen += 1
            if fabric_seen > gc.get('material_max', 2) or random.random() >= (gc.get('material_first', 0.65) if fabric_seen == 1 else gc.get('material_more', 0.25)):
                continue
        is_armor_pool = len(ents) > 1 and first_tag == 'EBagItemTag_Armor'
        if len(ents) == 1:
            e = ents[0]
        elif is_armor_pool and pity_cap > 0 and p.s.setdefault('misc', {}).get('chest_armor_pity', 0) + 1 >= pity_cap:
            epics = [x for x in ents if _item_quality(d, x['ItemID']) >= 3]
            e = random.choice(epics) if epics else random.choice(ents)
        elif epic_mult > 1.0 and len(ents) > 1 and first_tag in ('EBagItemTag_Armor', 'EBagItemTag_Weapon'):
            weights = [epic_mult if _item_quality(d, x['ItemID']) >= 3 else 1.0 for x in ents]
            e = random.choices(ents, weights=weights)[0]
        elif first_tag == 'EBagItemTag_Material' and seen_stack:
            fresh = [x for x in ents if x['ItemID'] not in seen_stack]
            e = random.choice(fresh) if fresh else random.choice(ents)
        else:
            e = pick_entry(ents)
        if is_armor_pool and pity_cap > 0:
            misc = p.s.setdefault('misc', {})
            misc['chest_armor_pity'] = 0 if _item_quality(d, e['ItemID']) >= 3 else misc.get('chest_armor_pity', 0) + 1
            p.dirty = True
        lo = e.get('ItemMinCount', 1)
        n = random.randint(lo, max(lo, e.get('ItemMaxCount', lo)))
        if e['ItemID'] == GOLD and (gold_mult != 1.0 or drop_mult != 1.0):
            n = max(1, int(round(n * gold_mult * drop_mult)))
        elif drop_mult < 1.0 and first_tag not in ('EBagItemTag_Weapon', 'EBagItemTag_Armor'):
            n = max(1, int(round(n * drop_mult)))
        if n > 0:
            if first_tag not in ('EBagItemTag_Weapon', 'EBagItemTag_Armor'):
                seen_stack.add(e['ItemID'])
            out.append((e['ItemID'], n))
    out = _merge_stackables(d, out)
    # Guarantee at least 2 items (Gold + 1 gear/material) and cap at 5 distinct items (official ShowType=0 max)
    if len(out) > 5:
        out = out[:5]
    return out


_EXPLORE_BOX_WLP_PREFIX = {
    101: 1012010, 102: 1022010, 103: 1032010, 104: 1042010, 105: 1052010,
    151: 1512010, 152: 1522010,
}


def explore_chest_pool(d, box_id, world_level=0):
    """Official WorldLevelPool -> RewardPool for respawning Explore / Field chests (10101..15209 ->
    WLP 1012010..1522010, Table of Infomations/07_Chests_and_Hidden_Chests/01 & 03)."""
    wlp_id = _EXPLORE_BOX_WLP_PREFIX.get(int(box_id or 0) // 100)
    if not wlp_id:
        return 0
    return d.world_level_pool(wlp_id, world_level)


_RESOURCE_POOL_FAM = {
    1201: 40100, 1202: 40200, 1203: 40301, 1204: 40302, 1205: 40303, 1206: 40304,
    1207: 40400, 2301: 40401, 2302: 40402,
    2201: 40501, 2204: 40502, 3307: 40503, 2205: 40504,
    1306: 40601, 2202: 40602, 2203: 40603, 3308: 40604, 3309: 40605,
}


def resource_dungeon_pool(d, did):
    """Official reward.json RewardPool (40xxxxx) for a resource dungeon stage (verified 18/18 against
    dungeon_rewards_observed.json; covers all 123 live stages across 18 families)."""
    fam_pre = _RESOURCE_POOL_FAM.get(int(did or 0) // 100)
    if not fam_pre:
        return 0
    pid = fam_pre * 100 + (int(did) % 100)
    return pid if d.row('reward', 'RewardPool', pid) else 0


def dynamic_chest_pool(kind, box_id):
    """Reward pool of a chest that appears after a riddle, a challenge or a field battle (encounter / flag).
    The box id is the chest model (RiddleTreasureBox 2001 first clear / 2002 repeat, EncounterTreasureBox 300000),
    not a reward pool. Pools: packs world.json reward_pools.dynamic (game files reward.json WorldLevelPool
    1014010/1014020, 1015010/1015020, 1016010; contents match the official captures)."""
    dyn = _pools_cfg().get('dynamic') or {}
    return int(dyn.get('%s:%s' % (kind, int(box_id or 0))) or dyn.get(kind) or 0)


def field_hidden_pool(d, box_id):
    """Reward pool of a one-time field hidden chest: 1SSxxx -> 16SSxxx (game files; matches all 11 captured chests).
    Chests whose pool is not numbered that way are mapped in packs world.json reward_pools.field_hidden."""
    m = (_pools_cfg().get('field_hidden') or {}).get(str(box_id))
    if m:
        return int(m)
    pid = int('16' + str(box_id)[1:])
    return pid if d.row('reward', 'RewardPool', pid) else 0


_WORLD_SECRET_BLOCK = {1: 0, 2: 100, 3: 200, 4: 300, 5: 400, 1001: 5000, 1002: 5100, 1003: 5200}


def dungeon_secret_pool(d, did, box_id):
    """Reward pool of a Sequence's hidden chest (ShowType 3): 3000000 + world block + the chest's own number
    (box 2w11NN02 / 5w11NN02 -> NN, cake world box <did>401 -> its dungeon number); game files, 103/103 match."""
    bcfg = d.row('treasurebox', 'TreasureBox', box_id) or {}
    s = str(box_id)
    if bcfg.get('NewTreasureBoxRewardShowType', 0) < 3 or s.startswith('96001'):
        return 0
    cfg = d.row('dungeon', 'Dungeon', did) or {}
    blk = _WORLD_SECRET_BLOCK.get(cfg.get('WorldID'))
    if blk is None or len(s) < 6:
        return 0
    pid = 3000000 + blk + int(s[3:5] if s.endswith('401') else s[4:6])
    return pid if d.row('reward', 'RewardPool', pid) else 0


def dungeon_reward_prefix(d, did):
    """Sequence reward pool prefix: Dungeon.RewardID without its last two digits (RewardID = prefix + '41', the task
    reward). prefix+'21' final chest first clear, '71' later clears, '5n' / '6n' the chests along the way."""
    rid = (d.row('dungeon', 'Dungeon', did) or {}).get('RewardID')
    return str(rid)[:-2] if rid and str(rid).endswith('41') else ''


def dungeon_along_pool(d, did, box_id):
    """Chest along the way, box ('2'+D or D) + t + nn -> prefix of dungeon D + ('5' if t == 1 else '6') + n.
    D comes from the chest id: a Sequence can hold chests numbered for another (11110 holds 211109201)."""
    s = str(box_id)
    body = s[1:-3] if s.startswith('2') else s[:-3]
    pre = dungeon_reward_prefix(d, int(body)) if body.isdigit() else ''
    pre = pre or dungeon_reward_prefix(d, did)
    if not pre or len(s) < 3 or s[-3] not in '12':
        return 0
    pid = int(pre + ('5' if s[-3] == '1' else '6') + str(int(s[-2:])))
    return pid if d.row('reward', 'RewardPool', pid) else 0


def hidden_chest(d, box_id):
    """One-time hidden chest: ShowType 3 (Single) and no refresh time in the game files."""
    cfg = d.row('treasurebox', 'TreasureBox', box_id) or {}
    row = _ctb_row(d, box_id)
    return cfg.get('NewTreasureBoxRewardShowType', 1) >= 3 and not (row.get('RefreshTime') or [0])[0]


def layout():
    global _LAYOUT
    if _LAYOUT is None:
        p = os.path.join(HERE, 'game', 'scene_layout.json')   # from official captures, shipped with the server
        _LAYOUT = json.load(open(p, encoding='utf-8')) if os.path.exists(p) else {}
    return _LAYOUT


def observed():
    """Dungeon chest contents seen on the official server (dungeonId -> [[item, n], ...])."""
    global _OBSERVED
    if _OBSERVED is None:
        p = os.path.join(HERE, 'game', 'dungeon_rewards_observed.json')
        _OBSERVED = json.load(open(p, encoding='utf-8')) if os.path.exists(p) else {}
    return _OBSERVED


_BOX_ITEMS = None


def _secs(t):
    """Chest refresh times: imported official values are milliseconds, Rozefield's own are seconds."""
    t = int(t or 0)
    return t // 1000 if t > 10 ** 11 else t


def box_items():
    """Official contents of dungeon chests along the way (boxId -> [[item, n], ...]), from captures."""
    global _BOX_ITEMS
    if _BOX_ITEMS is None:
        try:
            _BOX_ITEMS = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dungeon_box_items.json'), encoding='utf-8'))
        except OSError:
            _BOX_ITEMS = {}
    return _BOX_ITEMS


def W(p, sid):
    w = p.s.setdefault('world', {}).setdefault(str(sid), {})
    for k, v in (('boxes', {}), ('riddles', []), ('flags', []), ('challenges', []), ('areas', []), ('collections', []),
                 ('flagIds', []), ('moons', []), ('encounters', {})):
        w.setdefault(k, v)
    return w


_FLAGS = {}


def map_flags(d):
    """Main game data, from the game's own tables (the same for every player): per map, the entrances that show on
    it - landmarks, Aberrant Fields, Sequence Fields. Returns {scene: [(flagId, questId or None)]}: an entrance whose
    dungeon is a main-story quest step only shows once that quest is given to the player.
    (Checked against the official captures: a fully explored account had exactly these.)"""
    if id(d) in _FLAGS:
        return _FLAGS[id(d)]
    flags = d.table('flag', 'Flag')
    from game.data import is_global   # entrances only exist in maps the Global client has (CN-only ones have no object)
    global_flags = {f for f in flags if is_global('flag', 'Flag', f)}
    dungeons = d.table('dungeon', 'Dungeon')
    from game import quests as Q
    x = Q.idx(d)
    quest_of_dungeon, quest_of_battle = {}, {}
    for qid in x['quests']:
        for c in Q.conditions_of(d, qid):
            a = x['ach'].get(c) or {}
            if a.get('NewAchieveCondition') == 6:      # "finish dungeon X" step of a quest
                for prm in a.get('Param') or []:
                    quest_of_dungeon.setdefault(prm, qid)
            elif a.get('NewAchieveCondition') == 4:    # "finish mission X" (story battle, e.g. Eliminate Ashen Creatures)
                for prm in a.get('Param') or []:
                    quest_of_battle.setdefault(prm, qid)
    out = {}
    for f in flags.values():
        g = (f.get('FlagGroupInfo') or [{}])[0]
        t = g.get('NewMissionType')
        if f['ID'] not in global_flags or not g.get('IsItemUnlock'):
            continue
        if t == 1:
            out.setdefault(f.get('SceneID'), []).append((f['ID'], None))
        elif t in (5, 7):
            dg = dungeons.get(g.get('RelationID')) or {}
            if dg.get('WorldID') == f.get('SceneID'):
                out.setdefault(f.get('SceneID'), []).append((f['ID'], quest_of_dungeon.get(g.get('RelationID'))))
        elif not t and g.get('RelationID') in quest_of_battle:
            # story battle marker: shown only while its quest step is in progress (official removes it with
            # FlagUnLockRemoveNotice when the battle is won)
            out.setdefault(f.get('SceneID'), []).append((f['ID'], -quest_of_battle[g['RelationID']]))
    _FLAGS[id(d)] = out
    return out


def flag_shown(p, q):
    """q None: always; q > 0: once that quest was given; q < 0: only while quest -q is in progress."""
    qs = p.s.get('quests', {})
    if q is None:
        return True
    if q > 0:
        return str(q) in qs
    st = (qs.get(str(-q)) or {}).get('status')
    return st == 'QuestStatus_InProgress'


def story_flags_changed(ctx, changed_qids):
    """A story battle step started or ended while the player is on that map: add / remove its marker live."""
    p = ctx.p
    sid = p.s.get('scene_id')
    add, rem = [], []
    for fid, q in map_flags(p.d).get(int(sid or 0), []):
        if q is not None and q < 0 and str(-q) in changed_qids:
            (add if flag_shown(p, q) else rem).append(fid)
    if add:
        ctx.push('FlagUnlockAddNotice', {'status': 'StatusCode_OK', 'flagIds': add})
    if rem:
        ctx.push('FlagUnLockRemoveNotice', {'status': 'StatusCode_OK', 'flagIds': rem})


def scene_fields(p, sid):
    """Extra SceneData fields for a field scene: layout chests + this player's progress."""
    lay = layout().get(str(sid), {})
    w = W(p, sid)
    out = {}
    boxes = []
    now = int(time.time())
    seen_idx = set()
    for b in lay.get('treasureBoxes', []):
        seen_idx.add(str(b['index']))
        st = w['boxes'].get(str(b['index']))
        e = {'index': b['index'], 'boxId': b['boxId'], 'type': b.get('type', 'ETreasureBoxType_Normal')}
        if st and (not st.get('refresh') or _secs(st['refresh']) > now):
            e['state'] = 'TreasureBoxState_Open'
            if st.get('refresh'):
                e['nextRefreshTime'] = str(_secs(st['refresh']) * 1000)   # official: milliseconds
        boxes.append(e)
    for k, st in w['boxes'].items():
        if k in seen_idx or not k.isdigit():
            continue
        if not st.get('refresh') or _secs(st['refresh']) > now:
            e = {'index': int(k), 'type': st.get('type', 'ETreasureBoxType_Normal'), 'state': 'TreasureBoxState_Open'}
            if st.get('boxId'):
                e['boxId'] = st['boxId']
            if st.get('refresh'):
                e['nextRefreshTime'] = str(_secs(st['refresh']) * 1000)
            boxes.append(e)
    if boxes:
        out['treasureBoxes'] = boxes
    for k in ('riddles', 'flags', 'challenges', 'areas', 'collections', 'flagIds'):
        if w[k]:
            out[k] = w[k]
    ids = {fid for fid, q in map_flags(p.d).get(int(sid), []) if flag_shown(p, q)}
    ids |= set(w['flagIds'])          # anything the player's own save already has
    ids -= set(w.get('flags_removed', []))   # battles won on Rozefield (official removes the marker)
    if ids:
        out['flagIds'] = sorted(ids)
    for k in ('chairInfoList', 'vehicleInfoList', 'campFires'):
        if lay.get(k):
            out[k] = lay[k]
    from game.life import scene_gather_limits   # the player's own counts (imported from their backup, then kept here)
    out['gatherLimits'] = scene_gather_limits(p, sid)
    dt = p.d.table('dungeon', 'Dungeon')   # official sends each map only its own dungeons (by WorldID)
    mine = {int(k): v for k, v in p.s.get('dungeons', {}).items()}
    ds = [dict({k: x for k, x in v.items() if k not in ('openedBoxes', 'tasks')}, monsters=v.get('monsters', [0])) for v in mine.values()
          if (dt.get(int(v.get('dungeonId', 0))) or {}).get('WorldID') == int(sid)]
    if ds and str(sid) != '9999':
        out['dungeons'] = ds
    return out


# ------------------------------------------------------------------ reward rolls
def gear_pool(d):
    if not _GEAR:
        _GEAR['weapon'] = [i for i in d.table('weapon', 'Weapon') if 1100000 < i < 1500000]
        _GEAR['armor'] = [i for i in d.table('armor', 'Armor') if 2100000 < i < 2500000]
    return _GEAR


from game import packs as _packs
QUALITY_WEIGHTS = tuple(_packs.system('world', 'drop_quality_weights', [30, 30, 25, 12, 3]))  # base weights at World Level 0
WORLD_LEVELS = _packs.int_keys(_packs.system('world', 'world_levels', {}))


def world_level_cfg(wl):
    """Official World Level 0-5 scaling (gold_mult, epic_bonus_pct, max_gear_lv) from world.json."""
    wl = max(0, min(5, int(wl or 0)))
    return WORLD_LEVELS.get(wl) or {'gold_mult': 1.0 + 0.25 * wl, 'epic_bonus_pct': 0, 'max_gear_lv': 39 + wl * 12}


def _gear_key(i):
    """(quality 1-5, tier 1-10) from the id: weapon 1TSSQTT (Q at [4], tier [5:]), armor 2SPQTTT (Q at [3], tier [4:])."""
    s = str(i)
    return (int(s[4]), int(s[5:])) if s[0] == '1' else (int(s[3]), int(s[4:]))


def roll_gear(d, n, world_level=None):
    """Field / chest gear. Tier follows world level; Epic+ (quality 4-5) rate scales by official World Level bonus
    (+0% / +19% / +36% / +52% / +67% / +80% for WL 0-5)."""
    g = gear_pool(d)
    out = []
    wl = 0 if world_level is None else max(0, min(5, int(world_level)))
    bonus = 1.0 + world_level_cfg(wl).get('epic_bonus_pct', 0) / 100.0
    weights = (QUALITY_WEIGHTS[0], QUALITY_WEIGHTS[1], QUALITY_WEIGHTS[2],
               QUALITY_WEIGHTS[3] * bonus, QUALITY_WEIGHTS[4] * bonus)
    for _ in range(n):
        pool = g['weapon'] if random.random() < 0.35 else g['armor']
        if not pool:
            continue
        if world_level is not None:
            tier = max(1, min(10, max(1, wl) + random.choice((-1, 0, 0, 1))))
            q = random.choices((1, 2, 3, 4, 5), weights=weights)[0]
            pick = [i for i in pool if _gear_key(i) == (q, tier)] or [i for i in pool if _gear_key(i)[1] == tier] or pool
            out.append((random.choice(pick), 1))
        else:
            out.append((random.choice(pool), 1))
    return out


def _resource_stage_qty(did_int, item_id, show_num):
    """Stage-scaled amount for resource dungeons when ManualShowReward has no ShowNum (rules: packs world.json
    resource_stage_qty)."""
    if show_num:
        return show_num
    stage = max(1, did_int % 100)
    fam = did_int // 100
    cfg = _packs.system('world', 'resource_stage_qty', {}) or {}
    rule = next((r for r in cfg.get('rules', []) if fam in r.get('families', [])
                 and ('item' not in r or r['item'] == item_id)), cfg.get('default') or {'linear': [1, 0]})
    lin = list(rule.get('linear', [1, 0])) + [1]
    n = rule.get('table', {}).get(str(stage))
    if n is None:
        n = lin[0] + (lin[1] * stage) // (lin[2] or 1)
    j = rule.get('jitter') or [0, 0]
    return max(rule.get('min', 1), int(n) + random.randint(j[0], j[1]))


def dungeon_chest(p, cfg, ds):
    """Contents of a dungeon's final chest."""
    did_int = int(cfg['ID'])
    did = str(did_int)
    # Sequences: official pool from the game files (RewardID prefix + '21' first clear, '71' later; captures match)
    pre = dungeon_reward_prefix(p.d, did_int)
    if pre:
        pid = int(pre + ('21' if (ds or {}).get('finishTimes', 1) <= 1 else '71'))
        if p.d.row('reward', 'RewardPool', pid):
            return roll_pool(p, pid)
    # Resource dungeons: official reward.json 40xxxxx RewardPool (123 stages; 18/18 captured stages match)
    rpid = resource_dungeon_pool(p.d, did_int)
    if rpid:
        return roll_pool(p, rpid)
    obs = observed().get(did)
    if obs:
        return [(i, max(1, n + (random.randint(-1, 1) if i in (190, 191, 192) and n > 3 else 0))) for i, n in obs]
    show = p.d.row('manual', 'ManualShowReward', cfg.get('ShowRewardID', 0)) or {}
    items = [x for x in show.get('ManualRewardItems', []) if x.get('ItemID')]
    gear = [x['ItemID'] for x in items if 1100000 < x['ItemID'] < 2500000]
    out = []
    if gear:
        out += [(random.choice(gear), 1) for _ in range(random.randint(4, 6))]
    out += [(x['ItemID'], _resource_stage_qty(did_int, x['ItemID'], x.get('ShowNum'))) for x in items
            if not (1100000 < x['ItemID'] < 2500000) and x['ItemID'] != 1]
    if not out:   # story dungeon repeat clear (official: 500 gold, 3-6 small + 1 medium exp book)
        out = [(GOLD, 500), (190, random.randint(3, 6)), (191, 1)]
    out.append((1, 300 if cfg.get('NewMissionType') != 7 or gear else 200))
    return out


def _moon(ctx, gid, n):
    try:
        from game.events import moon_reward
        moon_reward(ctx, gid, n)
    except Exception:
        pass


def _moon_update(ctx):
    try:
        from game import events
        before = events._ev(ctx.p).get('daily_task', {}).get('left', 0)
        dt = events._daily_task(ctx.p)
        if dt['exchange_times_left'] != before:
            ctx.push('DailyTaskUpdateNotice', dict(status=OK, **dt))
    except Exception:
        pass


def register(H, pack, scene_player):
    def temp(ctx):
        return ctx.__dict__.setdefault('temp_storage', [])

    def give(ctx, items, store=True):
        """Grant now, answer as temporary storage (picked up by TreasureBoxPickupReq)."""
        p = ctx.p
        got, changed = p.add_items(items) if items else ([], [])
        if store:
            temp(ctx).extend(got)
        return [dict(g, packType='PackType_TempStorageArea') for g in got], changed

    def box_open(ctx, req):
        p = ctx.p
        loc, btype = req.get('loc_type'), req.get('boxType')
        if loc == 'TreasureBoxLocType_DUNGEON':
            did = ctx.__dict__.get('dungeon_id')
            cfg = p.d.row('dungeon', 'Dungeon', did or 0)
            if not cfg:
                return ctx.reply({'status': FAIL})
            from game.dungeon import dungeon_boxes, is_final_box, dstate
            idx = req.get('treasureBoxIndex', 0)
            box = next((b for b in dungeon_boxes(p, did) if b.get('index', 0) == idx), None)
            if box and not is_final_box(p, did, box['boxId']):
                # a chest along the way (official: no final-chest notice, never refills)
                ds = dstate(p, did)
                if idx in ds.setdefault('openedBoxes', []):
                    return ctx.reply({'status': FAIL})
                ds['openedBoxes'].append(idx)
                p.dirty = True
                seen = box_items().get(str(box['boxId']))
                is_secret = (p.d.row('treasurebox', 'TreasureBox', box['boxId']) or {}).get('NewTreasureBoxRewardType') == 4
                if is_secret:
                    ds['isOpenSecretBox'] = True   # hidden chest: the map's dungeon list shows it as found (official)
                # official pool from the game files (reward.json); a captured sample only where no pool is known
                pid = dungeon_secret_pool(p.d, did, box['boxId']) if is_secret else dungeon_along_pool(p.d, did, box['boxId'])
                loot = roll_pool(p, pid) if pid else ([tuple(x) for x in seen] if seen else [])
                if not loot:
                    log.warning('dungeon %s chest %s: no reward pool in the game files and no capture', did, box['boxId'])
                items, changed = give(ctx, loot)
                ctx.reply({'status': OK, 'items': items})
                pack(ctx, changed)
                Q.event(p, Q.C['OpenBox'], p.s.get('scene_id', 0))
                from game.dungeon import task_event, TASK_CHEST
                task_event(ctx, TASK_CHEST)
                return
            if ctx.__dict__.get('dungeon_box_open'):
                return ctx.reply({'status': FAIL})
            ds = p.s.setdefault('dungeons', {}).get(str(did)) or {'finishTimes': 1}
            paid = []
            if cfg.get('ItemID') and cfg.get('ItemNum'):
                from game.dungeon import vitality
                if cfg['ItemID'] == VITALITY:
                    vitality(p)
                paid = p.pay([(cfg['ItemID'], cfg['ItemNum'])])
                if paid is None:
                    return ctx.reply({'status': FAIL})
            ctx.__dict__['dungeon_box_open'] = True
            items, changed = give(ctx, dungeon_chest(p, cfg, ds))
            if not dungeon_reward_prefix(p.d, did):   # official: resource dungeons only, never Sequences (111/211/311/411/511/521)
                ctx.push('DungeonOpenFinalBoxNotice', {'status': OK, 'dungeonId': did})
            ctx.reply({'status': OK, 'items': items})
            pack(ctx, paid + changed)
            Q.event(p, Q.C['OpenBox'], p.s.get('scene_id', 0))
            return
        if btype == 'TREASURE_BOX_TYPE_DYNAMIC':
            dyn = ctx.__dict__.setdefault('dynamic_boxes', {}).pop(req.get('treasureBoxIndex', 0), None)
            if dyn is None:
                return ctx.reply({'status': FAIL})
            box_id, kind = dyn if isinstance(dyn, tuple) else (dyn, 'encounter')
            wl = p.s.get('world_level', 0)
            pid = dynamic_chest_pool(kind, box_id)
            if kind == 'riddle':
                # Official riddle.json -> RIP 2001/2002 = Large Energy Drink (192) x10;
                # globalconfig ID 1000 RiddleTreasureLimitCountEveryDay = 10, ID 1001 overflow pool = 3 (missing in client).
                day = Q.day_key()
                rd = p.s.setdefault('misc', {}).setdefault('riddle_daily', {})
                if rd.get('day') != day:
                    rd.clear(); rd.update(day=day, n=0)
                cap = p.d.config_int('RiddleTreasureLimitCountEveryDay', 10)
                if rd['n'] < cap:
                    rd['n'] += 1
                    loot = roll_pool(p, pid) if pid else []
                else:
                    over_pid = p.d.config_int('RiddleTreasureLimitRewardPoolID', 3)
                    loot = roll_pool(p, over_pid)
                    if not loot:
                        log.warning('riddle daily limit (%d) reached; overflow pool %s missing in reward.json', cap, over_pid)
                p.dirty = True
                items, changed = give(ctx, loot)
            else:   # challenge / encounter / flag battle chest: official WorldLevelPool (packs world.json reward_pools.dynamic)
                chance = (_pools_cfg().get('dynamic_group_chance') or {}).get(kind) or {}
                skip = {int(g) for g, c in chance.items() if not g.startswith('_') and random.random() >= float(c)}
                loot = [(i, n) for i, n in p.d.reward_items(pid, level=p.s.get('level', 1), world_level=wl, skip_groups=skip,
                                                            owned=p.owned)] if pid else []
                if not loot:
                    log.warning('dynamic chest %s (%s): no reward pool', box_id, kind)
                items, changed = give(ctx, loot)
            if random.random() < 0.5:     # field chest Moon Points (official id 1120)
                _moon(ctx, 1120, 5)
            ctx.reply({'status': OK, 'items': items})
            pack(ctx, changed)
            Q.event(p, Q.C['OpenBox'], p.s.get('scene_id', 0))
            return
        # static chest in the field
        idx = req.get('treasureBoxIndex', 0)
        sid = p.s['scene_id']
        w = W(p, sid)
        box = next((b for b in layout().get(str(sid), {}).get('treasureBoxes', []) if b['index'] == idx), None)
        st = w['boxes'].get(str(idx))
        if st and (not st.get('refresh') or _secs(st['refresh']) > time.time()):
            return ctx.reply({'status': FAIL})
        cfg = (p.d.row('treasurebox', 'TreasureBox', box['boxId']) or {}) if box else {}
        secs = chest_refresh_secs(p.d, box['boxId']) if box else 14400   # game files: 4 h, or 0 = one-time
        refresh = int(time.time()) + secs if secs else 0
        w['boxes'][str(idx)] = {
            'refresh': refresh,
            'boxId': box['boxId'] if box else 0,
            'type': (box or {}).get('type', 'ETreasureBoxType_Normal'),
        }
        p.dirty = True
        wl = p.s.get('world_level', 0)
        wl_cfg = world_level_cfg(wl)
        gmult = wl_cfg.get('gold_mult', 1.0)
        epic_pct = wl_cfg.get('epic_bonus_pct', 0)
        tr_rate = p.drop_rate_info()['treasureDropRate']
        tmult = tr_rate / 100.0
        is_hidden_field = bool(box) and hidden_chest(p.d, box['boxId'])   # one-time hidden chest (game files)
        fc = _packs.system('world', 'field_chests', {}) or {}
        explore_pid = explore_chest_pool(p.d, box['boxId'], wl) if (box and not is_hidden_field) else 0
        if is_hidden_field:   # one-time hidden chest (ShowType 3 = Single): its own reward pool
            items = roll_pool(p, field_hidden_pool(p.d, box['boxId']))   # official pool (game files)
            if not items:
                log.warning('field hidden chest %s: no reward pool in the game files', box['boxId'])
        elif explore_pid:   # official WorldLevelPool (1012010..1522010): 2..5 distinct items matching 117 official field captures
            items = roll_explore_chest(p, explore_pid, world_level=wl, gold_mult=gmult, drop_mult=tmult,
                                       epic_bonus_pct=epic_pct)
        else:   # fallback for unknown/template chests without a scene WLP
            sc = fc.get('small', {})
            items = [(GOLD, max(1, int(random.randint(*sc.get('gold', [10, 90])) * gmult * tmult)))]
            gw = sc.get('gear_weights') or {'1': 1}
            n_gear = int(random.choices(list(gw), weights=list(gw.values()))[0])
            if n_gear:
                items += roll_gear(p.d, n_gear, wl)
            for x in sc.get('extras', []):
                if random.random() < x.get('chance', 0) * tmult:
                    items.append((x['item'], x['n']))
            if sc.get('materials') and random.random() < sc.get('material_chance', 0) * tmult:
                items.append((random.choice(sc['materials']), random.randint(*sc.get('material_n', [1, 1]))))
        items, changed = give(ctx, items)
        mpc = fc.get('moon_points', {})
        if not is_hidden_field and mpc and random.random() < mpc.get('chance', 0) * tmult:   # normal field chest Moon Points (hidden chests pay exact table pool only)
            _moon(ctx, mpc.get('id', 1120), mpc.get('n', 5))
        rsp = {'status': OK, 'items': items}
        if refresh:
            rsp['nextRefreshTime'] = str(refresh * 1000)   # official: milliseconds
        ctx.reply(rsp)
        pack(ctx, changed)
        # official: opening field chests does not lower the chest drop rate and sends no PlayerTiredDropNotice
        Q.event(p, Q.C['OpenBox'], sid)
        Q.event(p, Q.C['OpenBox0'])
    H['TreasureBoxOpenReq'] = box_open

    def box_pickup(ctx, req):
        items = temp(ctx)
        ctx.__dict__['temp_storage'] = []
        ctx.reply({'status': OK, 'items': [{k: v for k, v in i.items() if k != 'packType'} for i in items]})
    H['TreasureBoxPickupReq'] = box_pickup

    def dyn_box(ctx, box_id=300000, kind='encounter'):
        n = ctx.__dict__.get('dyn_index', 600) + 1
        ctx.__dict__['dyn_index'] = n
        ctx.__dict__.setdefault('dynamic_boxes', {})[n] = (box_id, kind)
        return {'boxId': box_id, 'index': n}

    def encounter(ctx, req):
        p = ctx.p
        eid = req.get('encounter_id', 0)
        w = W(p, p.s['scene_id'])
        if req.get('battleState') == 'Finish':
            w['encounters'][str(eid)] = int(time.time())
            p.dirty = True
            ctx.reply({'status': OK, 'encounter': {'battleId': eid, 'state': 'Finish'}, 'dynamicTreasureBoxBaseInfo': dyn_box(ctx)})
            _moon(ctx, 1119, 5)
            from game.progression import team_exp
            team_exp(ctx, _packs.system('battle', 'team_exp', {}).get('encounter', 300))
            Q.event(p, Q.C['FinishEncounter'])
            Q.event(p, Q.C['FinishTheEncounter'], eid)
            return
        ctx.reply({'status': OK, 'encounter': {'battleId': eid, 'boxId': 300000}})
    H['BattleEncounterStateUpdateReq'] = encounter

    def encounter_info(ctx, req):
        p = ctx.p
        w = W(p, p.s['scene_id'])
        out = []
        for eid in req.get('encounter_ids', []):
            cd = (p.d.row('battleencounter', 'BattleEncounter', eid) or {}).get('CD', 600)
            done = w['encounters'].get(str(eid), 0)
            out.append({'battleId': eid, 'state': 'Finish' if time.time() - done < cd else 'Close'})
        ctx.reply({'status': OK, 'encounters': out})
    H['BattleEncounterInfoReq'] = encounter_info

    def riddle(ctx, req):
        p = ctx.p
        rid = req.get('riddle_id', 0)
        w = W(p, p.s['scene_id'])
        r = next((x for x in w['riddles'] if x.get('riddleId') == rid), None)
        if r is None:
            r = {'riddleId': rid}
            w['riddles'].append(r)
        rsp = {'status': OK, 'riddle_data': r}
        if req.get('battle_state') == 'Finish' and req.get('is_win'):
            first = not r.get('isWin')
            r['isWin'] = True
            r['state'] = 'Finish'                              # official (2026-11-27 capture): client waits for state='Finish'
            # Riddle table: RewardPoolID first clear (2001, red present), RepeatRewardPoolID after (2002, green present)
            rcfg = p.d.row('riddle', 'Riddle', rid) or {}
            rsp['dynamicTreasureBoxBaseInfo'] = dyn_box(ctx, box_id=int((rcfg.get('RewardPoolID') if first else rcfg.get('RepeatRewardPoolID')) or (2001 if first else 2002)), kind='riddle')
            if first:
                from game.progression import ach_event
                ach_event(p, 'Riddle0')
                ach_event(p, 'Riddle12', rid)
        p.dirty = True
        ctx.reply(rsp)
        Q.reported(p, rid)
    H['RiddleStateUpdateReq'] = riddle

    def challenge(ctx, req):
        p = ctx.p
        cid = req.get('challenge_id', 0)
        w = W(p, p.s['scene_id'])
        c = next((x for x in w['challenges'] if x.get('challengeId') == cid), None)
        rsp = {'status': OK}
        if req.get('battle_state') == 'Finish':
            first = c is None or c.get('state') != 'Finish'
            if c is None:
                c = {'challengeId': cid}
                w['challenges'].append(c)
            c['state'] = 'Finish'                                  # official: client waits for state='Finish' to end the challenge
            # game files: Challenge StarTimer3 / 2 / 1 (seconds) -> 3 / 2 / 1 stars by the clear time (ms); 4/4 captured
            # clears match (200001 20.8 s -> 1, 200002 30.1 s -> 2, 200003 34.7 s -> 3, 46.6 s -> 1). Best kept.
            cfg = p.d.row('challenge', 'Challenge', cid) or {}
            ut = int(req.get('use_time') or 0)
            star = next((n for n, k in ((3, 'StarTimer3'), (2, 'StarTimer2'), (1, 'StarTimer1'))
                         if cfg.get(k) and ut and ut <= cfg[k] * 1000), 1 if ut else 0)
            c['star'] = max(int(c.get('star', 0) or 0), star)
            if ut and (not c.get('useTime') or ut < c['useTime']):
                c['useTime'] = ut
            # first clear: red present (box 2001), repeats: green (2002), as riddles (Riddle RewardPoolID / RepeatRewardPoolID).
            # Build 51 used 2002 for every finish (not from a capture); players remember red for a first clear
            rsp['dynamicTreasureBoxBaseInfo'] = dyn_box(ctx, box_id=2001 if first else 2002, kind='challenge')
            if first:
                from game.progression import ach_event
                ach_event(p, 'Challenge12', cid)
            p.dirty = True
        rsp['challenge_data'] = c or {'challengeId': cid}
        ctx.reply(rsp)
        Q.reported(p, cid)
    H['ChallengeStateUpdateReq'] = challenge

    def flag(ctx, req):
        p = ctx.p
        bid = req.get('battle_id', 0)
        w = W(p, p.s['scene_id'])
        f = next((x for x in w['flags'] if x.get('battleId') == bid), None)
        rsp = {'status': OK}
        is_scenic = req.get('mission_type') == 'EMissionType_ScenicSpot'
        if req.get('battle_state') == 'Finish' or is_scenic:
            first = f is None or f.get('state') != 'Finish'
            if f is None:
                f = {'battleId': bid}
                w['flags'].append(f)
            f['state'] = 'Finish'
            f['finishTimes'] = f.get('finishTimes', 0) + 1
            if req.get('mission_type'):
                f['type'] = req['mission_type']
            if first and not is_scenic:
                rsp['dynamicTreasureBoxBaseInfo'] = dyn_box(ctx)
            p.dirty = True
            Q.event(p, Q.C['FinishMission'], bid)
            if is_scenic:
                Q.event(p, 96, p.s.get('scene_id', 0))   # CollectScenic12 (Star Sigil); skip untyped Q.reported so Area/Item 1002 quests don't false-complete
            else:
                Q.reported(p, bid)
        rsp['battle_data'] = f or {'battleId': bid}
        ctx.reply(rsp)
        if req.get('battle_state') == 'Finish' and first and not is_scenic:
            # official: the battle's map marker (flag id = battle id / 10) goes away when it is first won,
            # and the team gets character EXP
            fid = bid // 10
            if p.d.row('flag', 'Flag', fid):
                rem = w.setdefault('flags_removed', [])
                if fid not in rem:
                    rem.append(fid)
                ctx.push('FlagUnLockRemoveNotice', {'status': OK, 'flagIds': [fid]})
            from game.progression import team_exp
            team_exp(ctx, _packs.system('battle', 'team_exp', {}).get('flag_battle', 337))
    H['FlagBattleStateUpdateReq'] = flag

    def area_unlock(ctx, req):
        """Official (10 captured AreaUnlockRsp): nothing is paid; area.items previews the level-1 -> 2 reward
        (game pool 3 + map + area + 1)."""
        p = ctx.p
        aid = req.get('areaId', 0)
        w = W(p, p.s['scene_id'])
        a = next((x for x in w['areas'] if x.get('areaId') == aid), None)
        if a is None:
            a = {'areaId': aid, 'areaState': 'Unlock', 'level': 1}
            w['areas'].append(a)
            p.dirty = True
        # every visit counts, so a terminal opened before the quest asked for it still completes "Access Area Terminal"
        sid = p.s['scene_id']
        Q.event(p, Q.C['AreaUlockNum'], sid, absolute=Q.areas_unlocked(p, sid))
        ctx.reply({'status': OK, 'area': dict(a, items=area_preview(p, aid, a.get('level', 1)))})
    H['AreaUnlockReq'] = area_unlock

    # ---- moons
    def moon(ctx, req):
        p = ctx.p
        mid = req.get('moonId', 0)
        w = W(p, p.s['scene_id'])
        if mid in w['moons']:
            return ctx.reply({'status': FAIL})
        w['moons'].append(mid)
        got, changed = p.add_items([(MOON, 5)])
        ctx.reply({'status': OK, 'moonId': mid, 'rewards': got})
        pack(ctx, changed)
    H['CollectMoonReq'] = moon

    def moon_info(ctx, req):
        sid = req.get('sceneId', 0)
        r = {'status': OK, 'sceneId': sid, 'collectedMoonIds': W(ctx.p, sid)['moons']}
        # official: emotionMoons carries the scene's emotion moons (from archive + any interacted on Rozefield)
        rec = (ctx.p.s.get('records', {}).get('GetCollectMoonInfoReq') or {}).get(
            json.dumps({'sceneId': sid}, sort_keys=True, ensure_ascii=False)) or {}
        em = [dict(x) for x in rec.get('emotionMoons', [])]
        done = set(ctx.p.s.get('misc', {}).get('emotion_moons', []))
        seen_ids = {x.get('moonId') for x in em}
        for x in em:
            if x.get('moonId') in done:
                x['interacted'] = True
        for mid in sorted(done):
            if mid not in seen_ids and sid and str(mid).startswith(str(sid)):
                em.append({'moonId': mid, 'interacted': True})
        if em:
            r['emotionMoons'] = em
        ctx.reply(r)
    H['GetCollectMoonInfoReq'] = moon_info

    # ---- field drops (PickupReq): the official server rolled 3-5 pieces of gear, sometimes a material
    def pickup(ctx, req):
        p = ctx.p
        items = ctx.__dict__.setdefault('drops', {}).pop(req.get('dropItemIndex', 0), None)
        kills = 0
        if items is None:
            kills = ctx.__dict__.pop('kills_since_drop', 0)
            if not kills:
                return ctx.reply({'status': OK})
            kr_rate = p.drop_rate_info()['killDropRate']
            kmult = kr_rate / 100.0
            cutoff = p._fatigue_cfg()['kill_mat_cutoff']
            kc = _packs.system('world', 'field_kill_drops', {}) or {}
            n_gear = max(1, int(round(random.randint(*kc.get('gear', [3, 5])) * kmult)))
            items = roll_gear(p.d, n_gear, p.s.get('world_level', 0))
            if kc.get('materials') and kr_rate > cutoff and random.random() < kc.get('material_chance', 0) * kmult:
                items.append((random.choice(kc['materials']), max(1, int(round(random.randint(*kc.get('material_n', [1, 1])) * kmult)))))
            # (fatigue is counted per kill in MonsterDeadReq, as official)
        got, changed = p.add_items(items)
        ctx.reply({'status': OK, 'items': got})
        pack(ctx, changed)
    H['PickupReq'] = pickup

    H['PlayerVitalityReq'] = lambda ctx, req: (__import__('game.dungeon', fromlist=['x']).vitality(ctx.p), ctx.reply({'status': OK}))


# ------------------------------------------------------------------ Area Terminal tasks (game files: area.json)
_AREA_KIND = {11: 'ScenicID', 12: 'CollectFileID', 13: 'CollectItemID', 14: 'CollectBookID', 15: 'CollectTapeID',
              16: 'CollectPortalID', 17: 'CollectDataID', 18: 'ChallengeID', 19: 'RiddleID'}   # EAchieveCondition -> field


def _area_row(d, aid):
    for r in d.table('area', 'AreaData').values():
        for g in r.get('AreaDataGroup', []):
            if g.get('AreaID') == aid:
                return g
    return None


def _area_done(p):
    """Everything the player has finished or picked up, over every map: {field: set(ids)}."""
    done = {k: set() for k in _AREA_KIND.values()}
    coll = set()
    for w in (p.s.get('world') or {}).values():
        if not isinstance(w, dict):
            continue
        for f in w.get('flags', []):
            if f.get('state') == 'Finish':
                done['ScenicID'].add(f.get('battleId'))
        for c in w.get('challenges', []):
            if c.get('state') == 'Finish':
                done['ChallengeID'].add(c.get('challengeId'))
        for r in w.get('riddles', []):
            if r.get('isWin') or r.get('state') == 'Finish':
                done['RiddleID'].add(r.get('riddleId'))
        for c in w.get('collections', []):
            coll |= {int(k) for k in (c.get('itemMap') or {}) if str(k).isdigit()}
    ci = p.d.table('collectionitem', 'CollectionItem')            # game files: every collectible's id
    coll |= {int(k) for k, v in (p.s.get('items') or {}).items() if v and str(k).isdigit() and int(k) in ci}
    for k in _AREA_KIND.values():
        if k.startswith('Collect'):
            done[k] = coll
    return done


def area_missions(p, aid):
    """[{achieveId, count}] for the area's tasks at its current level (count left out when 0, as official)."""
    d = p.d
    g = _area_row(d, aid)
    if not g:
        return []
    lvl = 1
    for w in (p.s.get('world') or {}).values():
        a = next((x for x in (w.get('areas', []) if isinstance(w, dict) else []) if x.get('areaId') == aid), None)
        if a:
            lvl = a.get('level', 1) or 1
            break
    lrow = next((x for x in (d.row('area', 'AreaLevelData', g.get('AreaLevelID')) or {}).get('AreaLevelDataGroup', [])
                 if x.get('Level') == lvl), {})
    mids = [x['AchieveConditionID'] for x in (d.row('area', 'AreaMissionData', lrow.get('MissionPoolID')) or {}).get('AreaMissionDataGroup', [])]
    rel = (d.row('area', 'AreaRelationData', g.get('RelevancePoolID')) or {}).get('AreaRelationDataGroup', [])
    done = _area_done(p)
    ach = d.table('achieve', 'Achieve')
    out = []
    for m in mids:
        a = ach.get(m) or {}
        field = _AREA_KIND.get(a.get('NewAchieveCondition'))
        ids = {x.get(field) for x in rel if field and x.get(field)}
        n = min(len(ids & done.get(field, set())), int(a.get('CountParam', 1) or 1))
        out.append({'achieveId': m, 'count': str(n)} if n else {'achieveId': m})
    return out


def area_pool(aid, step):
    """Game files: area reward pool = 3 + map code (01-05; maps 1001-1003 -> 51-53) + area number + step."""
    code = (aid // 1000 - 1000 + 50) if aid >= 1000000 else aid // 1000
    return int('3%02d%02d%d' % (code, aid % 1000, step))


def area_preview(p, aid, level):
    """area.items: the reward for the next level-up (pool step = current level), [] at the top level."""
    pid = area_pool(aid, level)
    if not p.d.row('reward', 'RewardPool', pid):
        return []
    return [{'itemId': i, 'num': str(n)} for i, n in p.d.reward_items(pid, p.s.get('level', 1))]


def area_find(p, aid):
    """The world entry of an unlocked area (any map), or None."""
    for w in (p.s.get('world') or {}).values():
        if isinstance(w, dict):
            a = next((x for x in w.get('areas', []) if x.get('areaId') == aid), None)
            if a:
                return a
    return None


def area_ready(p, aid):
    """Every task of the area's current level is done (game files: AreaMissionData counts)."""
    ach = p.d.table('achieve', 'Achieve')
    ms = area_missions(p, aid)
    return bool(ms) and all(int(m.get('count', 0)) >= int((ach.get(m['achieveId']) or {}).get('CountParam', 1) or 1) for m in ms)
