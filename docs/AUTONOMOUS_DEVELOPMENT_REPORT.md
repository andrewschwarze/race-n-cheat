# RaceNCheat · Autonomous development report

[How to play and reproduce the tests](PLAYTEST.md) · [Art kit](../ArtSource/README.md)

## Project baseline
Clean astra-autonomous-prototype at 49500b1, matching main. VehicleBasic starts the Chaos vehicle template with Blueprint pawns, Enhanced Input and UMG. The separate Time Trial controller follows linked gates for local players. No general racing AI or upgrade system. UE 5.8.4 CL 58902052 is under C:\Unreal\UE_5.8 on this PC. Blender 5.3.1 background Python and FBX operator available. Git LFS 3.7.1 configured locally. Second PC unavailable for inspection.

## Build verification
Ran `Engine\Build\BatchFiles\Build.bat RaceNCheatEditor Win64 Development -Project=<absolute RaceNCheat.uproject> -WaitMutex`. Initial sandbox run exited 1 before logging. Normal build with cache access succeeded, target up to date. MSVC 14.52 above preferred version.

The first integrated build failed on C2872, a name clash with Unreal's FFrame. Renamed the course type FRoadFrame and fixed C4305 literal conversions. Subsequent editor targets including the final Build helper succeeded. Editor and game processes exited between builds with Live Coding disabled.

The separate `RaceNCheat Win64 Development` game target compiled and linked successfully. MSVC emitted C4864 in the engine's Attribute.h. The default maps and the Arcade and BasicShapes cook directories are in project config.

`Tools\Bay.ps1 Package` ran BuildCookRun for Windows Development in 21m 56s with zero cook errors and warnings. First-time global shader compilation dominated this run. Launch `Saved\StagedBuilds\Windows\RaceNCheat.exe`. This is a local Development package, with Sunburst Bay as the entry map. The game files and ZIP are ignored build products.

All 40 runtime files in `Saved\RaceNCheat-Win64.zip` matched the staged build by SHA-256. The archive is 417,972,579 bytes. Its SHA-256 is `A99AD8C0EB55B1FDA16367589EF3444C6B21F551CC4433860530FC59BE89C6D8`. Test screenshots, local game settings and staging manifests are excluded.

## Implementation progress
Implemented and compiled a seven-lap single-player circuit with countdown, opponents, validated standings, six inter-lap drafts, pause, options, restart and results. The 2.83 km lap includes 12 gates, changing banking, two jumps, five speed pads, five moving buoy hazards and ten pickup rows. The HUD includes a minimap. Six item types, 16 weighted upgrade definitions and three combinations are active. Sound uses a procedural motor and cue mixer.

## Architecture decisions
SunburstBay is the default level. Its map prefix selects ArcadeMode. VehicleBasic and the variant maps retain their original modes. The scene is built at play time, so the editing viewport starts mostly empty. The sports Blueprint supplies possession and the back camera. ArcadeMode hides its body and deactivates Chaos motion on this course. It samples a closed, arc-length-resampled path for the road, opponents, triggers and the player. Forward motion follows the tangent. Steering controls lateral motion against cornering forces. Rails contain the racers, recovery recenters at the same progress, and simulated shoves replace rigid-body crashes. Drive variables use the `rnc.Drive.*` console prefix. Keyboard and gamepad state come from the local player controller.

The camera overrides Lumen GI and reflections for this mode. FXAA is project-wide. Scenery uses instanced meshes and the procedural road uses vertex colors. The runtime kit is included by a packaging directory setting.

## Sub-agent activity
Three sub-agents worked against ArcadeTypes.h. Drive implemented handling, opponents, collision, items and tests, and flagged a bend narrower than the road. The revised course widens it. HUD delivered screens, procedural sound, combo previews and draft tests. Art delivered the Blender kit, corrected wheel clearance and cleaned up degenerate geometry. The lead owns shared types, course, world presentation, input, race flow, upgrade pool, import and runtime verification. No file conflicts.

