"""Build the Rozefield client resource patch (H:\\Backup\\Overfield Archive\\Server\\patch\\).

Applies Rozefield's client-side resource tweaks to copies of the two patched bundles
(never touching Steam or Bilibili installs) and regenerates the YooAsset manifest:
  1. assets_scenes_home_scene.bundle:
     - Disables "活动家具" (seasonal event furniture) so Rota Plaza keeps its default look.
     - Disables "包围盒v1" (plaza perimeter invisible wall MeshCollider) so players can walk behind the park area.
  2. pbstaticconfigure.bundle:
     - scene.bytes: clears seasonal event theme dates (default stage).
     - shop.bytes: applies packs/official/systems/shops.json (removes rod from Sherry 15000, adds all 10 rods + 3 Feline Token pools to Chang 16000).
     - teamgameplay.bytes: sets Co-op PlayerMin to packs/official/systems/coop.json min_players (2).
    - shop.bytes: shops.json `restore` (always): Toy Costume slot 7 Penguin Costume; Camellia Moon Memories Shop (18200) as a Shop tab.
    - npc.bytes: world.json event_dungeons.npcs opened (seasonal event dungeon characters).
    - blessingtree.bytes: qol.json wishing_trees_open (every Wishing Tree open).

Usage:
    py -3.13 devtools\\build_rozefield_patch.py <patch_dir> [new_version]
"""
import json
import os
import sys

try:   # same rule as the server (packs progression.json parasol_tool)
    PARASOL_BASE = int(json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'server', 'packs', 'official', 'systems', 'progression.json'), encoding='utf-8'))['parasol_tool']['base_id'])
except Exception:
    PARASOL_BASE = 1070000

try:   # Rozefield QOL switches (same file the server reads)
    QOL = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'server', 'packs', 'official', 'systems', 'qol.json'), encoding='utf-8'))
except Exception:
    QOL = {}


try:   # world rules (same file the server reads)
    WORLD = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'server', 'packs', 'official', 'systems', 'world.json'), encoding='utf-8'))
except Exception:
    WORLD = {}


def qol_on(name):
    return bool((QOL.get(name) or {}).get('enabled'))


def qol_value(name, default):
    v = QOL.get(name) or {}
    return v.get('value') if v.get('value') is not None else v.get('official', default)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SERVER_DIR = os.path.join(ROOT, 'server')
sys.path.insert(0, SERVER_DIR)
sys.path.insert(1, ROOT)

import UnityPy
from google.protobuf import json_format, message_factory
from devtools import yoo
from devtools.default_stage import clear_event_themes
from ofproto import pool

SCENE_DISABLE_GROUPS = ('活动家具', '包围盒v1', 'PVS')


def patch_home_scene(src_bytes):
    """Switch off each group and every direct child of it, plus disable PVS culling behaviour so
    buildings outside the disabled 包围盒v1 plaza perimeter (café terrace, outer villas, street)
    never disappear or render open due to baked PVS empty-cell / out-of-bounds culling."""
    env = UnityPy.load(src_bytes)
    changed = {}
    gos, trs = {}, {}
    for o in env.objects:
        if o.type.name == 'GameObject':
            gos[o.path_id] = o
        elif o.type.name == 'Transform':
            trs[o.path_id] = o.read()
        elif o.type.name == 'MonoBehaviour':
            try:
                tt = o.read_typetree()
                if 'emptyCellCullBehaviour' in tt and 'outOfBoundsBehaviour' in tt:
                    if tt.get('m_Enabled', 1) != 0 or tt.get('emptyCellCullBehaviour', 0) != 0 or tt.get('outOfBoundsBehaviour', 0) != 0:
                        tt['m_Enabled'] = 0
                        tt['emptyCellCullBehaviour'] = 0
                        tt['outOfBoundsBehaviour'] = 0
                        o.save_typetree(tt)
                        changed['PVS_behaviour'] = changed.get('PVS_behaviour', 0) + 1
            except Exception:
                pass
    go_of = {pid: t.m_GameObject.path_id for pid, t in trs.items()}
    reads = {pid: o.read() for pid, o in gos.items()}
    groups = {}   # transform id -> group name
    for pid, t in trs.items():
        g = reads.get(go_of[pid])
        if g is not None and g.m_Name in SCENE_DISABLE_GROUPS:
            groups[pid] = g.m_Name
    targets = {}
    for pid, name in groups.items():
        targets[go_of[pid]] = name
    for pid, t in trs.items():
        fa = t.m_Father.path_id if t.m_Father else 0
        if fa in groups:
            targets[go_of[pid]] = groups[fa]
    for gid, name in targets.items():
        g = reads[gid]
        changed.setdefault(name, 0)
        if g.m_IsActive:
            g.m_IsActive = False
            g.save()
            changed[name] += 1
    return env.file.save(packer='lz4'), changed


