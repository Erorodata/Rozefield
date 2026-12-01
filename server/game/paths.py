"""Where this server keeps its files.

One server folder can run more than one server instance (for example a second server with different rules for a
different game build). Start an instance with `--instance <name>`; it keeps its own folders next to the default ones:

    save_<name>/   accounts, chat, photos, settings     (default instance: save/)
    patch_<name>/  the client resource patch it serves  (default: patch/)
    dlc_<name>/    optional DLC packs it loads          (default: dlc/)
    (--patch-dir and --dlc-dir point those two somewhere else, e.g. outside the server folder; --packs-dir adds a
     folder of content packs loaded after packs/, for this instance only)
    logs_<name>/   its daily logs                       (default: logs/)

Everything else (game code, game tables, packs) is shared, so every fix reaches every instance.
An instance can take each player's save from the default instance the first time they log in (copy_on_first_login).
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


_FLAGS = {'--instance': 'ROZEFIELD_INSTANCE', '--patch-dir': 'ROZEFIELD_PATCH_DIR', '--dlc-dir': 'ROZEFIELD_DLC_DIR',
          '--packs-dir': 'ROZEFIELD_PACKS_DIR'}


def _fix_quotes(argv):
    """Windows reads a folder written as "C:\\dir\\" (a .bat %~dp0 in quotes) as C:\\dir" plus the rest of the line in
    one argument: the backslash before the closing quote makes it a literal quote. Split it back into its arguments."""
    out = []
    for a in argv:
        if '"' in a:
            head, rest = a.split('"', 1)
            out.append(head.rstrip('\\/') or head)
            out += rest.replace('"', ' ').split()
        else:
            out.append(a)
    return out


def set_instance_from_argv(argv):
    """Read --instance / --patch-dir / --dlc-dir before the game modules import (they take their folders at import)."""
    argv = _fix_quotes(argv)
    for i, a in enumerate(argv):
        for flag, env in _FLAGS.items():
            if a == flag and i + 1 < len(argv):
                os.environ[env] = argv[i + 1]
            elif a.startswith(flag + '='):
                os.environ[env] = a.split('=', 1)[1]


sys.argv[:] = _fix_quotes(sys.argv)   # the server's own argument parser gets the repaired line too
set_instance_from_argv(sys.argv)   # before anything takes its folders
INSTANCE = re.sub(r'[^a-z0-9]', '', (os.environ.get('ROZEFIELD_INSTANCE') or '').lower())


def _named(base):
    return os.path.join(HERE, f'{base}_{INSTANCE}' if INSTANCE else base)


SAVE = _named('save')
PATCH = os.environ.get('ROZEFIELD_PATCH_DIR') or _named('patch')   # --patch-dir: keep an instance's patch elsewhere
DLC = os.environ.get('ROZEFIELD_DLC_DIR') or _named('dlc')         # --dlc-dir: load DLC packs from elsewhere
EXTRA_PACKS = os.environ.get('ROZEFIELD_PACKS_DIR') or ''           # --packs-dir: more content packs, after packs/
LOGS = _named('logs')


def missing_dirs():
    """Folders given with --patch-dir / --dlc-dir / --packs-dir that do not exist (logged at start)."""
    return [(f, os.environ[e]) for f, e in _FLAGS.items() if f != '--instance' and os.environ.get(e)
            and not os.path.isdir(os.environ[e])]
ACCOUNTS = os.path.join(SAVE, 'accounts')
MAIN_ACCOUNTS = os.path.join(HERE, 'save', 'accounts')   # the default instance's accounts (copy source)




def _instance_cfg():
    import json
    try:
        return json.load(open(os.path.join(SAVE, 'instance.json'), encoding='utf-8'))
    except (OSError, ValueError):
        return {}


def copy_on_first_login():
    """Second instances take each player's save from the default instance once (save_<name>/instance.json
    {"copy_on_first_login": false} turns it off)."""
    return bool(INSTANCE) and _instance_cfg().get('copy_on_first_login', True)


def seed_account(uid):
    """First login on this instance: copy the player's account (save, registry entry, password) from the default
    instance, once. Afterwards the two are separate. Returns the player id copied, or None."""
    import json
    import shutil
    if not uid or not copy_on_first_login():
        return None
    def load(p, default):
        try:
            return json.load(open(p, encoding='utf-8'))
        except (OSError, ValueError):
            return default
    reg_p = os.path.join(ACCOUNTS, '_registry.json')
    reg = load(reg_p, {'next_player_id': 9000001, 'by_uid': {}})
    if str(uid) in reg.get('by_uid', {}) or str(uid) in reg.get('seeded', []):
        return None
    main = load(os.path.join(MAIN_ACCOUNTS, '_registry.json'), {})
    pid = (main.get('by_uid') or {}).get(str(uid))
    src = os.path.join(MAIN_ACCOUNTS, f'{pid}.json') if pid else ''
    if not pid or not os.path.exists(src):
        return None
    os.makedirs(ACCOUNTS, exist_ok=True)
    dst = os.path.join(ACCOUNTS, f'{pid}.json')
    if os.path.exists(dst):   # never over another account (instance-made ids use their own range, see player.py)
        log_ = __import__('logging').getLogger('rozefield')
        log_.warning('[instance %s] account %s not copied: that id is already used here', INSTANCE, pid)
        return None
    shutil.copy2(src, dst)
    reg.setdefault('by_uid', {})[str(uid)] = pid
    reg.setdefault('seeded', []).append(str(uid))
    json.dump(reg, open(reg_p, 'w', encoding='utf-8'))
    pw_p = os.path.join(ACCOUNTS, '_passwords.json')
    pw = load(pw_p, {})
    mpw = load(os.path.join(MAIN_ACCOUNTS, '_passwords.json'), {})
    if str(uid) in mpw and str(uid) not in pw:
        pw[str(uid)] = mpw[str(uid)]
        json.dump(pw, open(pw_p, 'w', encoding='utf-8'))
    import logging
    logging.getLogger('rozefield').info('[instance %s] account %s copied from the main server (first login)', INSTANCE, pid)
    return pid
