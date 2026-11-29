"""Inspect, trace transactions, diff, and harvest preservation data from .rzcap / .rzsave captures.

Usage:
    py devtools/inspect_rzcap.py <capture.rzcap>
    py devtools/inspect_rzcap.py <capture.rzcap> --tx [FILTER]
    py devtools/inspect_rzcap.py <capture.rzcap> --harvest [out.json]
    py devtools/inspect_rzcap.py --diff <official.rzcap> <local.rzcap> [FILTER]

Inspired by WowPacketParser, FFXIV Machina, and Iridium:
  - Summary   : C2S/S2C counts, unique opcodes, privacy audit, brand-new C2S requests
  - --tx      : Pairs every C2S Req with its S2C Rsp (by packet_id) + all S2C Notices within 500ms
  - --diff    : Field-by-field comparison of Official vs Private Server transactions (spots missing notices/fields)
  - --harvest : Auto-extracts dungeon starts, rewards, campfires, instruments, shop pools, & unseen opcodes
"""
import argparse
import collections
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'server'))
sys.path.insert(1, os.path.join(ROOT, 'server', 'tools'))

import import_player as ip  # noqa: E402

PRIVATE_NAMES = {
    'VerifyLoginTokenReq', 'VerifyLoginTokenRsp', 'PlayerLoginReq', 'PlayerLoginRsp',
    'ClientLogAuthReq', 'ClientLogAuthRsp', 'ClientLogMessageReq', 'ClientLogMessageRsp',
    'SendChatMsgReq', 'SendChatMsgRsp', 'ChatMsgNotice', 'ChatMsgRecordInitNotice',
    'PrivateChatOfflineNotice', 'PrivateChatMsgRecordReq', 'PrivateChatMsgRecordRsp',
    'ChangeSignReq', 'ChangeSignRsp', 'ReportReq', 'ReportRsp',
    'AccountNameBindingCancelReq', 'AccountNameBindingCancelRsp',
}

PRIORITY_KEYS = {
    'Co-op (Pop Balloons / Aerial Adventure)': ('Multi', 'Coop', 'Balloon', 'Aerial', 'Match', 'PlayMode'),
    'Wishing Tree / Wish Stone / Moon':        ('Wish', 'BlessTree', 'Moon', 'PartTime', 'DailyTask'),
    'Field Extras (Coin/Supply/Camp/Clap)':    ('Coin', 'SupplyBox', 'CampFire', 'Clap', 'SitChair', 'Musical', 'MusicNote'),
    'Abyss & Dungeons':                        ('Abyss', 'Dungeon'),
    'Exploration':                             ('Explore', 'Interval'),
}

NOISE = {'PlayerPingReq', 'PlayerPingRsp', 'PlayerSceneRecordReq', 'PlayerSceneSyncDataNotice', 'ServerSceneSyncDataNotice'}


def load_capture(path):
    data = open(path, 'rb').read()
    meta, msgs = ip.read_rzsave_bytes(data)
    return len(data), meta, msgs


def build_transactions(msgs, window_sec=0.5):
    """Group each C2S Req with its matching S2C Rsp (by packet_id or name) and S2C Notices within window_sec."""
    txs = []
    n = len(msgs)
    for i, m in enumerate(msgs):
        if m.get('dir') != 'C2S' or not m.get('name', '').endswith('Req'):
            continue
        req_name = m['name']
        if req_name in NOISE:
            continue
        rsp_expect = req_name[:-3] + 'Rsp'
        pid = (m.get('head') or {}).get('packet_id')
        t0 = m.get('t', 0.0)
        rsp = None
        notices = []
        for j in range(i + 1, min(n, i + 40)):
            nxt = msgs[j]
            dt = nxt.get('t', t0) - t0
            if dt > window_sec and rsp is not None:
                break
            if nxt.get('dir') != 'S2C':
                continue
            nn = nxt.get('name', '')
            if nn in NOISE:
                continue
            npid = (nxt.get('head') or {}).get('packet_id')
            if rsp is None and nn == rsp_expect and (not pid or not npid or npid == pid):
                rsp = (dt * 1000.0, nxt)
            elif nn.endswith('Notice') and dt <= window_sec:
                notices.append((dt * 1000.0, nxt))
        txs.append({'req': m, 'rsp': rsp, 'notices': notices})
    return txs


