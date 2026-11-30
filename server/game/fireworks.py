"""Nightly fireworks over the plaza and gardens (scene 9999), qol.json `fireworks`.

Official (capture 24 Nov 2026, client tables):
  * globalconfig Fireworks_Party_StartRealTime = 20 (real hour), Fireworks_Party_StartGameTime = 20 (in-game hour):
    the show starts at the first in-game 20:00 at or after the real start hour. The 24 Nov show started 21:25:00,
    exactly in-game 20:00 (tod 72000) after real 21:00. It ran 900 s, show 10006 (FireworksParty: 10006 = Year of
    the Horse stage, 10007 = anniversary, 10000-10005 the first stage).
  * SceneDataNotice.fireworksInfo {fireworksId, fireworksDurationTime, fireworksStartTime} in scene 9999 (plaza and
    gardens) while the show is on; FireworksStartNotice to the players there when it starts.
  * GmNotice global_notice RollNoticeType_Fireworks, context = the real start hour for each language 0-5 (text 2605
    Firework_Info_Tips: "...will be held tonight at {0}..."). When: globalconfig Fireworks_Notice_Info
    (10001:0:12:3600, 10002:12:18:1800, 10003:18:20:600, 10004:21:22:600) = hours from-to and the repeat in seconds;
    official sent it on the minute mark minus 1 s (20:19:59, 20:29:59).
"""
import asyncio
import logging
import time

from game import packs as _pk

OK = 'StatusCode_OK'
SCENE = 9999
log = logging.getLogger('rozefield')
NOTICE_BANDS = ((0, 12, 3600), (12, 18, 1800), (18, 20, 600), (21, 22, 600))   # official Fireworks_Notice_Info


def cfg():
    c = _pk.system('qol', 'fireworks', {}) or {}
    return c if c.get('enabled') else None


def _midnight(now):
    lt = time.localtime(now)
    return time.mktime((lt.tm_year, lt.tm_mon, lt.tm_mday, 0, 0, 0, 0, 0, -1))


def show(now=None):
    """Today's show: (start, duration, id), or None with fireworks off."""
    c = cfg()
    if not c:
        return None
    now = now or time.time()
    day0 = _midnight(now)
    real = day0 + int(c.get('real_hour', 21)) * 3600
    game_sec = int(c.get('game_hour', 20)) * 3600
    start = int(real)
    while int(start * 48) % 86400 != game_sec:   # first in-game hour mark at or after the real hour (30-min day)
        start += 1
        if start - real > 1800:
            start = int(real)
            break
    ids = c.get('ids') or [10006]
    fid = int(ids[int(day0 // 86400) % len(ids)])
    return start, int(c.get('seconds', 900)), fid


def info(now=None):
    """fireworksInfo for SceneDataNotice while the show is on (official: only in scene 9999)."""
    now = now or time.time()
    s = show(now)
    if not s or not (s[0] <= now < s[0] + s[1]):
        return None
    return {'fireworksId': s[2], 'fireworksDurationTime': s[1], 'fireworksStartTime': str(s[0])}


def _notice_due(now, c):
    lt = time.localtime(now)
    secs = lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec + 1   # official: one second before the mark
    for a, b, every in c.get('notice_bands') or NOTICE_BANDS:
        if a * 3600 <= secs <= b * 3600 and secs % every == 0:
            return True
    return False


def _in_plaza(sess):
    return sess.p and sess.p.s.get('scene_id') == SCENE


async def run(server):
    """Ticker: roll notices to everyone online, FireworksStartNotice to the plaza when the show starts."""
    started = None
    while True:
        await asyncio.sleep(1 - (time.time() % 1) + 0.01)
        c = cfg()
        if not c:
            continue
        now = int(time.time())
        try:
            if _notice_due(now, c):
                hour = str(int(c.get('real_hour', 21)))
                note = {'status': OK, 'notice': [''], 'global_notice': [
                    {'context': {str(i): hour for i in range(6)}, 'text_type': 'RollNoticeType_Fireworks'}]}
                for o in list(server.sessions.values()):
                    if o.p:
                        o.push('GmNotice', note)
            fi = info(now)
            if fi and started != fi['fireworksStartTime']:
                started = fi['fireworksStartTime']
                log.info('[fireworks] show %s started (%s s)', fi['fireworksId'], fi['fireworksDurationTime'])
                for o in list(server.sessions.values()):
                    if _in_plaza(o):
                        o.push('FireworksStartNotice', {'status': OK, 'fireworksInfo': fi})
        except Exception:
            log.exception('[fireworks]')
