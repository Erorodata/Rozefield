#!/bin/sh
# Builds "Overfield Patcher.exe" (Windows x64) with zig (pip install ziglang). Run from anywhere.
# The login window and the Rozefield link are taken from server/sdk_stub/PCSDKUI.exe and server/link_relay/winhttp.dll
# and built into the exe, so rebuild after either changes.
set -e
cd "$(dirname "$0")"
PY=${PY:-python3}
$PY -m ziglang cc -target x86_64-windows-gnu -O2 -s -municode -Wl,--subsystem,windows \
    overfield_patcher.c unity_dispatch.c patcher.rc -o "Overfield Patcher.exe" \
    -lcomctl32 -lshell32 -lole32 -lws2_32 -ladvapi32 -luser32 -lgdi32
# the data.unity3d change, tested on this machine: cc test_dispatch.c unity_dispatch.c -o test_dispatch
echo built "$(pwd)/Overfield Patcher.exe"