def _patch_table(obj, proto_name, fn, cache=None):
    """Patch one protobuf TextAsset inside a UnityPy bundle.
    `cache` (dict keyed by obj.path_id) preserves modified serialized bytes across multiple passes on the same
    table (e.g. core QOL/restore + --packs-dir), because UnityPy obj.read() always reads the original raw buffer."""
    t = obj.read()
    cls = message_factory.GetMessageClass(pool.FindMessageTypeByName(proto_name))
    m = cls()
    raw = cache.get(obj.path_id) if cache is not None else None
    if raw is None:
        raw = t.m_Script.encode('utf-8', 'surrogateescape')
    m.ParseFromString(raw)
    g = json_format.MessageToDict(m, preserving_proto_field_name=True)
    info = fn(g)
    m2 = cls()
    json_format.ParseDict(g, m2, ignore_unknown_fields=True)
    out_bytes = m2.SerializeToString()
    if cache is not None:
        cache[obj.path_id] = out_bytes
    t.m_Script = out_bytes.decode('utf-8', 'surrogateescape')
    t.save()
    return info


def apply_shop_overrides(g, shops_cfg):
    removed, added_grids, added_pools = 0, 0, 0
    rm_map = {int(k): set(v) for k, v in (shops_cfg.get('remove_grids') or {}).items()}
    add_map = {int(k): v for k, v in (shops_cfg.get('add_grids') or {}).items()}
    for row in g.get('Grid', {}).get('datas', []):
        sid = int(row.get('ID', 0))
        items = row.get('Items', [])
        if sid in rm_map:
            before = len(items)
            items = [it for it in items if int(it.get('GridID', 0)) not in rm_map[sid]]
            removed += before - len(items)
        if sid in add_map:
            existing = {int(it.get('GridID', 0)) for it in items}
            for extra in add_map[sid]:
                gid = int(extra['GridID'])
                if gid not in existing:
                    entry = dict(extra)
                    entry.setdefault('Index', gid)
                    items.append(entry)
                    existing.add(gid)
                    added_grids += 1
        row['Items'] = items

    pools = g.get('Pool', {}).get('datas', [])
    existing_pools = {int(p.get('ID', 0)) for p in pools}
    for pid_s, pdata in (shops_cfg.get('extra_pools') or {}).items():
        pid = int(pid_s)
        if pid in existing_pools:
            continue
        p_copy = {'ID': pid, 'Items': []}
        for it in pdata.get('Items', []):
            item_row = dict(it)
            item_row.setdefault('MinLevel', 1)
            item_row.setdefault('MaxLevel', 100)
            item_row.setdefault('Discount', 1.0)
            item_row.setdefault('ShowDiscount', 1.0)
            item_row.setdefault('IsHideInBag', True)
            p_copy['Items'].append(item_row)
        pools.append(p_copy)
        existing_pools.add(pid)
        added_pools += 1
    return {'removed_grids': removed, 'added_grids': added_grids, 'added_pools': added_pools}


def apply_shop_tabs(g, tabs):
    """Shops the global client never opens, made Shop screen tabs (shops.json restore.shop_tabs): a `Shop` row
    plus the shop's UIIndex (tab order). The shop's own Info, Grid and Pools are already in the tables."""
    rows = g.setdefault('Shop', {}).setdefault('datas', [])
    have = {int(r.get('ID', 0)) for r in rows}
    info = {int(r.get('ID', 0)): r for r in g.get('Info', {}).get('datas', [])}
    n = 0
    for t in tabs:
        sid = int(t['ID'])
        if sid not in info:
            continue
        if sid not in have:
            rows.append({'ID': sid}); have.add(sid); n += 1
        if t.get('UIIndex'):
            info[sid]['UIIndex'] = int(t['UIIndex'])
    return n