## Gameplay verification
Early five-lap runs finished at 238.02s and 233.87s, so the race was extended to seven laps. The first renders revealed the template body clipping through the Comet, missing material usage flags on instanced scenery and later support beams poking through banked turns. Fixed visibility, material flags and pier orientation and checked fresh screenshots.

| Check | Observed result |
| --- | --- |
| UE automation · RaceNCheat.Arcade.Drive | Passed. Throttle, boost, drift charge, jump and landing, fall reset, shielded contact, AI circuit, bend limits, seam, pads and buoys. |
| UE automation · RaceNCheat.Arcade.Items | Passed. Collecting, bonus charges, all six effects, immunity, two item combinations and cleanup. |
| UE automation · RaceNCheat.Arcade.Draft | Passed. Unique draws, stacking, limits, combo previews and effects, removal. |
| Game mode · BaySmoke | Passed. Sent Enter, W, gamepad A and P through the local controller and checked countdown, throttle, boost, pause and resume. Used the pilot for two complete races, including draft pauses, restart, options and return to menu. All four racers validated 84 gates each run. Player times were 309.55s and 318.35s with six picks each. |
| Rendered game · BayShots | Passed. Ran UnrealEditor-Cmd -game at 1280 × 720 with accelerated driver simulation. All racers finished, player in 306.25s. Inspected [menu](Playtest/BayMenu.png), [buoy](Playtest/BayBuoy.png), [jump](Playtest/BayJump.png), [draft](Playtest/BayDraft.png) and [results](Playtest/BayResults.png). |
| Time Trial regression | Loaded /Game/Variant_TimeTrial/Maps/Lvl_Timetrial with UnrealEditor-Cmd -game -nullrhi. BP_TimeTrialGameMode_C started and the process exited cleanly. No lap driven. |
| Standalone Windows · TestPackage | Passed both launches. Smoke races of 300.37s and 317.57s each recorded six drafts and 84 validated gates for every car. The rendered run finished in 310.97s. Inspected the packaged buoy and results screenshots. All three opponents finished. |

These are simulated race times. No human driving session, physical gamepad, mouse accuracy test, audio listening test or laptop FPS measurement was performed.

## Asset integration
UnrealEditor-Cmd and PythonScriptPlugin created SunburstBay, Plastic, Ribbon and Glow in /Game/Arcade via Tools/CreateBay.py. The material setter returned false even with rendering enabled. Replaced that assertion with RGB readback. FBX scale tests found a 4.37 cm car and then a 437 m car. FBX_SCALE_NONE and unscaled geometry resolved this. ImportToys.py imported 11 meshes and 15 MI_* instances and checked the 437.67 cm car length. Blender 5.3.1 round-trip checks passed and 12 preview renders were inspected across the team. Runtime references Comet, Cloud, Palm, Buoy, Gate, Support and Ramp. Straight, Bend, Bank and Barrier are kit pieces for reuse. The driving surface and rails use a continuous procedural mesh.

## Known issues
The track-relative model limits free steering and keeps cars between the rails. There is no inverted section or true off-track crash simulation. Cosmetic Comets have fixed wheels and share one shape. Effects use instanced geometry. Particles can cross the camera briefly. The initial shader and pipeline warmup produced hitches. Options are session-only. Data definitions are C++ tables. The prototype has no persistent progression, multiplayer, track editor or second circuit.

## Recommended next steps
1. Play in PIE with a mouse and physical controllers, verify audio and pause behavior, and test the ZIP on the second PC. Verify Git LFS there before working with the project assets.
2. Tune steering, corner penalties and catch-up from human lap times. The automatic player won both final trials.
3. Profile the per-frame effect instances and first-run shader cost on the GTX 1060. Add wheel animation and distance-based effects.
4. Move balance tables to designer-editable assets, then add new cars, alternate routes and a second venue.
