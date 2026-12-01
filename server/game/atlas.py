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


def box_row(d, page, box_id):
    a = d.row('moonstone', 'StoneAreaData', page) or {}
    row = d.row('moonstone', 'StoneUnlockData', a.get('UnlockID')) or {}
    return next((x for x in row.get('StoneUnlockDataGroupInfo', []) if x.get('BoxID') == box_id), None)


def page_of_unlock(d, unlock_id):
    return next((k for k, a in d.table('moonstone', 'StoneAreaData').items() if a.get('UnlockID') == unlock_id), unlock_id)


def _norm(s):
    s = re.sub(r'\W+', ' ', s or '').strip().lower()
    return s[:-1] if s.endswith('s') else s          # "Starstone" in a box text is the item "Starstones"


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


def text(d, box):
    return (d.table('string_english', 'StringMoonStoneText').get((box or {}).get('StringID')) or {}).get('Text') or []


def file_rewards(d, page, box_id):
    """[(item, n)] from the box's own description, or None when it isn't a 'Gain [Name] xN' box with known names."""
    t = text(d, box_row(d, page, box_id))
    desc = t[3] if len(t) > 3 else ''
    m = re.findall(r'\[([^\]]+)\]\s*x\s*([\d,]+)', desc)
    if not desc.strip().startswith('Gain') or not m:
        return None
    out = []
    for name, n in m:
        hits = _by_name(d).get(_norm(name), [])
        if len(hits) != 1:
            return None
        out.append((hits[0], int(n.replace(',', ''))))
    return out


def rewards(d, page, box_id):
    """(pairs, source) for one box: source 'capture', 'game files' or None (nothing known)."""
    fr = file_rewards(d, page, box_id)
    if fr:
        return fr, 'game files'
    rw = (packs.system('atlas', 'box_rewards', {}) or {}).get(f'{page}:{box_id}')
    if rw:
        return [tuple(x) for x in rw], 'capture'
    return [], None
