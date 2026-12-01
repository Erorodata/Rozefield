# Notes for AI sessions working on Rozefield

Read `docs/RULES.md` before any change. In short: Rozefield must match the official game. The game itself means the actual game files (`server/data/*.json`, text tables, protocol, client dump): they decide every value. Official captures are supporting material: they confirm game-file rules (write the match count) and never override them. A capture may fill a value only when the game files hold nothing, marked as capture-supported. No guessed values; guides only point where to look; unknown values stay unknown and go to `docs/NOT_BUILT.md`.

Also read `docs/FIX_DIRECTIONS.md` (design notes) and keep `docs/CHANGELOG.md`, `docs/TEST_ISSUES.md` and `docs/NOT_BUILT.md` updated with every change.