def print_summary(path, fsize, meta, msgs):
    cnt = collections.Counter()
    c2s = s2c = 0
    leaked_private = []
    for m in msgs:
        name = m.get('name', '?')
        body = m.get('body') or {}
        cnt[name] += 1
        if m.get('dir') == 'C2S':
            c2s += 1
        else:
            s2c += 1
        if name in PRIVATE_NAMES and body:
            leaked_private.append(name)

    pdp = os.path.join(ROOT, 'docs', 'progress_data.json')
    prev_seen = set(json.load(open(pdp, encoding='utf-8')).get('seen_requests', [])) if os.path.isfile(pdp) else set()
    reqs = sorted(k for k in cnt if k.endswith('Req'))
    brand_new = [r for r in reqs if r not in prev_seen and r not in NOISE]

    print(f'File           : {path} ({fsize:,} bytes)')
    print(f'Header Meta    : {meta}')
    print(f'Total Messages : {len(msgs):,}  (C2S: {c2s:,} / S2C: {s2c:,} | {len(cnt)} unique types, {len(reqs)} C2S requests)')
    print(f'Privacy Check  : {"PASS (0 private auth/chat bodies)" if not leaked_private else f"WARNING: {len(leaked_private)} private bodies found!"}')
    if brand_new:
        print(f'NEW C2S Reqs   : {len(brand_new)} -> {brand_new}')

    for title, kws in PRIORITY_KEYS.items():
        hits = [(k, cnt[k]) for k in sorted(cnt) if any(w.lower() in k.lower() for w in kws)]
        if hits:
            print(f'\n[{title}]')
            for k, num in hits:
                print(f'  {k:44s} x{num}')


def print_transactions(msgs, flt=None):
    txs = build_transactions(msgs)
    shown = 0
    for tx in txs:
        rn = tx['req']['name']
        if flt and flt.lower() not in rn.lower():
            continue
        shown += 1
        rb = json.dumps(tx['req'].get('body') or {}, ensure_ascii=False)
        print(f'\n--> C2S {rn}  {rb[:180]}')
        if tx['rsp']:
            ms, rm = tx['rsp']
            sb = json.dumps(rm.get('body') or {}, ensure_ascii=False)
            print(f'  <-- S2C (+{ms:5.0f}ms) {rm["name"]}  {sb[:220]}')
        else:
            print('  <-- (no matching Rsp in window)')
        for ms, nm in tx['notices']:
            nb = json.dumps(nm.get('body') or {}, ensure_ascii=False)
            print(f'  <== NTC (+{ms:5.0f}ms) {nm["name"]}  {nb[:220]}')
    print(f'\nTotal transactions shown: {shown}')


def diff_captures(path_off, path_loc, flt=None):
    _, _, m_off = load_capture(path_off)
    _, _, m_loc = load_capture(path_loc)
    tx_off = build_transactions(m_off)
    tx_loc = build_transactions(m_loc)

    by_req_off = collections.defaultdict(list)
    by_req_loc = collections.defaultdict(list)
    for tx in tx_off:
        by_req_off[tx['req']['name']].append(tx)
    for tx in tx_loc:
        by_req_loc[tx['req']['name']].append(tx)

    common = sorted(set(by_req_off) & set(by_req_loc))
    if flt:
        common = [r for r in common if flt.lower() in r.lower()]

    print(f'Comparing {len(common)} common request types (Official vs Local):')
    for rn in common:
        o, l = by_req_off[rn][0], by_req_loc[rn][0]
        o_keys = set((o['rsp'][1].get('body') or {}).keys()) if o['rsp'] else set()
        l_keys = set((l['rsp'][1].get('body') or {}).keys()) if l['rsp'] else set()
        o_ntc = sorted({nm['name'] for _, nm in o['notices']})
        l_ntc = sorted({nm['name'] for _, nm in l['notices']})
        missing_keys = sorted(o_keys - l_keys)
        missing_ntc = sorted(set(o_ntc) - set(l_ntc))
        if missing_keys or missing_ntc:
            print(f'\n[DIFF] {rn}')
            if missing_keys:
                print(f'  Missing Rsp fields : {missing_keys}')
            if missing_ntc:
                print(f'  Missing Notices    : {missing_ntc}')
            print(f'  Official Notices   : {o_ntc}')
            print(f'  Local Notices      : {l_ntc}')


