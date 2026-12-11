# fBOT - Geometry Dash macro bot (Geode)

Pause menu -> **fBOT** button (left side) -> Record / Save / Load / Playback.

## How it works
1. **Record**: restarts the level in practice mode at the recording speed (default 0.5x, change it in the mod settings). Beat the level. Checkpoints are tracked: when you die and respawn, the macro rewinds with you, so the final macro is one clean run.
2. When you finish the level the macro is stored. Open the pause menu -> fBOT -> **Playback** and the bot beats the level for you (runs in practice mode, so nothing is submitted).
3. **Save** writes the macro to `<Geode save dir>/fbot.fbot/macros/*.fbot` and shows you the exact path.
4. **Load** shows every saved macro in a list; click one, then press Playback.

Macros are deterministic frame-by-frame, so they work best at the same game version / TPS they were recorded at.

## Building
You need the Geode SDK + CLI (https://docs.geode-sdk.org/getting-started/).

```
geode sdk install        # once
geode build              # inside this folder
```
The `.geode` file lands in `build/`; drop it into `Geometry Dash/geode/mods/`.

### No local toolchain? Use GitHub Actions
1. Create a new GitHub repo and push this folder to it.
2. Open the **Actions** tab -> *Build fBOT* -> the finished run has a **Build Output** artifact containing `fbot.fbot.geode`.

## Notes
- Targets GD 2.2091 / Geode 6.x (`mod.json`). If you're on a newer GD version, update the `gd` and `geode` versions there. Newer game versions may change a few function signatures (e.g. `processCommands`), which would need small edits in `src/main.cpp`.
