"""Data Sync: count, per value, how much data comes from the game files (or an official capture when the game files
hold nothing). Rows and hand counts: docs/data_sync.json; measured rows are counted here from the code and game tables.
Without the game tables the last measured numbers are used (docs/data_sync_cache.json)."""
import json
import os
import sys

HERE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'server')
DOCS = os.path.join(os.path.dirname(HERE), 'docs')


def _measures():
    sys.path.insert(0, HERE)
    from game.data import Data
    from game import world, packs
    d = Data()
    L = world.layout()
    T = d.table('treasurebox', 'TreasureBox')
    D = d.table('dungeon', 'Dungeon')
    rp = lambda pid: bool(pid) and bool(d.row('reward', 'RewardPool', pid))
    m = {}
    hid = norm = hid_game = norm_game = 0
    scenes = set()
    for sid, v in L.items():
        if not isinstance(v, dict):
            continue
        for b in v.get('treasureBoxes') or []:
            scenes.add(int(sid))
            if world.hidden_chest(d, b['boxId']):
                hid += 1
                hid_game += bool(world.field_hidden_pool(d, b['boxId']))
            else:
                norm += 1
                norm_game += bool(world.explore_chest_pool(d, b['boxId']))
    m['field_hidden'] = (hid, hid_game, 0)
    m['field_normal'] = (norm, norm_game, 0)
    # Sequences of the maps that exist (Dungeon.WorldID is one of the scenes in the layout)
    seq = {k for k, r in D.items() if r.get('WorldID') in scenes and str(r.get('RewardID', '')).endswith('41')}
    sec = sec_g = alo = alo_g = fin = fin_g = 0
    for bid, r in T.items():
        s, rt = str(bid), r.get('NewTreasureBoxRewardType')
        if rt == 4:
            owner = next((k for k in D if D[k].get('WorldID') in scenes and (
                s.startswith('2' + str(k)[:3]) and len(str(k)) == 5 and s[1] == str(k)[0]
                or s.startswith(str(k)) or s.startswith('5' + str(k)[1:]))), None)
            if owner is None:
                continue
            sec += 1
            sec_g += bool(world.dungeon_secret_pool(d, owner, bid))
        elif s[0] == '2' and len(s) >= 8:
            if rt == 1 and s[1:-3].isdigit() and int(s[1:-3]) in seq:
                alo += 1
                alo_g += bool(world.dungeon_along_pool(d, int(s[1:-3]), bid))
            elif rt == 2 and int(s[1:-2]) in seq:
                fin += 1
                pre = world.dungeon_reward_prefix(d, int(s[1:-2]))
                fin_g += rp(int(pre + '21')) if pre else 0
    m['seq_secret'] = (sec, sec_g, 0)
    m['seq_along'] = (alo, alo_g, 0)
    m['seq_final'] = (fin, fin_g, 0)
    res = [k for k, r in D.items() if 100000 <= k < 400000 and r.get('WorldID') in scenes] or \
          [k for k in D if 100000 <= k < 400000]
    obs = world.observed()
    res_game = sum(1 for k in res if world.resource_dungeon_pool(d, k))
    res_cap = sum(1 for k in res if not world.resource_dungeon_pool(d, k) and (str(k) in obs or k in obs))
    m['resource'] = (len(res), res_game, res_cap)
    al = d.table('area', 'AreaLevelData')
    m['area_levels'] = (sum(len(x['AreaLevelDataGroup']) - 1 for x in al.values()),) * 2 + (0,)
    from game import atlas
    cap = packs.system('atlas', 'box_rewards', {}) or {}
    boxes = ab_g = ab_c = 0
    for pg, a in d.table('moonstone', 'StoneAreaData').items():          # real pages only (rows 1-6 are unused copies)
        for b in (d.row('moonstone', 'StoneUnlockData', a.get('UnlockID')) or {}).get('StoneUnlockDataGroupInfo', []):
            if not b.get('StringID'):
                continue                                                 # empty cell
            boxes += 1
            if atlas.file_rewards(d, pg, b['BoxID']):
                ab_g += 1
            elif f"{pg}:{b['BoxID']}" in cap:
                ab_c += 1
    m['atlas_boxes'] = (boxes, ab_g, ab_c)
    m['atlas_pages'] = (len(d.table('moonstone', 'StoneAreaData')), 0, 0)
    m['seq_stars'] = (len(seq), 0, 0)
    n = lambda f, t: len(d.table(f, t))
    m['gacha'] = (n('gacha', 'Info'),) * 2 + (0,)
    m['characters'] = (n('character', 'Character'),) * 2 + (0,)
    m['weapons'] = (n('weapon', 'Weapon'),) * 2 + (0,)
    m['armors'] = (n('armor', 'Armor'),) * 2 + (0,)
    m['monsters'] = (n('monster', 'MonsterCharacterData'),) * 2 + (0,)
    m['quests'] = (n('quest', 'Quest'),) * 2 + (0,)
    return m


def compute():
    """-> (cfg, [(area, [(name, required, game, capture, note)])], totals(required, game, capture))"""
    cfg = json.load(open(os.path.join(DOCS, 'data_sync.json'), encoding='utf-8'))
    cache_f = os.path.join(DOCS, 'data_sync_cache.json')
    try:
        m = _measures()
        json.dump({k: list(v) for k, v in m.items()}, open(cache_f, 'w'), indent=1)
    except (Exception, SystemExit) as e:
        print('game tables not available (%s): using cached data sync numbers' % e.__class__.__name__)
        m = {k: tuple(v) for k, v in (json.load(open(cache_f)) if os.path.exists(cache_f) else {}).items()}
    areas, tr, tg, tc = [], 0, 0, 0
    for a in cfg['areas']:
        rows = []
        for r in a['rows']:
            req, g, c = m.get(r['measure'], (0, 0, 0)) if r.get('measure') else (r['required'], r['game'], r['capture'])
            rows.append((r['name'], req, g, c, r.get('note', '')))
            tr, tg, tc = tr + req, tg + g, tc + c
        areas.append((a['name'], rows))
    return cfg, areas, (tr, tg, tc)


if __name__ == '__main__':
    cfg, areas, (tr, tg, tc) = compute()
    for name, rows in areas:
        print('==', name)
        for r in rows:
            print('  %-50s %6d  game %6d  capture %5d' % r[:4])
    print('Data Sync: %.2f%% (%d game + %d capture of %d)' % ((tg + tc) / tr * 100, tg, tc, tr))