def apply_coop_min_players(g, min_players):
    n = 0
    for mode in g.get('Mode', {}).get('datas', []):
        for item in mode.get('ModeItems', []):
            if int(item.get('PlayerMin', 0)) > min_players:
                item['PlayerMin'] = min_players
                n += 1
    return n


def apply_umbrella_weapons(g, umbrellas):
    """Add/update Parasol Etiquette weapons (1070000 + umbrella_id) with dedicated NewWeaponType=23.
    Every Parasol strictly follows its own Umbrella skin AssetFullName from umbrella.bytes
    with zero Bug Net origin (no Weapon_InsectNet_01, no Bug Net RollSpellGroupID/NormalSpellID/StrikeCorrection)."""
    rows = g.get('Weapon', {}).get('datas', [])
    by_id = {int(r.get('ID', 0)): r for r in rows}
    changed = 0
    for u in umbrellas:
        uid = int(u.get('ID', 0))
        asset = u.get('AssetFullName')
        if not uid or not asset:
            continue
        tid = PARASOL_BASE + uid
        want = {
            'ID': tid,
            'ItemID': tid,
            'Durability': 100,
            'WeaponPropertyID': 1001001,
            'BaseScore': 1,
            'NormalSpellID': 1000000,       # Neutral pose (zero Bug Net 1004000/100400 origin)
            'AssetFullName': asset,         # Strictly follows each umbrella skin ID from umbrella.bytes
            'NewWeaponSystemType': 6,
            'NewWeaponType': 23,            # Dedicated Parasol Etiquette type (zero conflict with Bug Net 7 or Shovel 22)
        }
        cur = by_id.get(tid)
        if cur is None:
            rows.append(want)
            by_id[tid] = want
            changed += 1
        elif cur != want:
            cur.clear()
            cur.update(want)
            changed += 1
    return changed


def apply_umbrella_items(g, umbrellas):
    """Add matching Item rows (1070000 + umbrella_id) with each umbrella's icon & name."""
    rows = g.get('Item', {}).get('datas', [])
    existing = {int(r.get('ID', 0)) for r in rows}
    added = 0
    for u in umbrellas:
        uid = int(u.get('ID', 0))
        if not uid:
            continue
        tid = PARASOL_BASE + uid
        if tid in existing:
            continue
        rows.append({
            'ID': tid,
            'TextID': uid,
            'IconID': uid,
            'RelateID': tid,
            'Quality': 3,
            'NewBagItemTag': 2,         # EBagItemTag_Weapon
        })
        existing.add(tid)
        added += 1
    return added


def apply_missing_rod_icons(g):
    """Point Practical Fishing Rod (1006004, whose icon_caijidaoju_yugan_04 PNG is absent from the client manifest)
    to icon_caijidaoju_yugan_01, and register UIExpressionIcon ID 2009 (Umbrella icon for Parasol Etiquette)."""
    n = 0
    for r in g.get('Icon', {}).get('datas', []):
        if int(r.get('ID', 0)) == 1006004:
            want = [
                'Texture/Item/Weapon/icon_caijidaoju_yugan_01',
                'Texture/Item/Weapon/icon_caijidaoju_yugan_01_1024',
                'Texture/Item/Weapon/icon_caijidaoju_yugan_01_512',
            ]
            if r.get('AssetFullName') != want:
                r['AssetFullName'] = want
                n += 1
    expr_icons = g.get('UIExpressionIcon', {}).get('datas', [])
    # UIExpressionIcon MUST reference a sprite inside the Dongzuo SpriteAtlas (external paths like Texture/Item/Umbrella/ throw NullReferenceException in UIMainSystem.OnPanelReady).
    # icon_gongju_01 is the official unused Umbrella icon inside the Dongzuo atlas (02 is Bug Net, 04 is Water Bottle).
    want_expr_icon = 'Texture/Icon/Dongzuo/icon_gongju_01'
    has_2009 = False
    for r in expr_icons:
        if int(r.get('ID', 0)) == 2009:
            has_2009 = True
            if r.get('AssetFullName') != want_expr_icon:
                r['AssetFullName'] = want_expr_icon
                n += 1
    if not has_2009:
        expr_icons.append({'ID': 2009, 'AssetFullName': want_expr_icon})
        n += 1
    return n


