# Contribute Official Gameplay Captures (`Overfield Capture`)

Help accelerate **Rozefield** preservation before the official OverField servers close (**8 Feb 2027**)!

By contributing short gameplay captures with **`Overfield Capture.exe`** (lightweight `168 KB` native Windows GUI), the community can verify exact official reward tables, Hidden Chests, and mechanics much faster.

---

## Privacy & Safety First

| Guarantee | How It Works |
|---|---|
| **Zero Account Risk** | 100% read-only passive sniff on TCP port `11001` (embedded WinDivert). Never edits game files, never injects DLLs, never sends packets. |
| **Automatic Redaction** | Login tokens, SDK UIDs, device IDs, client logs (`1001–1004`, `2201–2204`), personal signatures (`1513–1514`), and **all world/private chat messages** (`1933–1938`, `2012–2014`) have their bodies stripped **before writing to disk**. |
| **Zero Setup Required** | Single standalone Windows GUI executable (`168 KB`). No Wireshark, no Npcap, no Python needed. Works even if Official OverField is already open! |

---

## How to Use (3 Clicks)

1. **Download `Overfield-Capture.zip`** from the [Latest GitHub Release](https://github.com/Erorodata/Rozefield/releases/latest) and extract it anywhere.
2. **Double-click `Overfield Capture.exe`** (click **Yes** on the Administrator prompt), then click **`Start Capture`** and play Official OverField as normal.
3. Click **`Stop & Save Capture`** when finished:
   - Click **`Open Captures Folder`** to find `captures\capture_YYYYMMDD_HHMMSS.rzcap`.
   - Click **`Upload on GitHub`** to open [GitHub Issues](https://github.com/Erorodata/Rozefield/issues) and drag & drop your `.rzcap` file (zip it if GitHub asks for `.zip`) with a short note of what you played!

*(Optional)* Verify your `.rzcap` file locally before uploading:
```bash
py devtools/inspect_rzcap.py captures/capture_YYYYMMDD_HHMMSS.rzcap
```

---

## What Still Needs to Be Captured (High Priority)

| Priority | Feature | What to Do In-Game While Capturing |
|---:|---|---|
| **1** | **Wishing Tree Node Unlock** (`BlessTreeUnlockReq`) | Spend Wish Stones to unlock any node on the Wishing Tree. |
| **2** | **Hidden Chests** *(Exact per-chest IDs)* | Open any uncaptured Field or Aberrant Field Hidden Chests (Garden, Behaim, Cake, Snowdome, Hot Pot). |
| **3** | **Rare Rewards** | Claim Treasure Illustration rewards, Ability Badge boxes/full-page rewards, or Gacha 5★ maxed SSR duplicates. |

Thank you for helping preserve OverField!
