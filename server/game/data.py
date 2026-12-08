"""Game data tables (extracted from the client's PBStaticConfigure bundle by tools/extract_config.py)."""
import json, os

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA_DIR = os.path.join(HERE, 'data-merged') if os.path.exists(os.path.join(HERE, 'data-merged')) or os.path.exists(os.path.join(HERE, 'data-merged.zip')) else os.path.join(HERE, 'data')


class Data:
    def __init__(self, path=DATA_DIR):
        self.path = path
        self._raw = {}
        self._idx = {}
        z = path.rstrip('/\\') + '.zip'
        stamp = os.path.join(path, '.from_zip')
        if os.path.exists(z) and (not os.path.exists(stamp) or os.path.getmtime(z) > os.path.getmtime(stamp)):
            import zipfile  # (re)extract when the shipped zip is newer than the extracted copy
            zf = zipfile.ZipFile(z)
            top = os.path.basename(path.rstrip('/\\')) + '/'
            zf.extractall(os.path.dirname(path.rstrip('/\\')) if all(n.startswith(top) for n in zf.namelist()) else path)
            open(stamp, 'w').close()
        if not os.path.isdir(path) or not os.listdir(path):
            raise SystemExit(f'No game data in {path}. Run: py tools\\extract_config.py "<game>\\launcher_Data\\yoo"')
        from ofproto import pool
        self._tags = {v.number: v.name for v in pool.FindEnumTypeByName('pb.EBagItemTag').values}
        self._props = {v.number: v.name for v in pool.FindEnumTypeByName('pb.EPropertyType').values}
        self._pet_attrs = {v.number: v.name for v in pool.FindEnumTypeByName('pb.PetAttribute').values}

    def prop_type_name(self, num):
        return self._props.get(int(num or 0), 'EPropertyType_MaxHP')

    def pet_attr_name(self, num):
        return self._pet_attrs.get(int(num or 0), 'PetAttribute_Hp')

    def raw(self, f):
        if f not in self._raw:
            p = os.path.join(self.path, f + '.json')
            self._raw[f] = json.load(open(p, encoding='utf-8')) if os.path.exists(p) else {}
            from game import packs   # host content packs add to / change the official tables
            packs.apply(f, self._raw[f])
        return self._raw[f]

    def table(self, f, sheet):
        """{ID: row} for one sheet of one table file."""
        k = (f, sheet)
        if k not in self._idx:
            rows = self.raw(f).get(sheet, {}).get('datas', [])
            self._idx[k] = {r.get('ID', 0): r for r in rows}
        return self._idx[k]

    def row(self, f, sheet, id_):
        return self.table(f, sheet).get(id_)

    def config(self, key, default=None):
        for r in self.table('globalconfig', 'Config').values():
            if r.get('Key') == key:
                return r.get('Values', [])
        return default

    def config_int(self, key, default=0, i=0):
        v = self.config(key)
        try:
            return int(v[i])
        except Exception:
            return default

    # ---- items
    def item(self, item_id):
        return self.row('item', 'Item', item_id)

    def item_tag(self, item_id):
        if parasol_tool(item_id):
            return 'EBagItemTag_Weapon'   # Rozefield patch: Parasol Etiquette tool (base_id + umbrella id)
        r = self.item(item_id)
        return self._tags.get((r or {}).get('NewBagItemTag', 0), 'EBagItemTag_None')

    def world_level_pool(self, wlp_id, world_level=0):
        """Resolve reward.json WorldLevelPool[wlp_id] for world_level (0..6) -> PoolID (0 if absent/999999999)."""
        wlp = self.row('reward', 'WorldLevelPool', wlp_id)
        if not wlp:
            return 0
        groups = wlp.get('WorldLevelPoolGroup', [])
        if not groups:
            return 0
        wl = max(0, int(world_level or 0))
        exact = next((g.get('PoolID', 0) for g in groups if int(g.get('WorldLevel', 0) or 0) == wl), 0)
        if exact and exact != 999999999:
            return exact
        below = [g for g in groups if int(g.get('WorldLevel', 0) or 0) <= wl and g.get('PoolID') and g.get('PoolID') != 999999999]
        if below:
            return max(below, key=lambda g: int(g.get('WorldLevel', 0) or 0))['PoolID']
        first = groups[0].get('PoolID', 0)
        return first if first and first != 999999999 else 0

    def reward_items(self, pool_id, level=1, rng=None, owned=None, skip_groups=None, world_level=0):
        """Expand a RewardPool (or WorldLevelPool / direct RewardItemPool) id into [(item_id, count)].
        Follows official reward.json schema (Table of Infomations/07_Chests_and_Hidden_Chests/01):
        each RewardPoolGroup rolls ONE qualifying entry from its RewardItemPool filtered by
        MinLevelLimit..MaxLevelLimit and NeedItems (when owned callable is supplied)."""
        import random
        rng = rng or random
        out = []
        if not pool_id or pool_id == 999999999:
            return out
        rp = self.row('reward', 'RewardPool', pool_id)
        if not rp:
            resolved = self.world_level_pool(pool_id, world_level)
            if resolved:
                rp = self.row('reward', 'RewardPool', resolved)
        if not rp:
            rip = self.row('reward', 'RewardItemPool', pool_id)
            groups = [{'RewardPoolGroupID': pool_id}] if rip else []
        else:
            groups = rp.get('RewardPoolGroup', [])
        skip = set(skip_groups) if skip_groups is not None else set()
        for g in groups:
            gid = g.get('RewardPoolGroupID')
            if gid in skip:
                continue
            ip = self.row('reward', 'RewardItemPool', gid)
            if not ip:
                continue
            cands = [
                it for it in ip.get('RewardItemPoolGroup', [])
                if it.get('MinLevelLimit', 1) <= level <= it.get('MaxLevelLimit', 999)
                and (not owned or not it.get('NeedItems') or any(owned(i) > 0 for i in it['NeedItems']))
            ]
            if not cands:
                continue
            it = pick_entry(cands, rng)
            lo = it.get('ItemMinCount', 1)
            n = rng.randint(lo, max(lo, it.get('ItemMaxCount', lo)))
            if n > 0:
                out.append((it['ItemID'], n))
        return out



