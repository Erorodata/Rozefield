"""Player account state: creation, inventory, persistence.

State is a plain JSON dict (save/accounts/<uid>.json) so it can be inspected or edited by hand.
"""
import copy, json, os, random, threading, time
import logging
from game import paths
log = logging.getLogger("rozefield")

INSTANCE_TAGS = {  # item tags that are unique instances, stored per instance id
    'EBagItemTag_Weapon': 'weapons', 'EBagItemTag_Armor': 'armors', 'EBagItemTag_Poster': 'posters',
    'EBagItemTag_Pet': 'pets',
}
SAVE_DIR = paths.ACCOUNTS
_REG = os.path.join(SAVE_DIR, '_registry.json')
_lock = threading.Lock()


# Player ids. Imported accounts keep their OFFICIAL id (official ids run from about 1,000,000 to 2,300,000 at
# shutdown), so friends find each other again. Accounts made on Rozefield get ids from LOCAL_ID_START up, a range
# the official game never reached, so a new player can never take an old player's id.
LOCAL_ID_START = 9000001 if not paths.INSTANCE else 9500001   # a second instance's own new accounts never meet the main server's ids


def _registry():
    if os.path.exists(_REG):
        r = json.load(open(_REG, encoding='utf-8'))
    else:
        r = {'next_player_id': LOCAL_ID_START, 'by_uid': {}}
    r['next_player_id'] = max(r.get('next_player_id', 0), LOCAL_ID_START)
    return r


def new_local_id(reg):
    """Next free Rozefield-made id (never an official one, never one already saved)."""
    used = set(reg['by_uid'].values())
    pid = max(reg['next_player_id'], LOCAL_ID_START)
    while pid in used or os.path.exists(os.path.join(SAVE_DIR, f'{pid}.json')):
        pid += 1
    reg['next_player_id'] = pid + 1
    return pid


def migrate_local_ids(log=print):
    """Accounts made on Rozefield before LOCAL_ID_START existed (ids 2,000,001+) could clash with official ids:
    move them into the local range. Imported accounts (with official_player_id) keep their ids."""
    with _lock:
        reg = _registry(); moved = 0
        for uid, pid in list(reg['by_uid'].items()):
            if not (2000000 < pid < 9000001):   # the old local range (never the main server's 9000001+ ids)
                continue
            path = os.path.join(SAVE_DIR, f'{pid}.json')
            if not os.path.exists(path):
                continue
            st = json.load(open(path, encoding='utf-8'))
            if st.get('official_player_id'):
                continue
            new = new_local_id(reg)
            for k in ('player_id', 'player_label', 'channel_id'):
                if st.get(k) == pid:
                    st[k] = new
            json.dump(st, open(os.path.join(SAVE_DIR, f'{new}.json'), 'w', encoding='utf-8'), ensure_ascii=False)
            os.replace(path, path + '.moved_to_%d' % new)
            reg['by_uid'][uid] = new; moved += 1
            log(f'account "{st.get("name")}" moved from id {pid} to {new} (Rozefield ids start at {LOCAL_ID_START})')
        if moved:
            _save_registry(reg)


def _save_registry(r):
    os.makedirs(SAVE_DIR, exist_ok=True)
    json.dump(r, open(_REG, 'w', encoding='utf-8'), indent=1)


FAREWELL_MAIL = {
    'mail_state': 'MailState_UNCLAIM', 'sender': 'The OverField Team', 'content_type': 'MailContentType_TEXT',
    'title': 'OverField Farewell Rewards',
    'content': ("Dear Leaders,\nAs previously announced, OverField will end service on February 8, 2027, at 23:59 (UTC+8). "
                "Until then, we'll be giving out a series of rewards.\nThank you for staying with us until the very end. These "
                "rewards are a small token of our appreciation, and we hope they help you enjoy OverField to the fullest before we "
                "say goodbye.\nThe OverField Team\nNovember 24, 2026\n"),
    'overdueDay': 9999,
    'items': [{'itemId': i, 'num': str(n)} for i, n in ((102, 100000), (125, 10000), (2020, 9999), (2050, 9999), (2051, 9999),
                                                       (2052, 9999), (2070, 9999), (2071, 9999), (2072, 9999), (2073, 9999),
                                                       (2074, 9999), (2080, 9999), (401, 999), (1502, 520))],
}


from game.data import parasol_tool  # noqa: E402


def _new_look():
    """{'head', 'phone_background', 'phone_case'} for new accounts (packs progression.json new_player_look)."""
    from game import packs as _packs
    v = _packs.system('progression', 'new_player_look', {}) or {}
    return {k: int(v[k]) for k in ('head', 'phone_background', 'phone_case') if v.get(k)}


