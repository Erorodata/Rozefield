"""playit.gg was removed in Build 121.

It needed a playit account and its program (playitd.exe) running beside the server, and older builds could leave
that program running in the background after the server stopped (one more copy after every stop or restart).
Players from anywhere now come in through the router's port forward (opened by UPnP, or by hand).
What is left here ends playitd.exe copies an older build left behind, so nothing keeps running unseen.
"""
import logging
import os

log = logging.getLogger('rozefield')
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = os.path.join(HERE, 'playit')
EXE = os.path.join(DIR, 'playitd.exe')


def stop():
    """Kept for older callers (restart): ends this folder's playitd.exe if one is running."""
    end_leftovers()


def end_leftovers():
    """Windows: end a playitd left running by an earlier server (only this folder's playitd.exe)."""
    if os.name != 'nt' or not os.path.exists(EXE):
        return 0
    n = 0
    try:
        import ctypes
        from ctypes import wintypes
        k32 = ctypes.WinDLL('kernel32', use_last_error=True)
        k32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
        k32.OpenProcess.restype = wintypes.HANDLE

        class PE(ctypes.Structure):
            _fields_ = [('dwSize', wintypes.DWORD), ('cntUsage', wintypes.DWORD), ('th32ProcessID', wintypes.DWORD),
                        ('th32DefaultHeapID', ctypes.c_size_t), ('th32ModuleID', wintypes.DWORD), ('cntThreads', wintypes.DWORD),
                        ('th32ParentProcessID', wintypes.DWORD), ('pcPriClassBase', ctypes.c_long), ('dwFlags', wintypes.DWORD),
                        ('szExeFile', ctypes.c_wchar * 260)]
        snap = k32.CreateToolhelp32Snapshot(2, 0)
        e = PE(); e.dwSize = ctypes.sizeof(PE)
        ok = k32.Process32FirstW(snap, ctypes.byref(e))
        want = os.path.normcase(os.path.abspath(EXE))
        while ok:
            if e.szExeFile.lower() == 'playitd.exe' and e.th32ProcessID != os.getpid():
                h = k32.OpenProcess(0x1001, False, e.th32ProcessID)   # PROCESS_TERMINATE | QUERY_LIMITED_INFORMATION
                if h:
                    buf = ctypes.create_unicode_buffer(1024); size = wintypes.DWORD(1024)
                    if k32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(size)) and os.path.normcase(buf.value) == want:
                        k32.TerminateProcess(h, 0); n += 1
                    k32.CloseHandle(h)
            ok = k32.Process32NextW(snap, ctypes.byref(e))
        k32.CloseHandle(snap)
    except Exception as e:
        log.debug('playit leftovers: %s', e)
    if n:
        log.info('playit.gg: ended %d tunnel program(s) left running by an earlier server', n)
    return n