def apply_dye_slot_count(g, slots):
    """Set Fashion_ColoringPlan_Count (dye slots incl. the original-colour slot 0; qol.json dye_slots)."""
    n = 0
    for r in g.get('Config', {}).get('datas', []):
        if r.get('Key') == 'Fashion_ColoringPlan_Count':
            if r.get('Values') != [str(slots)]:
                r['Values'] = [str(slots)]
                n += 1
    return n


def apply_umbrella_tool_expression(g):
    """Restore Shovel entry (ID 2008) to its original IconID 2008, and add dedicated
    Tools bar entry ID 2009 ('Parasol Etiquette', IconID 4000, NewExpressionType=3)."""
    rows = g.get('Expression', {}).get('datas', [])
    n = 0
    has_2009 = False
    for r in rows:
        rid = int(r.get('ID', 0))
        if rid == 2008 and int(r.get('IconID', 0)) != 2008:
            r['IconID'] = 2008
            n += 1
        elif rid == 2009:
            has_2009 = True
            if int(r.get('IconID', 0)) != 2009:
                r['IconID'] = 2009
                n += 1
    if not has_2009:
        rows.append({
            'ID': 2009,
            'TextID': 2009,
            'IconID': 2009,
            'ExpressionGroupInfo': [{'Index': 1, 'IsShow': True}],
            'NewExpressionType': 3,
        })
        n += 1
    return n


def apply_umbrella_tool_string(g):
    """Restore StringExpression ID 2008 to 'Shovel', add StringExpression ID 2009
    ('Parasol Etiquette'), and update any Fishing Rod text referencing Sherry -> Chang."""
    n = 0
    se_rows = g.get('StringExpression', {}).get('datas', [])
    has_2009 = False
    for r in se_rows:
        rid = int(r.get('ID', 0))
        if rid == 2008:
            txt = r.get('Text', [])
            if txt and txt[0] != 'Shovel':
                txt[0] = 'Shovel'
                r['Text'] = txt
                n += 1
        elif rid == 2009:
            has_2009 = True
            txt = r.get('Text', [])
            if not txt or txt[0] != 'Parasol Etiquette':
                r['Text'] = ['Parasol Etiquette', '', '', '']
                n += 1
    if not has_2009:
        se_rows.append({'ID': 2009, 'Text': ['Parasol Etiquette', '', '', '']})
        n += 1
    for tbl in g.values():
        if not isinstance(tbl, dict) or 'datas' not in tbl:
            continue
        for r in tbl['datas']:
            txts = r.get('Text')
            if not isinstance(txts, list):
                continue
            for i, t in enumerate(txts):
                if isinstance(t, str) and 'sherry' in t.lower() and ('fishing rod' in t.lower() or 'fishingrod' in t.lower()):
                    nt = t.replace("Sherry's General Store", "Chang's Lifestyle Store").replace("Sherry's", "Chang's").replace('Sherry', 'Chang')
                    if nt != t:
                        txts[i] = nt
                        n += 1
    return n


def apply_remove_outfit_gender(g):
    """QOL: remove gender & character restrictions (NewSexType / OnlyCharacterID) on outfits."""
    n = 0
    for r in g.get('FashionInfo', {}).get('datas', []):
        changed = False
        if r.pop('NewSexType', None):
            changed = True
        if r.pop('OnlyCharacterID', None):
            changed = True
        if changed:
            n += 1
    return n