class Player:
    def __init__(self, data, state, path):
        self.d = data
        self.s = state
        self.path = path
        self.dirty = False
        self.migrate()

    def migrate(self):
        s = self.s
        from game import life
        life.migrate(self)
        if not s.get('farewell_mail'):   # every player gets the official Farewell Rewards letter, kept forever
            mails = s.setdefault('mails', [])
            have = next((m for m in mails if 'Farewell' in (m.get('title') or '')), None)
            if not have:
                have = dict(FAREWELL_MAIL, mail_id=max([m.get('mail_id', 0) for m in mails] + [1232]) + 1,
                            send_time=str(int(time.time())))
                mails.insert(0, have)
            have['overdueDay'] = 9999
            s['mail_keep'] = sorted(set(s.get('mail_keep', [])) | {have['mail_id']})
            s['farewell_mail'] = True
            self.dirty = True
        for k, item in _new_look().items():   # starter avatar / wallpaper / phone case (packs progression.json)
            if not s.get(k):
                s[k] = item
                if not s.get('items', {}).get(str(item)):
                    s.setdefault('items', {})[str(item)] = 1
                self.dirty = True
        for o in (s.get('outfits') or {}).values():   # QOL: ensure slot 0 (original) + slot 1 (dyeable) exist
            sc = o.setdefault('dyeSchemes', [{'schemeIndex': 0, 'isUnLock': True}])
            if not any(x.get('schemeIndex', 0) == 1 for x in sc):
                sc.append({'schemeIndex': 1, 'isUnLock': True})
                self.dirty = True
        if 'chapters' not in s:  # saves made before story chapters were tracked: a story's reward is claimed once its quest is Finish
            s['chapters'] = {}
            chap = {sid: c['ID'] for c in self.d.table('story', 'StoryChapter').values() for sid in c.get('StoryList', [])}
            for st in self.d.table('story', 'Story').values():
                q = s.get('quests', {}).get(str(st.get('QuestID')))
                if q and q.get('status') == 'QuestStatus_Finish' and st['ID'] in chap:
                    s['chapters'].setdefault(str(chap[st['ID']]), []).append(st['ID'])
            self.dirty = True

    # ------------------------------------------------------------ load/create
    @classmethod
    def load_or_create(cls, data, uid, name=None):
        os.makedirs(SAVE_DIR, exist_ok=True)
        with _lock:
            paths.seed_account(uid)   # second instance: the player's main-server save, copied once
            reg = _registry()
            pid = reg['by_uid'].get(str(uid))
            if pid is None:
                pid = new_local_id(reg)
                reg['by_uid'][str(uid)] = pid; _save_registry(reg)
        path = os.path.join(SAVE_DIR, f'{pid}.json')
        if os.path.exists(path):
            p = cls(data, json.load(open(path, encoding='utf-8')), path)
            try:
                from tools.import_extras import backfill_from_backup, merge_world_files, backfill_placed
                changed = False
                if p.s.get('official_player_id') and not p.s.get('extras_imported'):
                    changed |= bool(backfill_from_backup(p.s, log.info))
                changed |= bool(merge_world_files(p.s, log.info))
                changed |= p.migrate_furniture_bag()
                changed |= bool(backfill_placed(p.s, log.info))
                changed |= bool(p.sync_all_umbrella_tools())
                from game.reconcile import reconcile_state
                changed |= bool(reconcile_state(p.s, data, log.info))
                if changed:
                    p.save()
            except Exception:
                log.exception('backfill from backup')
            return p
        p = cls(data, cls.new_state(data, uid, pid, name), path)
        p.s['furniture_bag_v2'] = True
        p.grant_initial()
        p.sync_all_umbrella_tools()
        p.save()
        return p

    @staticmethod
    def new_state(d, uid, pid, name):
        now = int(time.time())
        return {
            'version': 1, 'uid': str(uid), 'player_id': pid, 'player_label': pid, 'name': name or f'Salvager{pid % 100000}',
            'create_time': now, 'last_login': 0, 'level': 1, 'exp': 0, 'world_level': 0, 'head': _new_look().get('head', 0), 'sign': '',
            'phone_background': _new_look().get('phone_background', 0), 'phone_case': _new_look().get('phone_case', 0), 'birthday': '', 'sex': 0,
            'unlock_functions': [], 'characters': {}, 'team': {},
            'items': {},                     # stackable item id -> count
            'weapons': {}, 'armors': {}, 'posters': {}, 'pets': {}, 'outfits': {}, 'inscriptions': {},
            'next_instance': 1,
            'scene_id': d.config_int('Player_Initial_Scenario_ID', 100), 'channel_id': 0,
            'quests': {}, 'chapters': {}, 'tutorials': [],
            'garden': {'furniture': {}, 'likes': 0, 'access': 0, 'open': True, 'next_furniture_id': 1},
            'placed_characters': [], 'buffs': {}, 'gacha': {}, 'shop': {}, 'appearance': {},
            'gm': False,   # GM commands only from the server panel / console, never from in-game chat
        }

    def grant_initial(self):
        d = self.d
        for cid in d.config('Init_Character_IDs', ['101001']):
            self.add_character(int(cid))
        ids = list(self.s['characters'])
        if ids:
            self.s['team'] = {'char1': int(ids[0])}
        self.add_items(d.reward_items(d.config_int('InitialReward', 600)))
        self.add_items([(i, 1) for i in _new_look().values()])   # starter avatar, wallpaper and phone case
        umb = d.config_int('Player_Default_Umbrella_ItemID', 0)
        if umb:
            self.add_item(umb, 1)
        from game import quests
        q = d.config_int('InitialQuest', 0)
        if q:
            quests.accept(self, q)
        # Clear pending mid-session notices created during initial account setup;
        # PlayerMainDataRsp delivers full unlockFunctions/quests on login.
        for k in ('_new_unlocks', '_new_expressions', '_exp_changed', '_qchanged', '_qpack', '_achanged', '_appearance_changed'):
            self.__dict__.pop(k, None)

    def save(self):
        self.s['saved_at'] = int(time.time())
        tmp = self.path + '.tmp'
        json.dump(self.s, open(tmp, 'w', encoding='utf-8'), ensure_ascii=False, indent=0)
        os.replace(tmp, self.path)
        self.dirty = False

    def sync_umbrella_tool(self, ch):
        """Ensure a character's default glider umbrellaId is set and grant the matching
        Parasol Etiquette weapon (1070000 + umbrellaId, NewWeaponType=23) in bag without
        hijacking shovelInstanceId."""
        from game import packs as _pk0
        if not _pk0.qol('parasol_tool'):
            return False
        ap = ch.setdefault('characterAppearance', {})
        umb_id = int(ap.get('umbrellaId') or self.d.config_int('Player_Default_Umbrella_ItemID', 4050) or 4050)
        updated_ap = False
        if not ap.get('umbrellaId'):
            ap['umbrellaId'] = umb_id
            self.dirty = True
            updated_ap = True
        # Clean up legacy shovelInstanceId if it was previously pointed at a 107xxxx umbrella weapon
        shv = int(ap.get('shovelInstanceId', 0))
        if shv:
            w = self.s['weapons'].get(str(shv))
            if w and parasol_tool(w.get('weaponId', 0)):
                ap.pop('shovelInstanceId', None)
                self.dirty = True
                updated_ap = True
        from game import packs as _pk
        base_id = int((_pk.system('progression', 'parasol_tool', {}) or {}).get('base_id', 1070000))
        tool_id = base_id + umb_id
        inst_id = next((int(w['instanceId']) for w in self.s['weapons'].values() if int(w.get('weaponId', 0)) == tool_id), 0)
        changed = []
        if not inst_id:
            _, changed = self.add_item(tool_id, 1)
        # Prune stale 107xxxx parasol weapons no longer matching any owned character's equipped umbrellaId
        wanted_tools = {
            base_id + int((c.get('characterAppearance') or {}).get('umbrellaId') or umb_id)
            for c in self.s.get('characters', {}).values()
        }
        for k, w in list(self.s.get('weapons', {}).items()):
            wid = int(w.get('weaponId', 0))
            if parasol_tool(wid) and wid not in wanted_tools and not w.get('wearerId'):
                del self.s['weapons'][k]
                self.dirty = True
                updated_ap = True
        return changed or updated_ap

    _LIFE_TOOL_AP_FIELD = {
        4: 'collectionGlovesInstanceId',
        5: 'loggingAxeInstanceId',
        6: 'miningHammerInstanceId',
        7: 'insectNetInstanceId',
        8: 'waterBottleInstanceId',
        18: 'fishingRodInstanceId',
        21: 'vehicleInstanceId',
        22: 'shovelInstanceId',
    }

    def _auto_equip_life_tool(self, weapon_id, inst_id):
        """Auto-equip a newly obtained gathering tool (Water Bottle, Fishing Rod, Bug Net, etc.)
        into any character whose corresponding characterAppearance tool slot is still empty."""
        if not inst_id:
            return
        w = self.d.row('weapon', 'Weapon', weapon_id) or {}
        field = self._LIFE_TOOL_AP_FIELD.get(w.get('NewWeaponType'))
        if not field:
            return
        for ch in self.s.get('characters', {}).values():
            ap = ch.setdefault('characterAppearance', {})
            if not ap.get(field):
                ap[field] = int(inst_id)
                self.dirty = True
                # the client only learns of it by CharacterAppearanceUpdateNotice (sent by quests.flush after the PackNotice)
                self.__dict__.setdefault('_appearance_changed', {})[field] = int(inst_id)

    def _shared_tools(self):
        """Life tools a new character starts with: official accounts carry the same tools on every character."""
        out = {}
        for ch in self.s.get('characters', {}).values():
            for field in self._LIFE_TOOL_AP_FIELD.values():
                v = (ch.get('characterAppearance') or {}).get(field)
                if v and field not in out and str(v) in self.s.get('weapons', {}):
                    out[field] = v
        return out

    def sync_all_umbrella_tools(self):
        any_ch = False
        for ch in self.s.get('characters', {}).values():
            if self.sync_umbrella_tool(ch):
                any_ch = True
        return any_ch

    def _fatigue_state(self):
        today = time.strftime('%Y-%m-%d')
        f = self.s.setdefault('fatigue', {})
        if f.get('day') != today:
            f.clear()
            f.update(day=today, chests=0, kills=0)
            self.dirty = True
        return f

    def _fatigue_cfg(self):
        from game import packs as _packs
        cfg = _packs.system('world', 'exploration_fatigue', {}) or {}
        d = self.d
        def _gc_pct(key, default_pct):
            v = d.config(key)
            try:
                return int(round(float(v[0]) * 100))
            except Exception:
                return default_pct
        return {
            'treasure_decay': int(cfg.get('treasure_decay_pct', _gc_pct('TreasureDrop_Decay_Ratio', 1))),
            'treasure_floor': int(cfg.get('treasure_floor_pct', _gc_pct('TreasureDrop_Decay_LowerLimit', 10))),
            'kill_decay': int(cfg.get('kill_decay_pct', _gc_pct('BattleDrop_Decay_Ratio', 1))),
            'kill_floor': int(cfg.get('kill_floor_pct', _gc_pct('BattleDrop_Decay_LowerLimit', 10))),
            'kill_mat_cutoff': int(cfg.get('kill_mat_cutoff_pct', 20)),
        }

    def drop_rate_info(self):
        f = self._fatigue_state()
        c = self._fatigue_cfg()
        tr = max(c['treasure_floor'], 100 - f.get('chests', 0) * c['treasure_decay'])
        kr = max(c['kill_floor'], 100 - f.get('kills', 0) * c['kill_decay'])
        return {'killDropRate': kr, 'treasureDropRate': tr}

    def record_fatigue(self, kind, n=1):
        """Add to the day's field chest ('chests') or monster kill ('kills') count (a kill counts by its monster type,
        see world.exploration_fatigue.kill_weight_by_tag). Returns updated drop_rate_info."""
        f = self._fatigue_state()
        f[kind] = f.get(kind, 0) + max(0, int(n))
        self.dirty = True
        return self.drop_rate_info()

    # ------------------------------------------------------------ items
    def _next_iid(self):
        i = self.s['next_instance']; self.s['next_instance'] += 1
        return i

    def count(self, item_id):
        return int(self.s['items'].get(str(item_id), 0))

    _INSTANCE_KEYS = {'EBagItemTag_Weapon': ('weapons', 'weaponId'), 'EBagItemTag_Armor': ('armors', 'armorId'),
                      'EBagItemTag_Poster': ('posters', 'posterId'), 'EBagItemTag_Pet': ('pets', 'petId')}

    def owned(self, item_id):
        """How many the account owns: weapons, armor, imprints and pets are instances (not in the bag counts),
        everything else is a bag count. Use for "own item X" checks; count() is for spending."""
        k = self._INSTANCE_KEYS.get(self.d.item_tag(item_id))
        if k:
            return sum(1 for x in (self.s.get(k[0]) or {}).values() if x.get(k[1]) == int(item_id))
        return self.count(item_id)

    def _daily_task(self):
        try:
            from game.events import _daily_task
            return _daily_task(self)
        except Exception:
            return {}

    def _player_buffs(self):
        import time as _t
        now = _t.time()
        lst = [{'buffId': int(b), 'endTime': str(int(e))} for b, e in self.s.get('buffs', {}).items() if e > now]
        life = {'systemType': 'BuffSystemType_LIFE'}
        if lst:
            life['buffLst'] = lst          # same list as the in-game buff notice (handlers.buff_list)
        return [life, {'systemType': 'BuffSystemType_GLOBAL'}]

    def furniture_used(self):
        """Pieces in use (placed in the own plaza or lifted in the hand). The bag keeps the owned total, as official."""
        used = {}
        for f in self.s['garden']['furniture'].values():
            used[f['furnitureItemId']] = used.get(f['furnitureItemId'], 0) + 1
        for h in self.s.get('handing', {}).values():
            if isinstance(h, dict) and h.get('lifted'):
                used[h['itemId']] = used.get(h['itemId'], 0) + 1
        return used

    def migrate_furniture_bag(self):
        """Older builds took a piece out of the bag when it was placed. Put pieces this server placed back into the
        bag once, so the bag is the owned total again (imported pieces were never taken out)."""
        s = self.s
        if s.get('furniture_bag_v2'):
            return False
        g = s['garden']
        base, top = s['player_id'] * 100000, s['player_id'] * 100000 + g.get('next_furniture_id', 1)
        for fid, f in g['furniture'].items():
            if str(fid).isdigit() and base <= int(fid) < top:
                self.add_item(f['furnitureItemId'], 1)
        for fid, h in s.get('handing', {}).items():
            if isinstance(h, dict) and h.get('lifted') and str(fid).isdigit() and base <= int(fid) < top:
                self.add_item(h['itemId'], 1)
        s['furniture_bag_v2'] = True
        return True

    def item_info(self, item_id, num=None):
        """ItemInfo dict for a stackable item showing its current total (or num)."""
        tag = self.d.item_tag(item_id)
        n = self.count(item_id) if num is None else num
        return {'itemId': item_id, 'itemTag': tag, 'baseItem': {'itemId': item_id, 'num': str(n)}}

    def add_items(self, pairs):
        """Grant [(item_id, n)]. Returns (rsp_items, changed_infos) as ItemDetail lists."""
        got, changed = [], []
        for iid, n in pairs:
            g, c = self.add_item(iid, n)
            got += g; changed += c
        if pairs and not self.__dict__.get('_in_quest_items'):
            from game import quests
            self._in_quest_items = True
            try:
                quests.on_items(self, pairs)
            finally:
                self._in_quest_items = False
        return got, changed

    def add_item(self, item_id, n=1):
        d = self.d
        tag = d.item_tag(item_id)
        got, changed = [], []
        if tag == 'EBagItemTag_Card' or d.row('character', 'Character', item_id) and tag in ('EBagItemTag_Card', 'EBagItemTag_None'):
            for _ in range(n):
                if str(item_id) in self.s['characters']:
                    rep = (d.row('character', 'Character', item_id) or {}).get('RepeatItemID')
                    info = {'itemId': item_id, 'itemTag': tag}
                    det = {'mainItem': info}
                    if rep:   # official: a repeat salvager gives 3 of its fragments (2026-11-26 capture)
                        self.s['items'][str(rep)] = self.count(rep) + 3
                        det['transformedItem'] = [{'itemId': rep, 'itemTag': d.item_tag(rep), 'baseItem': {'itemId': rep, 'num': '3'}}]
                        changed.append({'mainItem': self.item_info(rep)})
                    got.append(det)
                else:
                    ch = self.add_character(item_id)
                    entry = {'mainItem': {'itemId': item_id, 'itemTag': tag, 'character': ch}}
                    got.append(entry)
                    changed.append(entry)          # PackNotice must carry new characters so the client adds them right away
                    wid = (ch.get('equipmentPresets') or [{}])[0].get('weapon')
                    if wid and str(wid) in self.s['weapons']:
                        changed.append({'mainItem': self.instance_info('EBagItemTag_Weapon', self.s['weapons'][str(wid)])})
                    c = d.row('character', 'Character', item_id) or {}
                    for f in self._char_default_outfits(c):
                        if f and str(f) in self.s['outfits']:
                            changed.append({'mainItem': self.item_full_info(f)})
            return got, changed
        if tag in INSTANCE_TAGS:
            for _ in range(n):
                inst = self.new_instance(tag, item_id)
                if tag == 'EBagItemTag_Weapon':
                    self._auto_equip_life_tool(item_id, inst.get('instanceId', 0))
                info = self.instance_info(tag, inst)
                got.append({'mainItem': info}); changed.append({'mainItem': info})
            return got, changed
        if tag == 'EBagItemTag_Fashion':
            key = str(item_id)
            existed = key in self.s['outfits']
            o = self.s['outfits'].setdefault(key, {
                'outfitId': item_id,
                'dyeSchemes': [{'schemeIndex': 0, 'isUnLock': True}, {'schemeIndex': 1, 'isUnLock': True}],
            })
            # Duplicate / crafted outfit unlocks the next locked dye slot (up to 10 dye + 1 default = 11 slots)
            dupes = n if existed else max(0, n - 1)
            from game import packs as _pk
            from game.misc import _qol_dye_slots
            if dupes > 0 and _pk.qol('dupe_outfit_unlocks_dye_slot'):
                schemes = o.setdefault('dyeSchemes', [{'schemeIndex': 0, 'isUnLock': True}, {'schemeIndex': 1, 'isUnLock': True}])
                unlocked = {x.get('schemeIndex', 0) for x in schemes if x.get('isUnLock')}
                for _ in range(dupes):
                    nxt = next((i for i in range(1, int(_qol_dye_slots(self.d))) if i not in unlocked), None)
                    if nxt is None:
                        break
                    cur = next((x for x in schemes if x.get('schemeIndex', 0) == nxt), None)
                    if cur is None:
                        schemes.append({'schemeIndex': nxt, 'isUnLock': True})
                    else:
                        cur['isUnLock'] = True
                    unlocked.add(nxt)
        if tag == 'EBagItemTag_UnlockItem' and item_id not in self.s['unlock_functions']:
            self.s['unlock_functions'].append(item_id)
            self.__dict__.setdefault('_new_unlocks', []).append(item_id)
        if tag == 'EBagItemTag_PlayerExp':
            self.add_exp(n)
        if tag == 'EBagItemTag_Expression':             # chat emoticon: official ChatUnLockExpressionNotice
            ex = self.s.setdefault('unlocks', {}).setdefault('expressions', [])
            if item_id not in ex:
                ex.append(item_id)
                self.__dict__.setdefault('_new_expressions', []).append(item_id)
        self.s['items'][str(item_id)] = self.count(item_id) + n
        self.dirty = True
        got.append({'mainItem': self.item_info(item_id, n)})
        changed.append({'mainItem': self.item_full_info(item_id)})
        return got, changed

    def item_full_info(self, item_id):
        tag = self.d.item_tag(item_id)
        if tag == 'EBagItemTag_Fashion' and str(item_id) in self.s['outfits']:
            return {'itemId': item_id, 'itemTag': tag, 'outfit': self.s['outfits'][str(item_id)]}
        return self.item_info(item_id)

    def remove_item(self, item_id, n=1):
        have = self.count(item_id)
        if have < n:
            return None
        self.s['items'][str(item_id)] = have - n
        self.dirty = True
        spent = {10: 80, 11: 81, 101: 85}.get(int(item_id))   # quest steps: vitality / energy / gold spent
        if spent and n > 0:
            from game import quests as Q
            Q.event(self, spent, None, n)
        return [{'mainItem': self.item_info(item_id)}]

    def can_afford(self, costs):
        return all(self.count(i) >= n for i, n in costs)

    def pay(self, costs):
        if not self.can_afford(costs):
            return None
        out = []
        for i, n in costs:
            out += self.remove_item(i, n)
        return out

    # ------------------------------------------------------------ instances
    _ARMOR_MAIN_TYPES_BY_SLOT = {
        0: ('EPropertyType_ExtHp', 'EPropertyType_MaxHPPercent', 'EPropertyType_AttackPercent',
            'EPropertyType_DefensePercent', 'EPropertyType_CriticalRatio',
            'EPropertyType_CriticalDamagePercent', 'EPropertyType_RecoverPercent'),
        1: ('EPropertyType_MaxHPPercent', 'EPropertyType_AttackPercent', 'EPropertyType_DefensePercent',
            'EPropertyType_CriticalRatio', 'EPropertyType_CriticalDamagePercent', 'EPropertyType_RecoverPercent'),
        2: ('EPropertyType_ExtHp', 'EPropertyType_MaxHPPercent', 'EPropertyType_AttackPercent',
            'EPropertyType_DefensePercent', 'EPropertyType_CriticalRatio',
            'EPropertyType_CriticalDamagePercent', 'EPropertyType_RecoverPercent'),
    }

    def _gear_drop_level(self, min_lv=1, max_lv=100):
        """Official World Level max gear level (StringWorldLevel / Table of Infomations):
        WL 0 (ID 1) <= 39, WL 1 (ID 2) <= 49, WL 2 (ID 3) <= 59,
        WL 3 (ID 4) <= 69 (Lv 35-38) / 79 (Lv 39+), WL 4 (ID 5) <= 79 (Lv 40-41) / 89 (Lv 42+),
        WL 5 (ID 6) <= 100."""
        from game.world import world_level_cfg
        wl = self.s.get('world_level', 0)
        cfg = world_level_cfg(wl)
        cap = int(cfg.get('max_gear_lv', 39) or 39)
        low = cfg.get('max_gear_lv_low')
        plv = int(self.s.get('level', 1) or 1)
        if low and len(low) == 2 and plv <= int(low[0]):
            cap = int(low[1])
        hi = max(min_lv, min(max_lv, cap))
        lo = max(min_lv, min(hi, max(1, hi - 9)))
        return random.randint(lo, hi)

    def _roll_random_props(self, table_file, table_sheet, group_field, prop_ids):
        """Roll 1..100 percentile substats independently per slot from WeaponRandomProperty / ArmorRandomProperty
        (official 1382736 account: 176/814 weapons and 206/1,377 armors roll duplicate substat types)."""
        out = []
        for pid in prop_ids:
            if not pid:
                continue
            row = self.d.row(table_file, table_sheet, pid) or {}
            cands = row.get(group_field) or []
            if not cands:
                continue
            pick = random.choice(cands)
            pt = self.d.prop_type_name(pick.get('NewPropertyType', 0))
            out.append({'propertyType': pt, 'value': random.randint(1, 100)})
        return out

    def new_instance(self, tag, item_id, level=None):
        iid = self._next_iid()
        d = self.d
        if tag == 'EBagItemTag_Weapon':
            wcfg = d.row('weapon', 'Weapon', item_id) or {}
            prop = d.row('weapon', 'WeaponProperty', wcfg.get('WeaponPropertyID')) or {}
            gs = prop.get('WeaponPropertyGroupInfo', [])
            if gs:
                lo_t, hi_t = gs[0].get('MinLevel', 1), min(100, gs[-1].get('MaxLevel', 100))
                lvl = max(lo_t, min(hi_t, int(level))) if level is not None else (
                    lo_t if hi_t <= 1 else self._gear_drop_level(lo_t, hi_t)
                )
            else:
                lvl = max(1, int(level or 1))
            g, pidx = self.weapon_group_info(item_id, lvl)
            # Official WeaponInstance (verified 818/818 official weapons): attack, damageBalance, criticalRatio
            # are 1..100 integer roll percentiles interpolated client-side against WeaponProperty[propertyIndex]
            # (GameAssembly.dll WeaponItemModel::GetAttackRange, MinFloatValue 0.85..MaxFloatValue 1.0).
            inst = {
                'weaponId': item_id, 'instanceId': iid, 'level': lvl, 'star': 1,
                'durability': 100, 'propertyIndex': pidx,
                'attack': random.randint(1, 100),
                'damageBalance': random.randint(1, 100),
                'criticalRatio': random.randint(1, 100),
            }
            if g:
                subs = self._roll_random_props(
                    'weapon', 'WeaponRandomProperty', 'WeaponRandomPropertyGroupInfo',
                    (g.get('RandomProperty1ID'), g.get('RandomProperty2ID'), g.get('RandomProperty3ID')),
                )
                if subs:
                    inst['randomProperty'] = subs
        elif tag == 'EBagItemTag_Armor':
            acfg = d.row('armor', 'Armor', item_id) or {}
            prop = d.row('armor', 'ArmorProperty', acfg.get('ArmorPropertyID')) or {}
            gs = prop.get('ArmorPropertyGroupInfo', [])
            if gs:
                lo_t, hi_t = gs[0].get('MinLevel', 1), min(100, gs[-1].get('MaxLevel', 100))
                lvl = max(lo_t, min(hi_t, int(level))) if level is not None else self._gear_drop_level(lo_t, hi_t)
            else:
                lvl = max(1, int(level or 1))
            g, pidx = self.armor_group_info(item_id, lvl)
            slot = int(acfg.get('NewEquipType', 0) or 0)
            main_choices = self._ARMOR_MAIN_TYPES_BY_SLOT.get(slot, self._ARMOR_MAIN_TYPES_BY_SLOT[0])
            # Official ArmorInstance (verified 1,545/1,545 official armors): mainPropertyVal and
            # randomProperty[*].value are 1..100 roll percentiles interpolated against ArmorProperty[propertyIndex].
            inst = {
                'armorId': item_id, 'instanceId': iid, 'level': lvl, 'propertyIndex': pidx,
                'mainPropertyType': random.choice(main_choices),
                'mainPropertyVal': random.randint(1, 100),
            }
            if g:
                subs = self._roll_random_props(
                    'armor', 'ArmorRandomProperty', 'ArmorRandomPropertyGroupInfo',
                    (g.get('RandomProperty1ID'), g.get('RandomProperty2ID'), g.get('RandomProperty3ID')),
                )
                if subs:
                    inst['randomProperty'] = subs
        elif tag == 'EBagItemTag_Poster':
            inst = {'posterId': item_id, 'instanceId': iid, 'star': 1}
        elif tag == 'EBagItemTag_Pet':
            natures = list(d.table('pet', 'Nature').keys())
            comps = list(d.table('pet', 'Completeness').keys())
            attr_pool = ['PetAttribute_Hp', 'PetAttribute_Pow', 'PetAttribute_Str',
                         'PetAttribute_Int', 'PetAttribute_Dex', 'PetAttribute_Luc']
            picked_attrs = random.sample(attr_pool, random.randint(2, 4))
            inst = {
                'itemId': item_id, 'instance_id': iid, 'level': 1,
                'natureId': random.choice(natures) if natures else 110,
                'integrity_id': random.choice(comps) if comps else 100030,
                'integrity': [{'attr': a, 'value': random.randint(5, 25)} for a in picked_attrs],
                'catch_scene_id': int(self.s.get('scene_id', 1) or 1),
                'catch_time': str(int(time.time())),
                'size': random.randint(80, 220),
                'weight': random.randint(10000, 50000),
            }
        else:
            inst = {'instanceId': iid}
        self.s[INSTANCE_TAGS[tag]][str(iid)] = inst
        self.dirty = True
        return inst

    def weapon_group_info(self, weapon_id, level):
        w = self.d.row('weapon', 'Weapon', weapon_id) or {}
        prop = self.d.row('weapon', 'WeaponProperty', w.get('WeaponPropertyID')) or {}
        gs = prop.get('WeaponPropertyGroupInfo', [])
        for idx, g in enumerate(gs, 1):
            if g.get('MinLevel', 1) <= level <= g.get('MaxLevel', 999):
                return g, int(g.get('WeaponLevel', idx) or idx)
        if gs:
            return gs[-1], int(gs[-1].get('WeaponLevel', len(gs)) or len(gs))
        return None, 1

    def weapon_group(self, weapon_id, level):
        return self.weapon_group_info(weapon_id, level)[0]

    def armor_group_info(self, armor_id, level):
        a = self.d.row('armor', 'Armor', armor_id) or {}
        prop = self.d.row('armor', 'ArmorProperty', a.get('ArmorPropertyID')) or {}
        gs = prop.get('ArmorPropertyGroupInfo', [])
        for idx, g in enumerate(gs, 1):
            if g.get('MinLevel', 1) <= level <= g.get('MaxLevel', 999):
                return g, int(g.get('ArmorLevel', idx) or idx)
        if gs:
            return gs[-1], int(gs[-1].get('ArmorLevel', len(gs)) or len(gs))
        return None, 1

    def armor_group(self, armor_id, level):
        return self.armor_group_info(armor_id, level)[0]

    @staticmethod
    def instance_info(tag, inst):
        key = {'EBagItemTag_Weapon': 'weapon', 'EBagItemTag_Armor': 'armor', 'EBagItemTag_Poster': 'poster',
               'EBagItemTag_Pet': 'pet'}[tag]
        # official: itemId is the item number (weaponId / armorId / posterId / petId); the copy number is inside
        iid = inst.get({'weapon': 'weaponId', 'armor': 'armorId', 'poster': 'posterId', 'pet': 'petId'}[key]) \
            or inst.get('instanceId') or inst.get('instance_id')
        return {'itemId': iid, 'itemTag': tag, key: inst}

    # ------------------------------------------------------------ characters
    @staticmethod
    def _char_default_outfits(c):
        out = []
        for k in ('HairID', 'ClothID', 'HatID', 'OrnamentID'):
            v = c.get(k)
            if v:
                out.append(int(v))
        for v in (c.get('OrnID') or []):
            if v and int(v) not in out:
                out.append(int(v))
        return out

    def add_character(self, cid):
        d = self.d
        c = d.row('character', 'Character', cid) or {}
        orns = [int(v) for v in (c.get('OrnID') or []) if v]
        ch = {'characterId': cid, 'level': 1, 'maxLevel': 20, 'star': 1,
              'equipmentPresets': [{'presetIndex': i} for i in range(3)],
              'outfitPresets': [{'presetIndex': i, 'hair': c.get('HairID', 0), 'clothes': c.get('ClothID', 0),
                                 'hat': c.get('HatID', 0), 'ornament': orns[0] if orns else 0, 'outfitHideInfo': {}}
                                for i in range(3)],
              'characterAppearance': self._shared_tools(), 'characterSkillList': []}
        for f in self._char_default_outfits(c):
            if f:
                # QOL: slot 0 stays original outfit colors (selectable, protected from dyeing); slot 1 is unlocked for custom dye
                self.s['outfits'].setdefault(str(f), {'outfitId': f, 'dyeSchemes': [{'schemeIndex': 0, 'isUnLock': True}, {'schemeIndex': 1, 'isUnLock': True}]})
                self.s['items'][str(f)] = max(1, self.count(f))
        if c.get('DefaultWeaponID'):
            w = self.new_instance('EBagItemTag_Weapon', c['DefaultWeaponID'])
            w['wearerId'] = cid
            ch['equipmentPresets'][0]['weapon'] = w['instanceId']
        self.s['characters'][str(cid)] = ch
        self.dirty = True
        return ch

    def add_exp(self, n):
        if not self.d.row('level', 'PlayerLevel', self.s['level'] + 1):
            return   # top level: official keeps the EXP as it is and sends no PlayerLevelExpNotice
        self.s['exp'] += n
        self.__dict__['_exp_changed'] = True            # -> PlayerLevelExpNotice (quests.flush), as official
        while True:
            row = self.d.row('level', 'PlayerLevel', self.s['level'])
            if not row or self.s['exp'] < row.get('NeedExp', 10 ** 9) or not self.d.row('level', 'PlayerLevel', self.s['level'] + 1):
                break
            self.s['exp'] -= row['NeedExp']; self.s['level'] += 1
            self.__dict__['_leveled'] = True
        from game import dlc as _dlc
        _dlc.run_exp_hooks(self)

    # ------------------------------------------------------------ views
    def pack_items(self):
        out = []
        for k, n in self.s['items'].items():
            iid = int(k)
            if n <= 0 and self.d.item_tag(iid) != 'EBagItemTag_Fashion':
                continue
            out.append({'mainItem': self.item_full_info(iid)})
        for tag, key in INSTANCE_TAGS.items():
            for inst in self.s[key].values():
                out.append({'mainItem': self.instance_info(tag, inst)})
        return out

    def main_data(self):
        from game import quests
        s = self.s
        return {
            'status': 'StatusCode_OK', 'player_id': s['player_id'], 'player_name': s['name'],
            'is_today_first_login': time.strftime('%Y%m%d', time.localtime(s.get('last_login', 0))) != time.strftime('%Y%m%d'),
            'unlockFunctions': s['unlock_functions'], 'level': s['level'], 'exp': s['exp'], 'head': s['head'],
            'sign': s['sign'], 'phone_background': s['phone_background'], 'world_level': s['world_level'],
            'create_time': s['create_time'], 'characters': list(s['characters'].values()), 'team': s['team'],
            'scene_id': s['scene_id'], 'channel_id': s['channel_id'] or s['player_id'],
            'quest_detail': quests.quest_detail(self),
            'player_label': s['player_label'], 'channel_label': s['player_label'],
            'gardenLikesNum': s['garden']['likes'],
            'furnitureItemInfo': [{'itemId': int(k), 'num': str(v)} for k, v in self.furniture_used().items() if v > 0],
            'birthday': s['birthday'], 'accountType': 16666, 'appearance': s.get('appearance', {}),
            'placed_characters': s['placed_characters'], 'phone_case': s['phone_case'],
            'sex': s.get('sex') or 0, 'isHideBirthday': s.get('hide_birthday', False),
            'pet_instance_id': s.get('pet_instance_id', 0), 'reward_levels': s.get('level_rewards', []),
            'playerDropRateInfo': self.drop_rate_info(),
            # sub-messages official always sends (null on the client if absent; its login setup stops on them)
            'daily_task': self._daily_task(), 'questionnaire_info': {},
            'player_buffs': self._player_buffs(),
        }