def pick_entry(ents, rng=None):
    """One entry from the qualifying rows of a RewardItemPool group.
    Level-bracket groups (every row is the same item, e.g. Gold 1000001 / 1000002: 10 / 20 / 30 / 40 for Lv 1-10 /
    11-15 / 16-20 / 21-100, plus rows of 50..90 for Lv 1-100) pay the row with the narrowest level range: official
    captures 2026-11-30..12-02 paid the bracket amount 29/29 times (40 Gold at Lv 21+), never 50..90.
    Other groups (gear, materials) pick one qualifying row at random."""
    import random
    rng = rng or random
    if len(ents) > 1 and len({e.get('ItemID') for e in ents}) == 1:
        width = lambda e: e.get('MaxLevelLimit', 999) - e.get('MinLevelLimit', 1)
        w = min(width(e) for e in ents)
        ents = [e for e in ents if width(e) == w]
    return ents[0] if len(ents) == 1 else rng.choice(ents)


_GLOBAL = None


def is_global(table, key, rid):
    """True when the row exists in the Global client's own tables (game/global_ids.json)."""
    global _GLOBAL
    if _GLOBAL is None:
        p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'global_ids.json')
        try:
            _GLOBAL = {k: set(v) for k, v in json.load(open(p, encoding='utf-8')).items() if not k.startswith('_')}
        except (OSError, ValueError):
            _GLOBAL = {}
    ids = _GLOBAL.get(f'{table}.{key}')
    return True if ids is None else rid in ids


def parasol_tool(item_id):
    """Umbrella id for a Rozefield Parasol Etiquette tool weapon id, else 0 (packs progression.json parasol_tool)."""
    from game import packs
    c = packs.system('progression', 'parasol_tool', {}) or {}
    base, span = int(c.get('base_id', 0) or 0), int(c.get('span', 0) or 0)
    i = int(item_id or 0)
    return i - base if base and base <= i < base + span else 0
