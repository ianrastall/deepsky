# DeepSky v3

The root build script compiles the C17 sources in `src/` for Windows x64. The local Git tag `before-consolidation` preserves both original source trees. Generated worlds, journeys, and native build products stay outside version control.

## Build and play

Use PowerShell 7 and Visual Studio with the Desktop development with C++ workload. Run from the project root.

```powershell
.\build-system.ps1
.\bin\deepsky.exe
```

The default quick build writes executables to `bin/` and a five-body system to `build/sys-001/`. Close instances using those paths before rebuilding, or choose separate directories for both outputs.

```powershell
.\build-system.ps1 -Scale standard -SystemId 7 -BinDir .\bin-alt -OutDir '.\build\second world'
.\bin-alt\deepsky.exe '.\build\second world' 7
```

Use `-SkipCompile` to reuse an existing forge executable. Available scales are `quick`, `standard`, and `dense`. The default output directory follows the system ID. The HUD accepts a world directory and optional decimal system ID, which defaults to 1.

## Exploring

![Hub Landing and the survey plan with three other directions](docs/survey.png)

The game opens in **View** with the **Map** alongside it. The line art is drawn from the current location, facing, exits, and room conditions. Try turning at Hub Landing, operating a valve, or visiting a flooded room. Drawing a scene leaves the simulation's random sequence intact.

| Control | Action |
| --- | --- |
| **V**, **←** / **→** | Open View or turn a quarter turn. |
| **↑** / **↓** | Step the camera within the room. Use an exit to travel. |
| **Space** or click the drawing | Expand the view or return to the panels. **Esc** also returns. |
| **M** | Show the survey plan. Click a green room to travel or a preview to turn. Select **SOLIS** in the location trail for orbital routes. |
| **W**, **1–8** | Show all exits or use the numbered actions and routes. |
| **H**, **F** | Check the hull and launch options or buy fuel at a port. |
| **F1–F5**, **Ctrl+D** | Focus a party member or drop at a random site. |
| **F9**, **F11**, **Ctrl +/−** | Switch theme, toggle fullscreen, or adjust interface scale. |
| **Ctrl+S** | Save the journey. Closing the window does not save automatically. |

More views from the renderer include the [expanded observatory](docs/observatory.png), [flooded valve room](docs/flood.png), and [coast](docs/sea.png).

## Travel and fuel

Each orbital route lists its fuel cost and duration separately. For example, Homeworld to Silt-Moon costs 12 fuel and takes 2 ticks. A failed launch consumes neither. Local travel uses no fuel.

Refuel at each body's primary hub (site 0, level 0, space 0 in the supplied system). A purchase costs one coin per unit and takes one tick. Each press buys up to 20 units, limited by available coins and tank space.

When a planet loads, DeepSky indexes its links, mechanisms, and locks by site in memory. Moving between rooms only checks records for the current site. Existing worlds and saves need no conversion for this index.

## Saves

Each world directory holds one `journey.delta`. Use a separate directory for each seed and scale. Rebuilding replaces the generated files and leaves the save in place. New saves record the system manifest hash and random generator state. If the save cannot be read or belongs to another world, startup stops to protect it. Restore the matching build or move the save aside to start fresh.

Older saves lack the manifest hash and random state. They can still load with a matching seed and system ID. Keep the original scale. Previously unscoped lock, link, and mechanism records are attributed to Homeworld because their original planet cannot be recovered.

## Tests

```powershell
.\tests\run.ps1
```

The runner builds an isolated quick world and runs the container, Datalog, VM, and world tests. It checks indexed navigation against a full scan, exercises travel and refueling, and verifies that invalid forge inputs and failed workers stop the build. Offscreen Windows tests check rendering, GDI object counts, and clicks on the view, directions, exits, and fuel controls. The runner removes its temporary outputs on exit.
