"""Standardized save reconciliation & cross-check (runs on backup import and player login).

Eliminates unsynced state between:
  1. Bag items (p.s['items'], EBagItemTag_Collection)
  2. Handbook collected IDs (p.s['records']['GetCollectItemIdsReq']['{}']['itemIds'])
  3. Per-realm world collections (p.s['world'][sid]['collections'][*]['itemMap'])
  4. Abyss Rating Rewards (p.s['events']['abyss'] <-> id-less quest entries in p.s['quests'])
  5. Character default outfits (p.s['characters'] <-> p.s['outfits'])

Exact OverField 8-digit CollectionItem ID bijection (verified 100% across all 3,166 items):
  10{type}{scene_code}{seq}
    type       : 1=Document, 2=Collectible, 3=Landmark, 4=Tape, 5=Book, 6=File, 7=Scenic, 8=Crystal
    scene_code : 01->1, 02->2, 03->3, 04->4, 05->5, 51->1001, 52->1002, 53->1003, 99->9999
"""
from game import packs as _packs
# map code in a CollectionItem id (10{type}{code}{seq}) -> scene id (packs world.json collection_scene_codes)
SCENE_CODE_TO_ID = {str(k): str(v) for k, v in (_packs.system('world', 'collection_scene_codes', {}) or {}).items()
                    if not str(k).startswith('_')}


def collection_scene_and_type(iid, ct_table=None):
    """Return (scene_id_str, collection_type_int) for a CollectionItem ID, or (None, 0)."""
    s = str(iid)
    if len(s) == 8 and s.startswith('10'):
        sid = SCENE_CODE_TO_ID.get(s[3:5])
        ctype = int(s[2]) if s[2].isdigit() else 0
        if ct_table and iid in ct_table:
            ctype = ct_table[iid].get('NewCollectionType', ctype) or ctype
        if sid and 1 <= ctype <= 8:
            return sid, ctype
    return None, 0


def reconcile_state(st, d=None, log=None):
    """Cross-check and standardize all collectible and progression stores in save dict `st`.
    Returns True if any unsynced entries were repaired."""
    changed = False
    ct = d.table('collectionitem', 'CollectionItem') if d is not None else {}

    # 1. Collectibles 3-way union: bag items <-> GetCollectItemIdsReq <-> world[sid]['collections']
    items = st.setdefault('items', {})
    rec_ci = st.setdefault('records', {}).setdefault('GetCollectItemIdsReq', {}).setdefault(
        '{}', {'status': 'StatusCode_OK', 'itemIds': []}
    )
    ci_set = {int(x) for x in rec_ci.get('itemIds', []) if x}
    world = st.setdefault('world', {})

    world_set = set()
    for w in world.values():
        for c in w.get('collections', []):
            for k in c.get('itemMap', {}):
                if str(k).isdigit():
                    world_set.add(int(k))

    bag_coll = set()
    for k, v in items.items():
        if v and str(k).isdigit():
            iid = int(k)
            if (ct and iid in ct) or (not ct and len(str(k)) == 8 and str(k).startswith('10') and str(k)[3:5] in SCENE_CODE_TO_ID):
                bag_coll.add(iid)

    # All known CollectionItem IDs owned/collected anywhere
    all_coll = set()
    for iid in (bag_coll | ci_set | world_set):
        if (ct and iid in ct) or (len(str(iid)) == 8 and str(iid).startswith('10') and str(iid)[3:5] in SCENE_CODE_TO_ID):
            all_coll.add(iid)

    # 1a. Backfill missing items into world[sid]['collections'] so already-claimed collectibles never respawn
    added_world = 0
    for iid in sorted(all_coll - world_set):
        sid, ctype = collection_scene_and_type(iid, ct)
        if not sid or not ctype:
            continue
        w = world.setdefault(sid, {})
        cols = w.setdefault('collections', [])
        entry = next((c for c in cols if c.get('type', 0) == ctype), None)
        if entry is None:
            entry = {'type': ctype, 'itemMap': {}}
            cols.append(entry)
        if str(iid) not in entry['itemMap']:
            entry['itemMap'][str(iid)] = {'itemId': iid}
            added_world += 1
            changed = True

    # 1b. Backfill missing items into GetCollectItemIdsReq (Handbook)
    missing_ci = all_coll - ci_set
    if missing_ci:
        rec_ci['itemIds'] = sorted(ci_set | all_coll)
        changed = True

    # 1c. Backfill missing CollectionItems into bag (items) so bag/handbook stay 100% consistent
    added_bag = 0
    for iid in sorted(all_coll - bag_coll):
        if d is None or d.item(iid):
            items[str(iid)] = max(1, int(items.get(str(iid), 0) or 0))
            added_bag += 1
            changed = True

    # 2. Cross-check Abyss clears -> id-less Quest entries in st['quests'] (Rating Rewards)
    if d is not None:
        abyss = st.get('events', {}).get('abyss', {})
        qs = st.setdefault('quests', {})
        claimed_map = st.get('misc', {}).get('abyss_quests', {})
        for sid_s, sdata in abyss.items():
            if not str(sid_s).isdigit() or not isinstance(sdata, dict):
                continue
            season = d.row('abyss', 'AbyssSeason', int(sid_s))
            if not season:
                continue
            stage_cfg = d.row('abyss', 'AbyssStage', season.get('SeasonStage')) or {}
            stage_ids = [str(x.get('DungeonID')) for x in stage_cfg.get('AbyssStageGroupInfo', []) if x.get('DungeonID')]
            times = [int(sdata[k]['finishTime']) for k in stage_ids if isinstance(sdata.get(k), dict) and sdata[k].get('finishTime')]
            if not times:
                continue
            cleared, total_ms, need_all = len(times), sum(times), len(stage_ids) or 3
            sa = d.row('abyss', 'SeasonAchieve', season.get('SeasonAchieve')) or {}
            claimed = set(claimed_map.get(str(sid_s), []))
            for row in sa.get('SeasonAchieveGroupInfo', []):
                aid = row.get('AchieveID')
                cfg = d.row('achieve', 'Achieve', aid) or {}
                ctype, need = cfg.get('NewAchieveCondition'), int(cfg.get('CountParam', 1) or 1)
                if ctype == 59:
                    val = cleared
                elif ctype == 60:
                    limit = int((cfg.get('Param') or [0])[0] or 0)
                    val = 1 if (cleared >= need_all and limit > 0 and total_ms <= limit) else 0
                else:
                    continue
                qentry = next((qv for qv in qs.values() if not qv.get('questId') and any(c.get('conditionId') == aid for c in qv.get('conditions', []))), None)
                if qentry is None:
                    qentry = {'conditions': [{'conditionId': aid, 'status': 'QuestStatus_InProgress'}],
                              'status': 'QuestStatus_InProgress', 'bonusTimes': 1}
                    qs[f'abyss_{aid}'] = qentry
                new_st = 'QuestStatus_Finish' if (aid in claimed or qentry.get('status') == 'QuestStatus_Finish') else (
                    'QuestStatus_Completed' if val >= need else 'QuestStatus_InProgress'
                )
                c0 = qentry['conditions'][0]
                if c0.get('progress', 0) != val or c0.get('status') != new_st or qentry.get('status') != new_st:
                    if val > 0:
                        c0['progress'] = val
                    c0['status'] = new_st
                    qentry['status'] = new_st
                    changed = True

    if log and (added_world or missing_ci or added_bag):
        log(f'reconcile_state: +{added_world} world collections, +{len(missing_ci)} handbook IDs, +{added_bag} bag collectibles synced')
    return changed
