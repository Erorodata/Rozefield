"""Astral Atlas (Laplace Tree) boxes, from the game files.

Page numbers in requests and saves are StoneAreaData IDs (1..5, 1001..1003); each page's boxes are the
StoneUnlockData row StoneAreaData[page].UnlockID (page 1 -> 100). A box's official text is StringMoonStoneText
[box StringID] = [title, title, kind, description].

What a box pays (game files decide, captures fill what they don't hold):
  1. the box description "Gain [Name] xN", Name being exactly one item's English name (game files)
  2. packs/*/systems/atlas.json box_rewards "page:box" (captured AbilityBadgePageBoxActiveRsp)
  3. nothing: abilities, map markers and blessings have no game-file link to their item; they are filled from
     captures only (logged as missing, see docs/data_sync.json)
"""
import re

from game import packs

_NAMES = {}
_CN_NAMES = {}
# Official game-file alias where StringMoonStoneText calls Mining Hammer (1003001, NewWeaponType=6) "矿镐" / "Mining Pick"
_TOOL_ALIASES = {'矿镐': 1003001, 'mining pick': 1003001}
_BRACKET_RE = re.compile(r'\[([^\]]*(?:\[[^\]]*\])?[^\]]*)\]\s*[xX×]\s*([\d,]+)')


def box_row(d, page, box_id):
    a = d.row('moonstone', 'StoneAreaData', page) or {}
    row = d.row('moonstone', 'StoneUnlockData', a.get('UnlockID')) or {}
    return next((x for x in row.get('StoneUnlockDataGroupInfo', []) if x.get('BoxID') == box_id), None)


def page_of_unlock(d, unlock_id):
    return next((k for k, a in d.table('moonstone', 'StoneAreaData').items() if a.get('UnlockID') == unlock_id), unlock_id)


def _norm(s):
    return re.sub(r'\W+', ' ', s or '').strip().lower()   # exact name only (case and punctuation aside)


def _by_name(d):
    k = id(d)
    if k not in _NAMES:
        txt = d.table('string_english', 'StringItemText')
        out = {}
        for iid, r in d.table('item', 'Item').items():
            t = (txt.get(r.get('TextID') or iid) or {}).get('Text') or []
            if t and t[0]:
                out.setdefault(_norm(t[0]), []).append(iid)
        _NAMES[k] = out
    return _NAMES[k]


def _by_cn_name(d):
    k = id(d)
    if k not in _CN_NAMES:
        txt = d.table('string_simplified', 'StringItemText')
        out = {}
        for iid, r in d.table('item', 'Item').items():
            t = (txt.get(r.get('TextID') or iid) or {}).get('Text') or []
            if t and t[0]:
                nm = t[0].strip()
                out.setdefault(nm, []).append(iid)
                out.setdefault(nm.replace(' ', ''), []).append(iid)
        _CN_NAMES[k] = out
    return _CN_NAMES[k]


def text(d, box):
    return (d.table('string_english', 'StringMoonStoneText').get((box or {}).get('StringID')) or {}).get('Text') or []


def cn_text(d, box):
    return (d.table('string_simplified', 'StringMoonStoneText').get((box or {}).get('StringID')) or {}).get('Text') or []


def file_rewards(d, page, box_id):
    """[(item, n)] from the box's official game-file description (English StringMoonStoneText first,
    then canonical Chinese StringMoonStoneText to resolve English localization discrepancies such as
    'Eco Screen [2]' vs 'Verdant Screen[2]' and 'Starstone' vs 'Starstones')."""
    box = box_row(d, page, box_id)
    # 1. Try canonical Chinese master text (resolves 100% of Gain boxes unambiguously, incl. nested brackets [xx[1]])
    ct = cn_text(d, box)
    cdesc = ct[3] if len(ct) > 3 else ''
    cm = _BRACKET_RE.findall(cdesc)
    if cdesc.strip().startswith('获得') and cm:
        out = []
        cn_idx = _by_cn_name(d)
        ok = True
        for name, n in cm:
            nm = name.strip()
            if nm in _TOOL_ALIASES:
                out.append((_TOOL_ALIASES[nm], int(n.replace(',', ''))))
                continue
            hits = list(dict.fromkeys(cn_idx.get(nm, []) or cn_idx.get(nm.replace(' ', ''), [])))
            if len(hits) > 1 and '家具' in cdesc:
                hits = [h for h in hits if d.item_tag(h) == 'EBagItemTag_Furniture']
            if len(hits) != 1:
                ok = False
                break
            out.append((hits[0], int(n.replace(',', ''))))
        if ok and out:
            return out
    # 2. Fallback: English description
    t = text(d, box)
    desc = t[3] if len(t) > 3 else ''
    m = _BRACKET_RE.findall(desc)
    if not desc.strip().startswith('Gain') or not m:
        return None
    out = []
    for name, n in m:
        low = _norm(name)
        if low in _TOOL_ALIASES:
            out.append((_TOOL_ALIASES[low], int(n.replace(',', ''))))
            continue
        hits = _by_name(d).get(low, [])
        if len(hits) > 1 and 'furniture' in desc.lower():
            hits = [h for h in hits if d.item_tag(h) == 'EBagItemTag_Furniture']
        if len(hits) != 1:
            return None
        out.append((hits[0], int(n.replace(',', ''))))
    return out


def page_rewards(d, page):
    """[(item, n)] for completing an Astral Atlas page from StoneAreaData[page].RewardTextID -> StringMoonStoneText.
    All 8 official pages (1..5, 1001..1003) state '获得[限定券]x10' / 'Gain [Exclusive Ticket] x10' -> [(110, 10)]."""
    area = d.row('moonstone', 'StoneAreaData', page) or {}
    rtid = area.get('RewardTextID')
    if not rtid:
        return None
    ct = (d.table('string_simplified', 'StringMoonStoneText').get(rtid) or {}).get('Text') or []
    cdesc = ct[3] if len(ct) > 3 else ''
    cm = _BRACKET_RE.findall(cdesc)
    if cdesc.strip().startswith('获得') and cm:
        cn_idx = _by_cn_name(d)
        out = []
        for name, n in cm:
            hits = list(dict.fromkeys(cn_idx.get(name.strip(), [])))
            if len(hits) != 1:
                return None
            out.append((hits[0], int(n.replace(',', ''))))
        if out:
            return out
    et = (d.table('string_english', 'StringMoonStoneText').get(rtid) or {}).get('Text') or []
    edesc = et[3] if len(et) > 3 else ''
    em = _BRACKET_RE.findall(edesc)
    if (edesc.strip().startswith('Gain') or edesc.strip().startswith('Obtained')) and em:
        en_idx = _by_name(d)
        out = []
        for name, n in em:
            hits = list(dict.fromkeys(en_idx.get(_norm(name), [])))
            if len(hits) != 1:
                return None
            out.append((hits[0], int(n.replace(',', ''))))
        if out:
            return out
    return None


def rewards(d, page, box_id):
    """(pairs, source) for one box: source 'capture', 'game files' or None (nothing known)."""
    fr = file_rewards(d, page, box_id)
    if fr:
        return fr, 'game files'
    rw = (packs.system('atlas', 'box_rewards', {}) or {}).get(f'{page}:{box_id}')
    if rw:
        return [tuple(x) for x in rw], 'capture'
    return [], None