def plaza_stage(g):
    """Plaza stage (qol.json plaza_stage): every event stage's dates removed (default stage), then the chosen
    SceneTheme row gets a permanent date window, so the game shows it (it picks a row whose window holds today; windows never overlap)."""
    import datetime
    n = clear_event_themes(g)
    cfg = QOL.get('plaza_stage') or {}
    rows = g.setdefault('SceneTheme', {}).setdefault('datas', [])
    by_id = {int(r.get('ID', 0)): r for r in rows}
    out = [f'{n} off']
    tid = cfg.get('theme_id')
    rot = cfg.get('rotation') or {}
    rotating = bool(rot.get('enabled') and rot.get('themes'))
    if tid and int(tid) in by_id and not rotating:   # with a rotation: default stage after it ends
        by_id[int(tid)]['OpeningTime'], by_id[int(tid)]['ClosingTime'] = '2000-01-01 00:00:00', '2099-12-31 23:59:59'
        out.append(f'stage {tid} on')
    if rot.get('enabled') and rot.get('themes'):
        fmt = '%Y-%m-%d %H:%M:%S'
        t = datetime.datetime.strptime(rot['start'], fmt)
        step = datetime.timedelta(minutes=int(rot.get('minutes', 10)))
        end = t + datetime.timedelta(days=int(rot.get('days', 1)))
        rid, k, added = int(rot.get('first_row_id', 90000)), 0, 0
        rows[:] = [r for r in rows if int(r.get('ID', 0)) < rid]   # earlier rotation rows (ids from first_row_id up)
        while t < end:
            src = by_id.get(int(rot['themes'][k % len(rot['themes'])]))
            if src:   # appended after the permanent row: the game takes the last row whose window holds now
                rows.append({'ID': rid + added, 'AssetPath': src['AssetPath'],
                             'OpeningTime': t.strftime(fmt), 'ClosingTime': (t + step - datetime.timedelta(seconds=1)).strftime(fmt)})
                added += 1
            t += step
            k += 1
        out.append(f"rotation {added} slots of {rot.get('minutes', 10)} min")
    return ', '.join(out)


def open_event_npcs(g):
    """Seasonal event characters (world.json event_dungeons.npcs): their date window opened, so each event
    dungeon's character can stand in its themed plaza; the server lets players in only while that theme shows."""
    cfg = WORLD.get('event_dungeons') or {}
    ids = {int(i) for i in cfg.get('npcs', [])}
    n = 0
    for r in g.get('Info', {}).get('datas', []):
        if int(r.get('ID', 0)) in ids:
            r['OpeningTime'], r['ClosingTime'] = cfg.get('npc_open', '2000-01-01 00:00:00'), cfg.get('npc_close', '2099-12-31 23:59:59')
            n += 1
    return n


def open_wishing_trees(g):
    """qol.json wishing_trees_open: every Wishing Tree (BlessingTree) open from `open` to `close`, so all of them
    can be used at once (official opened each for its own few weeks; several were already open at the same time)."""
    cfg = QOL.get('wishing_trees_open') or {}
    n = 0
    for r in g.get('BlessingTree', {}).get('datas', []):
        r['OpeningTime'], r['ClosingTime'] = cfg.get('open', '2026-11-30 00:00:00'), cfg.get('close', '2099-12-31 23:59:59')
        n += 1
    return n


def clear_dates(table, skip_field=None, skip_values=()):
    """Remove OpeningTime / ClosingTime from every row of a table (qol.json permanent_banners / permanent_events):
    the game then treats the banner or event as always open and shows no countdown."""
    def fn(g):
        n = 0
        for r in g.get(table, {}).get('datas', []):
            if skip_field and r.get(skip_field) in skip_values:
                continue
            if r.pop('OpeningTime', None) is not None:
                n += 1
            r.pop('ClosingTime', None)
        return n
    return fn


def _pack_dirs():
    """--packs-dir <folder>: content packs (packs/<name>/) whose tables/*.json rows also go into the client tables,
    so a server instance loading the same packs (--packs-dir) and its players agree (server/game/packs.py format)."""
    out = []
    if '--packs-dir' in sys.argv:
        root = sys.argv[sys.argv.index('--packs-dir') + 1]
        for d in sorted(os.listdir(root)):
            full = os.path.join(root, d)
            if os.path.isdir(full) and not d.startswith(('_', '.')):
                meta = {}
                if os.path.exists(os.path.join(full, 'pack.json')):
                    meta = json.load(open(os.path.join(full, 'pack.json'), encoding='utf-8'))
                if meta.get('enabled', True) is not False:
                    out.append(full)
    return out


def _table_protos():
    """table file base name -> protocol message (same mapping as server/tools/extract_config.py)."""
    from google.protobuf import descriptor_pb2
    fds = descriptor_pb2.FileDescriptorSet()
    fds.ParseFromString(open(os.path.join(SERVER_DIR, 'proto', 'overfield.desc'), 'rb').read())
    return {m.name[3:-5].lower(): fd.package + '.' + m.name for fd in fds.file for m in fd.message_type
            if m.name.startswith('All') and m.name.endswith('Datas')}


