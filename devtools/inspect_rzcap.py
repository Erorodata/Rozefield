"""Inspect & verify a community .rzcap / .rzsave capture file before merging or uploading.

    py devtools/inspect_rzcap.py captures/capture_20261129_150000.rzcap

Shows:
  - Total gameplay messages, unique types, and brand-new C2S requests vs docs/progress_data.json
  - Privacy verification (confirms 0 private login/token/chat bodies are present)
  - Highlights any of the remaining community capture targets (Co-op, Wishing Tree, Part-Time, Field Extras)
"""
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
    'ChangeSignReq', 'ChangeSignRsp',
}

PRIORITY_KEYS = {
    'Co-op (Pop Balloons / Aerial Adventure)': ('Multi', 'Coop', 'Balloon', 'Aerial', 'Match', 'PlayMode'),
    'Wishing Tree / Wish Stone / Moon':        ('Wish', 'BlessTree', 'Moon', 'PartTime', 'DailyTask'),
    'Field Extras (Coin/Supply/Camp/Clap)':    ('Coin', 'SupplyBox', 'CampFire', 'Clap', 'SitChair', 'Musical'),
    'Exploration':                             ('Explore', 'Interval'),
}


def main():
    if len(sys.argv) < 2:
        print('Usage: py devtools/inspect_rzcap.py <path/to/capture.rzcap>')
        sys.exit(1)
    path = sys.argv[1]
    data = open(path, 'rb').read()
    meta, msgs = ip.read_rzsave_bytes(data)

    cnt = collections.Counter()
    leaked_private = []
    for m in msgs:
        name = m.get('name', '?')
        body = m.get('body') or {}
        cnt[name] += 1
        if name in PRIVATE_NAMES and body:
            leaked_private.append(name)

    pdp = os.path.join(ROOT, 'docs', 'progress_data.json')
    prev_seen = set(json.load(open(pdp, encoding='utf-8')).get('seen_requests', [])) if os.path.isfile(pdp) else set()
    reqs = sorted(k for k in cnt if k.endswith('Req'))
    brand_new = [r for r in reqs if r not in prev_seen and r not in ('PlayerPingReq', 'PlayerSceneRecordReq')]

    print(f'File           : {path} ({len(data):,} bytes)')
    print(f'Header Meta    : {meta}')
    print(f'Total Messages : {len(msgs):,} ({len(cnt)} unique types, {len(reqs)} C2S requests)')
    print(f'Privacy Check  : {"PASS (0 private auth/chat bodies)" if not leaked_private else f"WARNING: {len(leaked_private)} private bodies found!"}')
    if brand_new:
        print(f'NEW C2S Reqs   : {len(brand_new)} -> {brand_new}')

    for title, kws in PRIORITY_KEYS.items():
        hits = [(k, cnt[k]) for k in sorted(cnt) if any(w.lower() in k.lower() for w in kws)]
        if hits:
            print(f'\n[{title}]')
            for k, n in hits:
                print(f'  {k:44s} x{n}')


if __name__ == '__main__':
    main()
