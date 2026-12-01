"""Generic optional DLC module loader for Rozefield.

Core Rozefield stays 100% free of expansion code. Any optional DLC pack placed in
`<server_dir>/dlc/<pack_id>/` with `manifest.json` (`{"enabled": true}`) and `dlc.py`
is discovered and loaded at server startup. Removing or disabling the folder leaves
base Rozefield completely untouched.
"""
import importlib.util
import json
import logging
import os
from game import paths

log = logging.getLogger('rozefield')

LOADED = {}          # pack_id -> {'manifest': dict, 'module': module}
_CHAT_HOOKS = []     # list of fn(ctx, text, pack) -> bool
_EXP_HOOKS = []      # list of fn(player) -> bool
_STARTUP = []        # log records from loading (DLCs load when handlers is imported, before logging is set up)


class _Keep(logging.Handler):
    def emit(self, record):
        _STARTUP.append(record)


def report():
    """Write the DLC loading lines to the console and log once logging is set up (rozefield_server main)."""
    while _STARTUP:
        log.handle(_STARTUP.pop(0))


def load_all(server_dir, H, pack, scene_player):
    """Discover and register all enabled DLC packs under <server_dir>/dlc/."""
    dlc_root = paths.DLC
    if not os.path.isdir(dlc_root):
        return
    keep, level = _Keep(), log.level
    if not logging.getLogger().handlers:   # logging not set up yet: keep the lines for report()
        log.addHandler(keep)
        log.setLevel(logging.INFO)
        log.propagate = False
    try:
        _load(dlc_root, H, pack, scene_player)
    finally:
        if keep in log.handlers:
            log.removeHandler(keep)
            log.setLevel(level)
            log.propagate = True


def _load(dlc_root, H, pack, scene_player):
    api = {
        'H': H,
        'pack': pack,
        'scene_player': scene_player,
        'add_chat_hook': _CHAT_HOOKS.append,
        'add_exp_hook': _EXP_HOOKS.append,
    }
    for name in sorted(os.listdir(dlc_root)):
        folder = os.path.join(dlc_root, name)
        mpath = os.path.join(folder, 'manifest.json')
        entry = os.path.join(folder, 'dlc.py')
        if not (os.path.isdir(folder) and os.path.isfile(mpath) and os.path.isfile(entry)):
            continue
        try:
            manifest = json.load(open(mpath, encoding='utf-8'))
            if not manifest.get('enabled', True):
                continue
            pid = manifest.get('id') or name
            spec = importlib.util.spec_from_file_location(f'rozefield_dlc_{pid}', entry)
            mod = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(mod)
            before = dict(H)
            if hasattr(mod, 'register'):
                mod.register(api)
            for k, fn in list(H.items()):   # a DLC handler that fails falls back to the core one (never breaks login)
                if fn is not before.get(k):
                    H[k] = _guard(pid, k, fn, before.get(k))
            LOADED[pid] = {'manifest': manifest, 'module': mod}
            log.info('DLC loaded: %s v%s (%s)', manifest.get('name', pid), manifest.get('version', '1.0'), pid)
        except Exception:
            log.exception('Failed to load DLC pack %s', name)


def _guard(pid, name, fn, core):
    def wrapped(ctx, req):
        try:
            return fn(ctx, req)
        except Exception:
            log.exception('DLC %s: handler %s failed%s', pid, name, ', using the core handler' if core else '')
            if core and getattr(ctx, 'cur', None):   # nothing sent yet: answer as base Rozefield would
                return core(ctx, req)
            raise
    wrapped.__wrapped__ = fn
    return wrapped


def dispatch_chat(ctx, text, pack):
    """Give loaded DLCs first chance to handle a chat command (returns True if consumed)."""
    for fn in _CHAT_HOOKS:
        try:
            if fn(ctx, text, pack):
                return True
        except Exception:
            log.exception('DLC chat hook error')
    return False


def run_exp_hooks(player):
    """Allow loaded DLCs to handle post-cap EXP/leveling (e.g. opt-in breakthrough)."""
    for fn in _EXP_HOOKS:
        try:
            fn(player)
        except Exception:
            log.exception('DLC exp hook error')
