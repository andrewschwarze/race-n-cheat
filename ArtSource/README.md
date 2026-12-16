# Sunburst Bay art kit

The Blender source is [make_kit.py](Scripts/make_kit.py). All shapes and materials are generated locally. From the project root, run these PowerShell commands with Blender 5.3.1.

```powershell
$Blender = 'C:\Program Files\Blender Foundation\Blender 5.3\blender.exe'
& $Blender -b --factory-startup -t 4 --python-exit-code 1 -P ArtSource/Scripts/make_kit.py
& $Blender -b --factory-startup --python-exit-code 1 -P ArtSource/Scripts/check_kit.py
```

The first command replaces the FBX exports, the linear RGB palette and the Cycles previews. Append `-- --export-only` to skip renders or `-- --preview-only --asset=Comet` to render one model without changing the FBXs. The second command imports all 11 meshes into Blender and checks scale, origins, material names, face orientation, triangle areas and the car's forward direction.

## Using the kit

The generator models in metres. Use [ImportToys.py](../Tools/ImportToys.py) for Unreal import. These static meshes have solid material colours and no custom collision. The car has fixed wheels. Add separate collision shapes if using these meshes for physics.

| Mesh | Geometry and placement |
| --- | --- |
| [Comet](Previews/Comet.png) · [rear view](Previews/CometRear.png) | 4.38 m long. Nose points along +X and the wheels sit on Z=0. Tint the Body slot for each racer. |
| [Straight](Previews/Straight.png) · [Ramp](Previews/Ramp.png) | 29 m wide with a 10 m run. The ramp rises 2 m. Road pieces start at the deck centre facing +X. |
| [Bend](Previews/Bend.png) · [Bank](Previews/Bank.png) | 45° arc with a 75 m centreline radius. Bank reaches 13.5° at the midpoint and returns to level at either end. |
| [Gate](Previews/Gate.png) | Set the pivot on the deck. Oncoming drivers see the checkers on the −X side. |
| [Support](Previews/Support.png) | Pivot at the deck underside. The piers extend 10 m down. |
| [Barrier](Previews/Barrier.png) | 4 m along +X with its pivot at the base centre. |
| [Palm](Previews/Palm.png) · [Buoy](Previews/Buoy.png) · [Cloud](Previews/Cloud.png) | Palm is 9.45 m tall, buoy is 4.88 m tall and cloud spans 20.35 m. |