def harvest_capture(msgs, out_path=None):
    out = {
        'dungeon_starts': {},
        'campfires': [],
        'musical_items': [],
        'music_notes': [],
        'abyss_info': [],
        'rewards_sample': [],
        'unseen_requests': [],
    }
    pdp = os.path.join(ROOT, 'docs', 'progress_data.json')
    prev_seen = set(json.load(open(pdp, encoding='utf-8')).get('seen_requests', [])) if os.path.isfile(pdp) else set()
    seen_reqs = set()
    last_dungeon = None

    for m in msgs:
        n = m.get('name', '')
        b = m.get('body') or {}
        if m.get('dir') == 'C2S' and n.endswith('Req') and n not in NOISE:
            seen_reqs.add(n)
        if n == 'DungeonEnterReq':
            last_dungeon = b.get('dungeon_id')
        elif n == 'DungeonEnterRsp' and last_dungeon:
            team = b.get('team') or {}
            starts = {}
            for slot in ('char1', 'char2', 'char3'):
                sc = team.get(slot) or {}
                if sc.get('Pos') or sc.get('Rot'):
                    starts[slot] = {k: sc[k] for k in ('Pos', 'Rot') if sc.get(k)}
            if starts:
                out['dungeon_starts'][str(last_dungeon)] = starts
        elif n in ('PlaceCampFireNotice', 'RemoveCampFireNotice'):
            out['campfires'].append({'name': n, 'body': b})
        elif n == 'ChangeMusicalItemRsp' and b.get('musical_item_id'):
            out['musical_items'].append(b)
        elif n == 'PlayMusicNoteRsp':
            out['music_notes'].append(b)
        elif n == 'AbyssInfoRsp':
            out['abyss_info'].append(b)
        elif n in ('TreasureBoxOpenRsp', 'AreaLevelUpRsp', 'ExploreRewardRsp', 'SupplyBoxRewardRsp') and len(out['rewards_sample']) < 50:
            out['rewards_sample'].append({'name': n, 'body': b})

    out['unseen_requests'] = sorted(seen_reqs - prev_seen)
    summary = {k: len(v) for k, v in out.items()}
    print('Harvested preservation data:', summary)
    if out_path:
        with open(out_path, 'w', encoding='utf-8') as f:
            json.dump(out, f, indent=2, ensure_ascii=False)
        print(f'Wrote harvest JSON -> {out_path}')
    else:
        print(json.dumps(out, indent=2, ensure_ascii=False)[:2000])


def main():
    ap = argparse.ArgumentParser(description='Inspect, trace, diff, and harvest .rzcap / .rzsave captures.')
    ap.add_argument('file', nargs='?', help='Capture file (.rzcap or .rzsave)')
    ap.add_argument('--tx', nargs='?', const='', metavar='FILTER', help='Show Req -> Rsp + Notices transaction trees')
    ap.add_argument('--harvest', nargs='?', const='', metavar='OUT.json', help='Harvest spawns, rewards, instruments, & unseen opcodes')
    ap.add_argument('--diff', nargs='+', metavar='FILE', help='--diff <official.rzcap> <local.rzcap> [FILTER]')
    args = ap.parse_args()

    if args.diff:
        if len(args.diff) < 2:
            ap.error('--diff requires <official.rzcap> <local.rzcap> [FILTER]')
        diff_captures(args.diff[0], args.diff[1], args.diff[2] if len(args.diff) > 2 else None)
        return

    if not args.file:
        ap.print_help()
        sys.exit(1)

    fsize, meta, msgs = load_capture(args.file)
    if args.tx is not None:
        print_transactions(msgs, args.tx or None)
    elif args.harvest is not None:
        harvest_capture(msgs, args.harvest or None)
    else:
        print_summary(args.file, fsize, meta, msgs)


if __name__ == '__main__':
    main()
