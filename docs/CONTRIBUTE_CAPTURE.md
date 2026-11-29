# Contribute Official Gameplay Captures (`Overfield Capture`)

Help accelerate **Rozefield** preservation before the official OverField servers close (**8 Feb 2027**)!

By contributing short gameplay captures with **`Overfield Capture.exe`**, the community can verify exact official reward tables, co-op layouts, and mechanics much faster.

---

## Privacy & Safety First

| Guarantee | How It Works |
|---|---|
| **Zero Account Risk** | 100% read-only passive sniff on TCP port `11001` (embedded WinDivert). Never edits game files, never injects DLLs, never sends packets. |
| **Automatic Redaction** | Login tokens, SDK UIDs, device IDs, client logs (`1001–1004`, `2201–2204`), personal signatures (`1513–1514`), and **all world/private chat messages** (`1933–1938`, `2012–2014`) have their bodies stripped **before writing to disk**. |
| **Zero Setup Required** | Single standalone Windows executable (~300 KB). No Wireshark, no Npcap, no Python needed. Works even if Official OverField is already open! |

---

## How to Use (3 Steps)

1. **Download `Overfield-Capture.zip`** from the [Latest GitHub Release](https://github.com/Erorodata/Rozefield/releases/latest) and extract it anywhere.
2. **Double-click `Overfield Capture.exe`** (click **Yes** on the Administrator prompt so WinDivert can passively read port `11001`), then play Official OverField as normal.
3. **Press `S` (or `Q`)** in the capture window when finished. Your privacy-redacted file is saved to:
   ```
   captures\capture_YYYYMMDD_HHMMSS.rzcap
   ```

*(Optional)* If you have Python installed, you can verify your `.rzcap` file locally before uploading:
```bash
py devtools/inspect_rzcap.py captures/capture_YYYYMMDD_HHMMSS.rzcap
```

---

## What Still Needs to Be Captured (High Priority)

| Priority | Feature | What to Do In-Game While Capturing |
|---:|---|---|
| **1** | **Co-op Games** *(Pop Balloons / Aerial Adventure)* | Play additional rounds to capture remaining balloon & platform layouts + reward payouts. |
| **2** | **Wishing Tree & Wish Stone Exchange** | Claim Wishing Tree milestones & exchange Wish Stones to capture exact official Wish Stone income/exchange payloads. |
| **3** | **Part-Time Tasks & Co-op Ticket Refill** | Complete Part-Time tasks, convert Moon Points → Wish Stones, and trigger/check daily 6-ticket refill. |
| **4** | **Field Extras** | Pick up field coins, open a Supply Box (reward payload), interact with a Campfire, and trigger Clap. |

---

## How to Submit Your Capture

1. Go to [GitHub Issues](https://github.com/Erorodata/Rozefield/issues) (or Discussions) on `Erorodata/Rozefield`.
2. Create a new post titled e.g. `Capture: Co-op Pop Balloons + Wishing Tree`.
3. Drag & drop your `.rzcap` file (zip it if GitHub asks for `.zip`) and list what activities you did during the session.

Thank you for helping preserve OverField!
