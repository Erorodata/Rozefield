"""Dungeons (story, resource, abyss...), vitality, and monster drops.

Flow seen on the official server: DungeonEnterReq -> DungeonEnterRsp(team, dungeon_data); DungeonOperateReq START;
MonsterDeadReq...; DungeonOperateReq END -> consumeTime; DungeonFinishReq -> rewards + dungeon_data;
DungeonExitReq -> scene_id, then the player is put back in the world (ChangeSceneChannelRsp + SceneDataNotice).

Rewards: Dungeon.RewardID (story dungeons, reward pool) or ManualShowReward[ShowRewardID] (resource dungeons:
the items the dungeon screen shows, ShowNum each). Resource dungeons cost ItemID/ItemNum (vitality, item 10),
charged when the reward is paid. Vitality regenerates 1 per Player_Recover_Vitality_Second up to the max.
"""
import logging
import random
import time

from game import quests as Q

OK, FAIL = 'StatusCode_OK', 'StatusCode_FAIL'
VITALITY = 10


def plaza_theme(now=None):
    """Plaza stage theme showing now, from the client patch's rotation (qol.json plaza_stage.rotation: slots of
    `minutes` from `start`, cycling `themes`, for `days`). None outside the rotation or with it off."""
    from game import packs as _pk
    rot = (_pk.qol('plaza_stage', 'rotation') or {})
    if not (rot.get('enabled') and rot.get('themes')):
        return None
    try:
        start = time.mktime(time.strptime(rot['start'], '%Y-%m-%d %H:%M:%S'))
    except (KeyError, ValueError):
        return None
    t = (now or time.time()) - start
    if t < 0 or t >= int(rot.get('days', 1)) * 86400:
        return None
    return int(rot['themes'][int(t // (int(rot.get('minutes', 10)) * 60)) % len(rot['themes'])])


def event_dungeon_open(did, now=None):
    """Seasonal event dungeons (world.json event_dungeons) are open only while the plaza shows their theme."""
    from game import packs as _pk
    theme = ((_pk.system('world', 'event_dungeons', {}) or {}).get('dungeon_theme') or {}).get(str(did))
    return theme is None or plaza_theme(now) == int(theme)


def vitality(p):
    """Lazy regen of vitality (item 10); cap follows level.json PlayerLevel[lv].PlayerVitality (120..150)."""
    d = p.d
    plv = d.row('level', 'PlayerLevel', p.s.get('level', 1)) or {}
    mx = int(plv.get('PlayerVitality') or (d.config('Player_Vitality_Max_Count', ['120']) or ['120'])[0])
    step = int((d.config('Player_Recover_Vitality_Second', ['600']) or ['600'])[0]) or 600
    now = int(time.time())
    last = p.s.get('vit_t')
    if last is None:
        p.s['vit_t'] = now
        if p.count(VITALITY) < mx and not p.s.get('vit_init'):
            p.s['items'][str(VITALITY)] = mx
        p.s['vit_init'] = True
        p.dirty = True
        return p.count(VITALITY)
    gain = (now - last) // step
    if gain > 0:
        have = p.count(VITALITY)
        if have < mx:
            p.s['items'][str(VITALITY)] = min(mx, have + gain)
        p.s['vit_t'] = last + gain * step
        p.dirty = True
    return p.count(VITALITY)


def dstate(p, did):
    return p.s.setdefault('dungeons', {}).setdefault(str(did), {'dungeonId': did, 'enterTimes': 0, 'exitTimes': 0, 'finishTimes': 0})


def rewards_of(p, cfg):
    d = p.d
    if cfg.get('RewardID'):
        return d.reward_items(cfg['RewardID'], p.s['level'])
    show = d.row('manual', 'ManualShowReward', cfg.get('ShowRewardID', 0)) or {}
    out = []
    for it in show.get('ManualRewardItems', []):
        if it.get('ItemID'):
            out.append((it['ItemID'], it.get('ShowNum') or random.randint(1, 3)))
    return out


import json as _json, os as _os
try:
    DUNGEON_STARTS = _json.load(open(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), 'dungeon_starts.json'), encoding='utf-8'))
except OSError:
    DUNGEON_STARTS = {}   # start points recorded from official DungeonEnterRsp (dungeon id -> char slot -> Pos/Rot)


try:
    DUNGEON_BOXES = _json.load(open(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), 'dungeon_boxes.json'), encoding='utf-8'))