def apply_pack_tables(by_base, report, cache=None):
    """Merge every --packs-dir pack's tables/<file>.json rows by ID: new IDs are added; an existing ID is replaced
    only with "_override": true on the row (as on the server)."""
    tops = None
    for d in _pack_dirs():
        for f in sorted(os.listdir(os.path.join(d, 'tables'))) if os.path.isdir(os.path.join(d, 'tables')) else []:
            if not f.endswith('.json'):
                continue
            base = f[:-5]
            obj = by_base.get(base + '.bytes')
            if obj is None:
                report.setdefault('pack_tables_missing', []).append(base)
                continue
            tops = tops or _table_protos()
            proto = tops.get(base.replace('_', '')) or tops.get(base.lower()) or tops.get(base.split('_')[0])
            rows_by_sheet = json.load(open(os.path.join(d, 'tables', f), encoding='utf-8-sig'))

            def merge(g, rows_by_sheet=rows_by_sheet):
                added = replaced = 0
                for sheet, rows in rows_by_sheet.items():
                    datas = g.setdefault(sheet, {}).setdefault('datas', [])
                    at = {int(r.get('ID', 0)): i for i, r in enumerate(datas)}
                    for r in rows:
                        if not isinstance(r, dict):
                            continue
                        ovr = bool(r.get('_override'))
                        r = {k: v for k, v in r.items() if not k.startswith('_')}
                        rid = int(r.get('ID', 0))
                        if rid in at:
                            if ovr:
                                datas[at[rid]] = r; replaced += 1
                        else:
                            at[rid] = len(datas); datas.append(r); added += 1
                return f'{added} added, {replaced} replaced'
            report[f'pack {os.path.basename(d)}/{base}'] = _patch_table(obj, proto, merge, cache)


