# Notes for AI sessions working on Rozefield

Read `docs/RULES.md` and `docs/data_management.md` before any change. In short: Rozefield must match the official game. The game itself means the actual game files (`server/data/*.json`, text tables, protocol, client dump): they decide every value. Official captures are supporting material: they confirm game-file rules (write the match count) and never override them. A capture may fill a value only when the game files hold nothing, marked as capture-supported. No guessed values; guides only point where to look; unknown values stay unknown and go to `docs/NOT_BUILT.md`.

Also read `docs/data_management.md` (mandatory data-standardization audit comparing the build against `H:\Backup\Table of Infomations` for IDs, rewards, stat formulas, and table diffs), `docs/FIX_DIRECTIONS.md` (design notes), `docs/HIKARI_SPLINE_ROADS.md` (Hikari Engine spline road, intersection texture-merge, railing clearance, and floor-alignment architecture), and keep `docs/CHANGELOG.md`, `docs/TEST_ISSUES.md`, `docs/NOT_BUILT.md`, and `docs/data_management.md` updated with every change.

## Repository & GitHub Attribution Policy (MANDATORY)
- **No AI or agent attribution is allowed anywhere in the repository or GitHub.**
- Never credit Claude, Gemini, Antigravity, or any AI tool/agent in commit messages, `Co-Authored-By:` trailers, pull requests, issue comments, release notes, code comments, or documentation (`.md` files).
- All commits, docs, and public history must read strictly as normal human project development to protect the game from AI backlash.