except OSError:
    DUNGEON_BOXES = {}   # official DungeonEnterRsp.treasureBoxes per dungeon (39 recorded)


def dungeon_boxes(p, did):
    """The chests of a dungeon as official sends them on entry: [{index, boxId, type}], opened ones marked Open.
    Recorded lists first; otherwise the dungeon's chests from the TreasureBox table ('2'+id+nn / nnn, '3'+id)."""
    lst = DUNGEON_BOXES.get(str(did))
    if lst is None:
        ds = str(did)
        dungeons = p.d.table('dungeon', 'Dungeon')
        ids = []
        for i in sorted(p.d.table('treasurebox', 'TreasureBox')):
            s = str(i)
            if s == '3' + ds:
                ids.append(i)
            elif s.startswith('2' + ds) and len(s) in (len(ds) + 3, len(ds) + 4):
                if len(ds) == 5 and len(s) == 9 and s[1:7].isdigit() and int(s[1:7]) in dungeons and s.endswith('01'):
                    continue
                ids.append(i)
            elif not ds.startswith(('1', '2', '3', '4')) and s.startswith(ds) and len(s) in (len(ds) + 2, len(ds) + 3):
                if len(ds) == 5 and len(s) == 8 and s[:6].isdigit() and int(s[:6]) in dungeons and s.endswith('02'):
                    continue
                if len(ds) == 6 and len(s) == 8 and not s.endswith('02') and ds[:5].isdigit() and int(ds[:5]) in dungeons:
                    continue
                ids.append(i)
        lst = [{'index': n, 'boxId': i, 'type': 'ETreasureBoxType_Normal'} for n, i in enumerate(ids)]
    opened = set(dstate(p, did).get('openedBoxes', []))
    out = []
    for b in lst:
        e = {k: v for k, v in b.items() if v or k == 'boxId'}
        if b.get('index', 0) in opened:
            e['state'] = 'TreasureBoxState_Open'
        out.append(e)
    return out


TASK_COIN, TASK_KILL_TYPE, TASK_KILL, TASK_CHEST = 34, 41, 42, 167   # EAchieveCondition of dungeon tasks


def dungeon_tasks(p, did):
    """The dungeon's task list (DungeonQuest of Dungeon.DengeonQuestID): [(achieve row, active)]."""
    cfg = p.d.row('dungeon', 'Dungeon', did) or {}
    q = p.d.row('dungeon', 'DungeonQuest', cfg.get('DengeonQuestID', 0)) or {}
    ach = p.d.table('achieve', 'Achieve')
    return [(ach.get(i['AchieveConditionID']) or {'ID': i['AchieveConditionID']}, i.get('Active', False))
            for i in q.get('DungeonQuestGroupInfo', [])]


def task_list(ds):
    return [{'achieveId': int(k), 'count': str(v)} for k, v in (ds.get('tasks') or {}).items()]


def task_event(ctx, ctype, key=None):
    """Dungeon tasks (official, Lakeheart Isle capture): find the Yellow Stars, open the chests along the way,
    defeat a kind of monster, defeat the boss. Each step is an AchieveNotice; all done -> allTaskFinished."""
    p = ctx.p
    did = ctx.__dict__.get('dungeon_id')
    if not did:
        return
    ds = dstate(p, did)
    tasks = ds.setdefault('tasks', {})
    changed = []
    for a, _ in dungeon_tasks(p, did):
        if a.get('NewAchieveCondition') != ctype:
            continue
        par = a.get('Param') or []
        if len(par) > 1 and key is not None and par[1] != key and ctype != TASK_CHEST:
            continue
        need = int(a.get('CountParam', 1) or 1)
        cur = tasks.get(str(a['ID']), 0)
        if cur >= need:
            continue
        tasks[str(a['ID'])] = cur + 1
        changed.append({'achieveId': a['ID'], 'count': str(cur + 1)})
    if changed:
        rows = dungeon_tasks(p, did)
        if rows and all(tasks.get(str(a['ID']), 0) >= int(a.get('CountParam', 1) or 1) for a, _ in rows):
            ds['allTaskFinished'] = True
        p.dirty = True
        ctx.push('AchieveNotice', {'status': OK, 'achieves': changed})


