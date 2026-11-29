# Contribute Official Gameplay Captures (`Overfield Capture v1.2`)

Help accelerate **Rozefield** preservation before the official OverField servers close (**8 Feb 2027**)!

By contributing short gameplay captures with **`Overfield.Capture.exe`** (standalone `172 KB` native Windows GUI — zero extra files), the community can verify exact official reward tables, Hidden Chests, and mechanics much faster.

---

## Privacy & Safety First

| Guarantee | How It Works |
|---|---|
| **Zero Account Risk** | 100% read-only passive sniff on TCP port `11001` (embedded WinDivert, 32 MB kernel queue). Never edits game files, never injects DLLs, never sends packets. |
| **Automatic Redaction** | Login tokens, SDK UIDs, device IDs, client logs (`1001–1004`, `2201–2204`), personal signatures (`1513–1514`), reports & account-bind (`2170–2171`, `2263–2264`), and **all world/private chat messages** (`1933–1934`, `1936`, `1938`, `2012–2014`) have their bodies stripped **before writing to disk**. |
| **Lossless & Lightweight** | Exact `[2B hl][PacketHead][body]` wire framing + `SEGMAX=32` TCP reassembly + live `TCP INTEGRITY` gap counter. Produces ~1–2 MB per 15 min (~30× smaller than raw `.pcapng`). Works even if Official OverField is already open! |

---

## How to Use (3 Clicks)

1. **Download `Overfield.Capture.exe`** directly from the [Latest GitHub Release (`capture-v1.2`)](https://github.com/Erorodata/Rozefield/releases/latest) — standalone single `.exe`, no extraction needed.
2. **Double-click `Overfield.Capture.exe`** (click **Yes** on the Administrator prompt), click **`Start Capture`**, and play Official OverField as normal.
3. Click **`Stop & Save`** when finished:
   - Click **`Open Captures Folder`** to find `captures\capture_YYYYMMDD_HHMMSS.rzcap`.
   - Click **`Upload on GitHub`** to open [GitHub Issues](https://github.com/Erorodata/Rozefield/issues) and drag & drop your `.rzcap` file (zip it if GitHub asks for `.zip`) with a short note of what you played!

---

## Inspecting, Tracing & Diffing Captures (`inspect_rzcap.py`)

```bash
# 1. Summary, C2S/S2C counts, privacy audit & brand-new opcodes
py devtools/inspect_rzcap.py captures/capture_YYYYMMDD_HHMMSS.rzcap

# 2. Transaction tree: pairs each C2S Req with its S2C Rsp + Notices within 500ms
py devtools/inspect_rzcap.py captures/capture_YYYYMMDD_HHMMSS.rzcap --tx [FILTER]

# 3. Auto-harvest dungeon starts, rewards, instruments, campfires & unseen opcodes
py devtools/inspect_rzcap.py captures/capture_YYYYMMDD_HHMMSS.rzcap --harvest [out.json]

# 4. Field-by-field Official vs Local Rozefield transaction diff
py devtools/inspect_rzcap.py --diff official.rzcap local.rzcap [FILTER]
```

---

## What Still Needs to Be Captured (High Priority)

| Priority | Feature | What to Do In-Game While Capturing |
|---:|---|---|
| **1** | **Wishing Tree Node Unlock** (`BlessTreeUnlockReq`) | Spend Wish Stones to unlock any node on the Wishing Tree. |
| **2** | **Hidden Chests** *(Exact per-chest IDs)* | Open any uncaptured Field or Aberrant Field Hidden Chests (Garden, Behaim, Cake, Snowdome, Hot Pot). |
| **3** | **Rare Rewards** | Claim Treasure Illustration rewards, Ability Badge boxes/full-page rewards, or Gacha 5★ maxed SSR duplicates. |

Thank you for helping preserve OverField!
