# RaceNCheat Development Guide

Use this guide when changing this repository. Keep changes focused, preserve working behavior, and explain any editor-only work that remains.

## Verified project baseline

- The project is `RaceNCheat.uproject`; its `EngineAssociation` is `5.8`. The available engine at `D:\EpicGames\UE_5.8` reports Unreal Engine **5.8.4**, changelist **58902052**. Use 5.8.4 on both development computers where available; the `.uproject` association alone does not pin a patch version.
- The single runtime module is `RaceNCheat` (`Source/RaceNCheat/RaceNCheat.Build.cs`). Game and editor targets are `RaceNCheat` and `RaceNCheatEditor`; both use Build Settings V7 and Unreal 5.8 include order.
- The module depends on Core, CoreUObject, Engine, InputCore, Enhanced Input, Chaos Vehicles, PhysicsCore, UMG, and Slate. `RaceNCheat.uproject` enables ChaosVehiclesPlugin, ModelingToolsEditorMode (Editor only), and GameInputWindows (Win64, not Server).
- Existing source is organized under `Source/RaceNCheat/`: shared vehicle pawn, player controller, game mode, UI, and wheel classes; `SportsCar/` and `OffroadCar/` vehicle and wheel subclasses; `Variant_OffRoad/`; and `Variant_TimeTrial/` with track gates, game mode, controller, and UI. The shared `ARaceNCheatPawn` derives from `AWheeledVehiclePawn` and uses Chaos vehicle movement and Enhanced Input. The Time Trial gate tracks a next-marker link; its game mode finds a tagged finish gate and assigns player starts. These are template foundations, not a general race, trap, weapon, upgrade, or AI system.
- `Content/` contains `Vehicles/`, `VehicleTemplate/`, `Variant_OffRoad/`, `Variant_TimeTrial/`, and Unreal-generated external actor/object folders. `Config/` contains the project defaults. `DefaultEngine.ini` selects a VehicleTemplate map and Blueprint game mode.
- `.gitignore` excludes Unreal-generated `Binaries/`, `DerivedDataCache/`, `Intermediate/`, and `Saved/` plus local IDE files. `.gitattributes` sends `.uasset` and `.umap` through Git LFS.

## C++ and Unreal reflection

- Follow surrounding Unreal style: tabs, braces on their own lines, `PascalCase` for types and functions, `A` for actor classes, `U` for UObject classes, `F` for structs, `E` for enums, `I` for interfaces, and `b` prefixes for booleans. Name module-owned reflected classes with the `RaceNCheat` prefix where it fits existing naming.
- Put reflected declarations in headers. Use `UCLASS`, `USTRUCT`, `UENUM`, `UPROPERTY`, and `UFUNCTION` only for types or members that need Unreal reflection, serialization, GC tracking, Blueprint access, or editor exposure. Use meaningful `Category` metadata and restrict Blueprint/editor access to the intended audience.
- Include the matching `.generated.h` as the last include in each reflected header, and keep `GENERATED_BODY()` inside reflected types. Do not hand-edit generated headers or files in `Intermediate/`. Keep reflected declarations within Unreal Header Tool-supported syntax and types; forward-declare UObject classes where possible and include complete definitions in `.cpp` files when practical.
- Use `UPROPERTY`-tracked `TObjectPtr` (or an appropriate reflected container) for UObject references that must remain visible to garbage collection. Use `TWeakObjectPtr` for non-owning references that may expire. Avoid untracked owning raw UObject pointers.
- Make API intent explicit: use `BlueprintReadOnly`/`BlueprintReadWrite`, `BlueprintCallable`, `BlueprintImplementableEvent`, or `BlueprintNativeEvent` only when Blueprint integration requires it. Keep implementation details private or protected by default.

## Architecture and content workflow

- Prefer C++ for reusable gameplay rules and systems; use Blueprint subclasses, Data Assets, and components for tuning, presentation, asset references, and designer-facing composition. Expose tunable values with validated metadata rather than hard-coding per-car or per-item balance.
- Extend the existing Chaos Vehicles and Enhanced Input foundations where they fit. Prefer Unreal's GameMode/GameState, components, interfaces, timers, Gameplay Tags, Data Assets, AI, and asset systems as appropriate before introducing a custom framework. Avoid an architectural rewrite without a concrete need.
- Keep vehicle handling modular and data-driven: separate reusable driving behavior from per-vehicle tuning and visuals, and build on existing pawn and vehicle subclasses. Keep race flow and progress separate from presentation; preserve the existing Time Trial behavior when extending race management.
- Design traps and power-ups as reusable gameplay actors/components with data-driven definitions and clear activation, collision, lifetime, and cleanup behavior. Model upgrade choices as data definitions with stable identity and tunable selection rules; apply effects through composable modifiers rather than a growing hard-coded choice switch. These are design guidance, not existing project classes.
- Keep single-player behavior straightforward while avoiding unnecessary coupling between race rules, vehicle control, and UI. If adding features that could later run in multiplayer, keep state changes and effects explicit and server-authoritative-ready; do not add networking infrastructure until requested.
- Never modify `.uasset` or `.umap` bytes with text-editing or code-generation operations. Make asset and level changes in Unreal Editor. In the change summary, list affected assets and describe any editor steps a teammate must repeat or verify on the other computer.

## Build and verification

The following editor-target command uses the verified local engine and project paths in this workspace. On the second computer, adjust `$EngineRoot` to that machine's Unreal 5.8.4 installation.

```powershell
$EngineRoot = 'D:\EpicGames\UE_5.8'
$ProjectFile = (Resolve-Path '.\RaceNCheat.uproject').Path
& "$EngineRoot\Engine\Build\BatchFiles\Build.bat" RaceNCheatEditor Win64 Development "-Project=$ProjectFile" -WaitMutex
```

Run this build after C++ changes; it compiles the editor target and runs Unreal Header Tool as needed. For a packaged/game target, substitute `RaceNCheat` for `RaceNCheatEditor`. Open `RaceNCheat.uproject` in UE 5.8.4 to check Blueprint and map behavior after reflected API or asset changes. No automated test command is established by the inspected repository; add or run focused automation when a feature has appropriate coverage. Do not claim a build, test, or editor check passed unless it was actually run.

## Git and two-computer workflow

- Before editing, check `git status` and preserve unrelated user changes. Use focused branches/commits and pull the latest shared work before starting on the other computer; do not have both machines edit the same binary asset concurrently.
- Respect `.gitignore`; do not add generated `Binaries/`, `DerivedDataCache/`, `Intermediate/`, `Saved/`, local IDE state, or generated project files. Keep source, config, and intentional project assets under version control.
- Keep `.gitattributes` LFS rules for `.uasset` and `.umap`. Confirm Git LFS is configured on both computers before changing binary assets, and use Unreal Editor to save those assets.
- Do not commit or push unless explicitly requested.

## Completion summary

At the end of a task, briefly report: what changed, build/tests performed (and not performed), any Unreal Editor steps needed, and any important limitations or follow-up work.