def is_final_box(p, did, box_id):
    """The run's reward chest: reward type 2 in the table, or a resource dungeon's single chest ('3'+id)."""
    cfg = p.d.row('treasurebox', 'TreasureBox', box_id) or {}
    return cfg.get('NewTreasureBoxRewardType') == 2 or str(box_id) == '3' + str(did) or not box_id


def register(H, pack, enter_scene, scene_player):
    def enter(ctx, req, repeat=False):
        p = ctx.p
        did = ctx.__dict__.get('dungeon_id') if repeat else req.get('dungeon_id', 0)
        cfg = p.d.row('dungeon', 'Dungeon', did)
        if not cfg or cfg.get('NeedPlayerLevel', 1) > p.s['level']:
            return ctx.reply({'status': FAIL})
        if not repeat and not event_dungeon_open(did):
            logging.getLogger('rozefield').info('[%s] event dungeon %s refused: the plaza is not showing its theme', p.s.get('name'), did)
            return ctx.reply({'status': FAIL})
        if cfg.get('ItemID') and cfg.get('ItemNum') and (vitality(p) if cfg['ItemID'] == VITALITY else p.count(cfg['ItemID'])) < cfg['ItemNum']:
            return ctx.reply({'status': FAIL})
        ds = dstate(p, did)
        ds['enterTimes'] += 1
        ds['lastEnterTime'] = str(int(time.time()))
        chars = {k: req.get(k) for k in ('char1', 'char2', 'char3') if req.get(k)} or \
            {k: v for k, v in p.s['team'].items() if k in ('char1', 'char2', 'char3') and v}
        if not repeat:
            ctx.__dict__['dungeon_return'] = (p.s['scene_id'], p.s.get('channel_label'), req.get('Pos'), req.get('Rot'))
        ctx.__dict__.update(dungeon_id=did, dungeon_start=time.time(), dungeon_kills=0, dungeon_time=0, dungeon_total=0, dungeon_box_open=False)
        saved_team = dict(p.s['team'])
        p.s['team'] = dict(chars)
        try:
            sp_team = scene_player(p).get('team') or {}
        finally:
            p.s['team'] = saved_team
        team = {}
        is_abyss = 99030000 <= int(did or 0) < 99100000
        start = DUNGEON_STARTS.get(str(did)) or (DUNGEON_STARTS.get('99031901') if is_abyss else {}) or {}
        for slot, cid in chars.items():
            # Include full outfitPreset (with saved dyeSchemes), appearance, weapon, and stats so dyed outfits stay locked.
            sc = dict(sp_team.get(slot) or {'char_id': cid})
            sc['char_id'] = cid
            # Never leak overworld last_pos into a dungeon; use exact dungeon start point (Abyss arena floor y=897).
            sc.pop('Pos', None)
            sc.pop('Rot', None)
            if start.get(slot):
                sc.update(start[slot])
            elif start.get('char1'):
                sc.update(start['char1'])
            team[slot] = sc
            ds[slot] = cid
        if req.get('Pos'):
            ds['pos'] = req['Pos']
        if req.get('Rot'):
            ds['rot'] = req['Rot']
        p.dirty = True
        ctx.reply({'status': OK, 'team': team, 'dungeon_data': dict({k: v for k, v in ds.items() if k not in ('openedBoxes', 'tasks')}, monsters=[0]),
                   'treasureBoxes': dungeon_boxes(p, did)})   # official: every dungeon entry lists its chests
    H['DungeonEnterReq'] = enter
    H['DungeonRepeatEnterReq'] = lambda ctx, req: enter(ctx, req, repeat=True)

    def operate(ctx, req):
        if req.get('operateType') == 'END':
            took = int((time.time() - ctx.__dict__.get('dungeon_start', time.time())) * 1000)
            ctx.__dict__['dungeon_time'] = took
            ctx.__dict__['dungeon_total'] = ctx.__dict__.get('dungeon_total', 0) + took   # Abyss: team 1 + team 2
            cfg = ctx.d.row('dungeon', 'Dungeon', ctx.__dict__.get('dungeon_id', 0)) or {}
            star = 1 + sum(1 for k in ('StarTimer2', 'StarTimer3') if cfg.get(k) and took / 1000 <= cfg[k])
            ctx.__dict__['dungeon_star'] = star
            return ctx.reply({'status': OK, 'consumeTime': str(took), 'star': star})
        ctx.__dict__['dungeon_start'] = time.time()
        ctx.reply({'status': OK})
    H['DungeonOperateReq'] = operate

    def finish(ctx, req):
        p = ctx.p
        did = ctx.__dict__.get('dungeon_id')
        cfg = p.d.row('dungeon', 'Dungeon', did or 0)
        if not cfg:
            return ctx.reply({'status': FAIL})
        ds = dstate(p, did)          # rewards: the final chest (world.box_open, loc DUNGEON), as on the official server
        ds['finishTimes'] += 1
        ds['lastFinishTime'] = str(ctx.__dict__.get('dungeon_time', 0))
        if not dungeon_tasks(p, did):       # dungeons without tasks count as all done
            ds['allTaskFinished'] = True
        ret = ctx.__dict__.get('dungeon_return') or (p.s['scene_id'], None, None, None)
        Q.event(p, Q.C['DungeonPass'], did)
        Q.reported(p, did)
        from game.progression import battle_won
        battle_won(p)
        p.dirty = True
        ctx.reply({'status': OK, 'scene_id': ret[0], 'dungeon_data': dict({k: v for k, v in ds.items() if k not in ('openedBoxes', 'tasks')}, monsters=[0])})
        if True:   # DungeonFinishReq has no fields: it is only sent on a clear
            try:
                from game.events import moon_reward
                moon_reward(ctx, 1119, 5)
            except Exception:
                pass
    H['DungeonFinishReq'] = finish

    def exit_(ctx, req):
        p = ctx.p
        did = ctx.__dict__.pop('dungeon_id', None)
        if did:
            dstate(p, did)['exitTimes'] += 1
        ret = ctx.__dict__.pop('dungeon_return', None) or (p.s['scene_id'], p.s.get('channel_label'), None, None)
        if ret[2]:
            from game.handlers import set_pos, PUBLIC_SCENE
            set_pos(p.s, ret[2], ret[0], p.s['player_id'] if ret[0] == PUBLIC_SCENE else None)
        ctx.__dict__['temp_storage'] = []
        ctx.reply({'status': OK, 'scene_id': ret[0]})
        r = enter_scene(ctx, ret[0], label=ret[1])
        if r:
            ctx.push('ChangeSceneChannelRsp', {'status': OK, 'scene_id': ret[0], 'channel_id': r[0], 'channel_label': r[1]})
    H['DungeonExitReq'] = exit_

    def view(ctx, req):
        did = req.get('dungeon_id', 0)
        ds = dstate(ctx.p, did)
        rsp = {'status': OK, 'dungeon_data': dict({k: v for k, v in ds.items() if k not in ('openedBoxes', 'tasks')}, monsters=[0])}
        if ds.get('tasks'):
            rsp['taskDataLst'] = task_list(ds)          # official: the dungeon's task progress
        elif (ds.get('enterTimes') or ds.get('finishTimes')) and dungeon_tasks(ctx.p, did):
            rsp['taskDataLst'] = [{'achieveId': a['ID'], 'count': '0'} for a, _ in dungeon_tasks(ctx.p, did)]
        ctx.reply(rsp)
    H['DungeonViewReq'] = view

    def sweep(ctx, req):
        p = ctx.p
        did = req.get('dungeon_id', 0)
        cfg = p.d.row('dungeon', 'Dungeon', did)
        ds = dstate(p, did)
        if not cfg or not cfg.get('IsCanSweep') or not ds['finishTimes']:
            return ctx.reply({'status': FAIL})
        paid = []
        if cfg.get('ItemID') and cfg.get('ItemNum'):
            if cfg['ItemID'] == VITALITY:
                vitality(p)
            paid = p.pay([(cfg['ItemID'], cfg['ItemNum'])])
            if paid is None:
                return ctx.reply({'status': FAIL})
        from game.world import dungeon_chest   # official: a sweep pays what the final chest of a repeat clear holds
        got, changed = p.add_items(dungeon_chest(p, cfg, dict(ds, finishTimes=max(2, ds['finishTimes'] + 1))))
        ds['finishTimes'] += 1
        Q.event(p, Q.C['DungeonPass'], did)
        from game.progression import battle_won
        battle_won(p)
        ctx.reply({'status': OK, 'rewards': got})
        pack(ctx, paid + changed)
    H['DungeonSweepReq'] = sweep

    def vit(ctx, req):
        vitality(ctx.p)
        ctx.reply({'status': OK, 'vitalityBuyNum': ctx.p.s.get('vit_buy', 0), 'items': [{'mainItem': ctx.p.item_info(VITALITY)}]})
    H['PlayerVitalityReq'] = vit

    # ---- monster drops: MonsterCharacterData.RewardPoolID, shown on the ground, picked up with PickupReq
    def monster_dead(ctx, req):
        p = ctx.p
        mid = req.get('monsterId', 0)
        m = p.d.row('monster', 'MonsterCharacterData', mid) or {}
        rsp = {'status': OK}
        if not ctx.__dict__.get('dungeon_id'):
            ctx.__dict__['kills_since_drop'] = ctx.__dict__.get('kills_since_drop', 0) + 1
        if m.get('RewardPoolID'):
            from game import packs as _pk
            skip = (_pk.system('world', 'reward_pools', {}) or {}).get('event_only_groups') or []
            items = p.d.reward_items(m['RewardPoolID'], p.s['level'], owned=p.owned, skip_groups=skip, world_level=p.s.get('world_level', 0))
            if items:
                # exploration fatigue (official, cap 7): each kill that drops loot lowers the kill drop rate by the
                # monster's type (normal 1, elite 5, boss 10; floor 10), in the field and in dungeons; the
                # PlayerTiredDropNotice comes just before the MonsterDeadRsp
                from game import packs as _pk
                wt = ((_pk.system('world', 'exploration_fatigue', {}) or {}).get('kill_weight_by_tag') or {}).get(str(m.get('NewTag', 1)), 1)
                before = p.drop_rate_info()['killDropRate']
                after = p.record_fatigue('kills', wt)
                if after['killDropRate'] != before:
                    ctx.push('PlayerTiredDropNotice', {'status': OK, 'dropRateInfo': after})
                drops = ctx.__dict__.setdefault('drops', {})
                idx = len(drops) + 1
                drops[idx] = items
                rsp['dropItem'] = {'index': idx, 'items': [{'mainItem': p.item_info(i, n)} for i, n in items]}
                ctx.__dict__['kills_since_drop'] = 0
        if req.get('monsterIndex'):
            rsp['monsterIndex'] = req['monsterIndex']    # official echoes it
        ctx.reply(rsp)
        if ctx.__dict__.get('dungeon_id'):
            task_event(ctx, TASK_KILL, mid)
            task_event(ctx, TASK_KILL_TYPE, m.get('NewTag'))
        if not ctx.__dict__.get('dungeon_id') and random.random() < 0.25:   # field kill Moon Points (official id 1101)
            try:
                from game.events import moon_reward
                moon_reward(ctx, 1101, 5)
            except Exception:
                pass
        ctx.__dict__['dungeon_kills'] = ctx.__dict__.get('dungeon_kills', 0) + 1
        Q.event(p, Q.C['KillMonest'], mid)
        Q.event(p, Q.C['KillMonsterNum'])
    H['MonsterDeadReq'] = monster_dead

    def pickup(ctx, req):
        p = ctx.p
        items = ctx.__dict__.setdefault('drops', {}).pop(req.get('dropItemIndex', 0), None)
        if not items:
            return ctx.reply({'status': OK})
        got, changed = p.add_items(items)
        ctx.reply({'status': OK, 'items': got})
        pack(ctx, changed)
    H['PickupReq'] = pickup