def patch_config_bundle(src_bytes, shops_cfg, min_players):
    env = UnityPy.load(src_bytes)
    report = {}
    cache = {}
    by_base = {os.path.basename(p): obj for p, obj in env.container.items()}

    # Read umbrella list first so weapon.bytes & item.bytes can register all Parasol Etiquette Tools
    umbrellas = []
    if 'umbrella.bytes' in by_base:
        t = by_base['umbrella.bytes'].read()
        cls = message_factory.GetMessageClass(pool.FindMessageTypeByName('protocol.AllUmbrellaDatas'))
        m = cls()
        m.ParseFromString(t.m_Script.encode('utf-8', 'surrogateescape'))
        ug = json_format.MessageToDict(m, preserving_proto_field_name=True)
        umbrellas = ug.get('Umbrella', {}).get('datas', [])

    if 'scene.bytes' in by_base:
        report['scene_themes_off'] = _patch_table(by_base['scene.bytes'], 'protocol.AllSceneDatas', plaza_stage, cache)
    if 'shop.bytes' in by_base:
        def shops_fn(g):
            out = {'restored': apply_shop_overrides(g, shops_cfg.get('restore') or {})}   # official slots, always
            out['tabs'] = apply_shop_tabs(g, (shops_cfg.get('restore') or {}).get('shop_tabs') or [])
            if qol_on('shop_rods_in_chang'):
                out['rods'] = apply_shop_overrides(g, shops_cfg)
            return out
        report['shop'] = _patch_table(by_base['shop.bytes'], 'protocol.AllShopDatas', shops_fn, cache)
    if 'npc.bytes' in by_base and WORLD.get('event_dungeons'):
        report['event_npcs_open'] = _patch_table(by_base['npc.bytes'], 'protocol.AllNPCDatas', open_event_npcs, cache)
    if 'blessingtree.bytes' in by_base and qol_on('wishing_trees_open'):
        report['wishing_trees_open'] = _patch_table(by_base['blessingtree.bytes'], 'protocol.AllBlessingTreeDatas', open_wishing_trees, cache)
    if 'teamgameplay.bytes' in by_base:
        report['coop_min_updated'] = _patch_table(by_base['teamgameplay.bytes'], 'protocol.AllTeamGameplayDatas', lambda g: apply_coop_min_players(g, min_players), cache)
    if umbrellas and 'weapon.bytes' in by_base and qol_on('parasol_tool'):
        report['umbrella_weapons_added'] = _patch_table(by_base['weapon.bytes'], 'protocol.AllWeaponDatas', lambda g: apply_umbrella_weapons(g, umbrellas), cache)
    if umbrellas and 'item.bytes' in by_base and qol_on('parasol_tool'):
        report['umbrella_items_added'] = _patch_table(by_base['item.bytes'], 'protocol.AllItemDatas', lambda g: apply_umbrella_items(g, umbrellas), cache)
    if 'ui.bytes' in by_base:
        report['rod_icons_fixed'] = _patch_table(by_base['ui.bytes'], 'protocol.AllUIDatas', apply_missing_rod_icons, cache)
    if 'globalconfig.bytes' in by_base:
        report['dye_slots'] = _patch_table(by_base['globalconfig.bytes'], 'protocol.AllGlobalConfigDatas',
                                           lambda g: apply_dye_slot_count(g, int(qol_value('dye_slots', 10))), cache)
    if 'expression.bytes' in by_base and qol_on('parasol_tool'):
        report['umbrella_tool_icon'] = _patch_table(by_base['expression.bytes'], 'protocol.AllExpressionDatas', apply_umbrella_tool_expression, cache)
    if 'string_english.bytes' in by_base and qol_on('parasol_tool'):
        report['umbrella_tool_label'] = _patch_table(by_base['string_english.bytes'], 'protocol.AllStringDatas', apply_umbrella_tool_string, cache)
    if 'gacha.bytes' in by_base and qol_on('permanent_banners'):
        report['banners_undated'] = _patch_table(by_base['gacha.bytes'], 'protocol.AllGachaDatas', clear_dates('Info'), cache)
    if 'activity.bytes' in by_base and qol_on('permanent_events'):
        skip = (QOL.get('permanent_events') or {}).get('skip_types', [])
        names = {13: 'EActivityType_ActivityJinli'}
        report['events_undated'] = _patch_table(by_base['activity.bytes'], 'protocol.AllActivityDatas',
                                                clear_dates('Activity', 'NewActivityType', [names.get(t, t) for t in skip] + skip), cache)
    if 'fashion.bytes' in by_base and qol_on('outfit_any_gender'):
        report['outfit_gender_unlocked'] = _patch_table(by_base['fashion.bytes'], 'protocol.AllFashionDatas', apply_remove_outfit_gender, cache)
    apply_pack_tables(by_base, report, cache)   # --packs-dir: a server instance's own content packs (last, so they win)
    return env.file.save(packer='lz4'), report


