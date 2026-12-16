# Sunburst Bay playtest

![Race at Sunburst Bay](Playtest/BayBuoy.png)

## Windows build

Launch `Saved\StagedBuilds\Windows\RaceNCheat.exe` from this local Development package. Keep its Engine and RaceNCheat subfolders alongside it. This folder is ignored by Git. For the other PC, extract the entire `Saved\RaceNCheat-Win64.zip` to a new folder and run RaceNCheat.exe. The ZIP is a snapshot of this run. After rebuilding, copy the new Windows folder or make a fresh archive.

## Unreal Editor

Use Unreal Engine 5.8.4. Check that Git LFS is installed and run `git lfs pull` on a fresh checkout. From the repository root, with the editor closed, run these commands in PowerShell.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\Bay.ps1 Build
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\Bay.ps1 Play
```

The helper uses the registered 5.8 engine. Supply `-EngineRoot 'D:\EpicGames\UE_5.8'` if needed. You can also open RaceNCheat.uproject, load **/Game/Arcade/SunburstBay** and press Play. The course appears when gameplay begins. Use a single local player. VehicleBasic, Lvl_Offroad and Lvl_Timetrial are still available separately.

Choose **Start Race**. After the countdown, steer through the gates for seven laps. Drift through bends to refill nitro. Aim between the yellow arrows for jumps. A strip along the HUD shows progress around the current lap.

| Action | Keyboard or mouse | Xbox layout |
| --- | --- | --- |
| Navigate / choose | Arrows and Enter or click | D-pad and A |
| Accelerate / brake then reverse | W / S | RT / LT |
| Steer | A / D | Left stick |
| Drift while turning | Space | X |
| Nitro | Left Shift | A |
| Use item | E | B |
| Recover on the center line | R | Y |
| Pause / resume | P | Start |

Options toggles sound and steering assist for this session. In the editor, Escape can end Play, so use P to pause.

Cross the turquoise chevrons for a speed kick and 25 nitro. Watch for moving red buoys on yellow stripes. Dodge them or use a shield. The small course map shows incoming bends and where the other cars are.

Drive through a spinning box with an empty item slot. Rockets follow racers ahead. Mines and oil stay behind you. Shockwave pushes cars nearby. Shield protects against incoming hits. Nitro restores charge and gives an immediate burst. Other drivers collect and use the same items.

At the end of laps 1–6, pick one of three cards. The action stops until you select. Repeated cards increase their rank. Try **Big tank + Bull bar** for stronger boosted rams, **Big splash + Box magnet** for twin mines, or **Solar cells + Bass drop** for electrical shockwaves.

Choose **Restart** or **Main Menu** from pause or results. New races clear upgrades, items and times.

## Developer checks

Use `Tools\Bay.ps1 Test` after building to run the arcade automation tests and two races with an automatic driver. `Tools\Bay.ps1 Shots` runs the rendered demonstration and saves screenshots under Saved/Screenshots. Check Saved/Logs for details.

[Blender kit instructions](../ArtSource/README.md) cover mesh generation. With the editor closed, `Tools\Bay.ps1 Import` recreates missing base materials and the level, then refreshes generated meshes and material instances through Unreal Python. Existing gameplay assets already include these outputs. Reimporting replaces generated mesh and paint edits.

To regenerate the standalone Windows build and verify it, close Unreal Editor and the game, then run the following from the project root. The package targets Sunburst Bay only. Cooking replaces the previous generated staging output.

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\Bay.ps1 Package
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Tools\Bay.ps1 TestPackage
```

The first command runs Unreal AutomationTool. The second starts two unattended sessions of the staged game. Check Saved/Logs/WindowsBaySmoke.log and WindowsBayShots.log for their results.