def build_patch(patch_dir, new_version='2026-11-28-07-45-00-rz-park'):
    patch_meta_path = os.path.join(patch_dir, 'patch.json')
    files_json_path = os.path.join(patch_dir, 'files.json')
    manifest_dir = os.path.join(patch_dir, 'ManifestFiles')
    files_dir = os.path.join(patch_dir, 'files')

    meta = json.load(open(patch_meta_path, encoding='utf-8'))
    old_version = meta['version']
    old_manifest_path = os.path.join(manifest_dir, f'PackageManifest_DefaultPackage_{old_version}.bytes')
    m = yoo.read(old_manifest_path)

    # Identify home_scene and pbstaticconfigure bundle entries in the manifest
    home_b = next(b for b in m.bundles if 'assets_scenes_home_scene' in b['name'])
    cfg_b = next(b for b in m.bundles if 'pbstaticconfigure' in b['name'])

    old_home_file = os.path.join(files_dir, f"{home_b['hash']}.bundle")
    old_cfg_file = os.path.join(files_dir, f"{cfg_b['hash']}.bundle")

    shops_cfg = json.load(open(os.path.join(SERVER_DIR, 'packs', 'official', 'systems', 'shops.json'), encoding='utf-8'))
    coop_cfg = json.load(open(os.path.join(SERVER_DIR, 'packs', 'official', 'systems', 'coop.json'), encoding='utf-8'))
    min_players = int(qol_value('coop_min_players', 3))

    home_bytes, scene_report = patch_home_scene(open(old_home_file, 'rb').read())
    cfg_bytes, cfg_report = patch_config_bundle(open(old_cfg_file, 'rb').read(), shops_cfg, min_players)

    new_home_hash = yoo.file_hash(home_bytes)
    new_cfg_hash = yoo.file_hash(cfg_bytes)

    home_b['hash'] = new_home_hash
    home_b['crc'] = yoo.file_crc(home_bytes)
    home_b['size'] = len(home_bytes)
    home_b['unity_crc'] = 0

    cfg_b['hash'] = new_cfg_hash
    cfg_b['crc'] = yoo.file_crc(cfg_bytes)
    cfg_b['size'] = len(cfg_bytes)
    cfg_b['unity_crc'] = 0

    m.header['version'] = new_version

    # Write new bundles
    new_home_file = os.path.join(files_dir, f'{new_home_hash}.bundle')
    new_cfg_file = os.path.join(files_dir, f'{new_cfg_hash}.bundle')
    open(new_home_file, 'wb').write(home_bytes)
    open(new_cfg_file, 'wb').write(cfg_bytes)

    # Remove old superseded bundles if hashes changed
    for old_f, new_f in ((old_home_file, new_home_file), (old_cfg_file, new_cfg_file)):
        if os.path.normcase(old_f) != os.path.normcase(new_f) and os.path.exists(old_f):
            os.remove(old_f)

    # Write new manifest, hash, version
    new_manifest_name = f'PackageManifest_DefaultPackage_{new_version}.bytes'
    new_hash_name = f'PackageManifest_DefaultPackage_{new_version}.hash'
    new_manifest_path = os.path.join(manifest_dir, new_manifest_name)
    new_hash_path = os.path.join(manifest_dir, new_hash_name)
    version_path = os.path.join(manifest_dir, 'PackageManifest_DefaultPackage.version')

    m_md5 = yoo.write(m, new_manifest_path)
    open(new_hash_path, 'w', encoding='utf-8').write(m_md5)
    open(version_path, 'w', encoding='utf-8').write(new_version)

    # Remove old manifest & hash if version changed
    if old_version != new_version:
        for ext in ('bytes', 'hash'):
            p = os.path.join(manifest_dir, f'PackageManifest_DefaultPackage_{old_version}.{ext}')
            if os.path.exists(p):
                os.remove(p)

    # Update files.json and patch.json
    files_map = {
        f'{new_home_hash}.bundle': f'patch\\files\\{new_home_hash}.bundle',
        f'{new_cfg_hash}.bundle': f'patch\\files\\{new_cfg_hash}.bundle',
        'PackageManifest_DefaultPackage.version': 'patch\\ManifestFiles\\PackageManifest_DefaultPackage.version',
        new_manifest_name: f'patch\\ManifestFiles\\{new_manifest_name}',
        new_hash_name: f'patch\\ManifestFiles\\{new_hash_name}',
    }
    open(files_json_path, 'w', encoding='utf-8').write(json.dumps(files_map, indent=0))

    meta['version'] = new_version
    meta['changes'] = [
        'default plaza stage (config)',
        'plaza event furniture off (home scene)',
        'plaza park invisible wall off (包围盒v1)',
        'Chang store fishing rods & Sherry cleanup (shop config)',
        'Co-op min players 2 (teamgameplay config)',
        'Penguin Costume in Toy Costume shop (shop config)',
        'Camellia Moon Memories Shop tab (shop config)',
        'Official CN Shovel (1007001) & Treasure Maps (5070001/5070002) in Sherry store (shop config)',
        'event dungeon characters open (npc config)',
        'all Wishing Trees open (blessingtree config)',
        'Parasol Etiquette tool (NewWeaponType 23, ID 2009; weapon + item + expression config)',
    ]
    open(patch_meta_path, 'w', encoding='utf-8').write(json.dumps(meta, ensure_ascii=False))

    print('Patched OK:', new_version)
    print('  home_scene:', new_home_hash, len(home_bytes), scene_report)
    print('  config    :', new_cfg_hash, len(cfg_bytes), cfg_report)
    print('  manifest  :', m_md5)


if __name__ == '__main__':
    pdir = sys.argv[1] if len(sys.argv) > 1 else r'H:\Backup\Overfield Archive\Server\patch'
    ver = sys.argv[2] if len(sys.argv) > 2 else '2026-11-28-07-45-00-rz-park'
    build_patch(pdir, ver)
