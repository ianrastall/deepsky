# DeepSky v3

The root build script compiles the C17 sources in `src/` for Windows x64. The local Git tag `before-consolidation` preserves both original source trees. Generated worlds, journeys, and native build products stay outside version control.

## Play on Windows x64

Copy **DeepSky.exe** anywhere and open it. The EXE contains the rules, five bodies, artwork, and Windows icon. It reads the world directly from the executable and needs no installer or companion files.

For a permanent shortcut, keep the EXE in a stable folder such as `%LOCALAPPDATA%\Programs\DeepSky v3` and pin it to the taskbar. You can move a separate copy freely. If you move the pinned copy, update its shortcut.

**Ctrl+S** saves progress under `%LOCALAPPDATA%\DeepSky v3`. All copies of the same world use the same save on your Windows account. To continue on another PC, copy the matching save there too.

## Build

Use PowerShell 7 and Visual Studio with the Desktop development with C++ workload. Run from the project root.

```powershell
.\build-system.ps1
.\bin\deepsky.exe
```

The default quick build writes the game to `bin/DeepSky.exe` and generates the world in `build/sys-001/`. The build verifies the world, draws ten icon sizes using `tools/make_icon.c`, and embeds both as Windows resources. Only the game EXE needs to be distributed. Close instances using those paths before rebuilding, or choose separate directories for both outputs.

```powershell
.\build-system.ps1 -Scale standard -SystemId 7 -BinDir .\bin-alt -OutDir '.\build\second world'
.\bin-alt\DeepSky.exe
```

To play a world on disk, including an earlier journey, pass its folder and optional decimal system ID (default 1). Launching without arguments always uses the embedded world.

```powershell
.\bin\DeepSky.exe .\build\sys-001 1
.\bin-alt\deepsky.exe '.\build\second world' 7
```

Use `-SkipCompile` to generate external files with an existing forge executable. Rebuild without that switch to update the embedded world. Available scales are `quick`, `standard`, and `dense`. The default output directory follows the system ID.

## Exploring

On a fresh journey, DeepSky chooses a ground-floor hub on Homeworld at random. Every site with a built level has an equal chance, including the launch port. The welcome message identifies your starting site. A saved journey resumes at its recorded location. To try another start without affecting an existing save, use a separate world directory as shown above.

![Hub Landing and the survey plan with three other directions](docs/survey.png)

The game opens in **View** with the **Map** alongside it. The line art is drawn from the current location, facing, exits, and room conditions. Try turning at Hub Landing, operating a valve, or visiting a flooded room. Drawing a scene leaves the simulation's random sequence intact.

The copper buttons are actions. Teal buttons are routes and port services. A numbered marker in the picture works like the matching button. Hover over either to highlight the other. The result of your last action appears just above the buttons.

Choose a doorway and the camera takes the shortest turn toward it, then moves down the passage. When you already face the exit, the approach starts immediately. **Esc** finishes the trip early. Travel costs apply once on arrival. Flights, outdoor crossings without a doorway, and the spaceport shortcut remain immediate.

| Control | Action |
| --- | --- |
| **V**, **←** / **→** | Open View or turn a quarter turn. |
| **↑** / **↓** | Step the camera within the room. Use an exit to travel. |
| **Space** or click an unmarked area | Expand the drawing for a clear view without markers. **Esc** returns to the panels. |
| **M** | Show the survey plan. Click a green room to travel or a preview to turn. Select **SOLIS** in the location trail for orbital routes. |
| **W**, **1–4**, **5–9** and **0** | Show all exits, choose an action, or take one of the first six routes. The top row and numeric keypad with Num Lock on both work. |
| **Tab** / **Shift+Tab**, **Enter** | Highlight the next or previous choice, then confirm. This reaches every route, including those without a number. While a choice is highlighted, arrows cycle choices and **Esc** clears the highlight. |
| **1–8** or arrows in a lock | Choose a candidate. **Tab** switches between site and ledger candidates, **Enter** submits, and **Esc** closes the lock. |
| **H** then **P** | On Homeworld, preview the trip to the spaceport, then travel there. You can also click **Spaceport** and **Travel to spaceport**. |
| **H**, **F** | Check the hull and launch options or buy fuel at a port. |
| **F1–F5**, **Ctrl+D** | Focus a party member or drop at a random site. |
| **F9**, **F11**, **Ctrl +/−** | Switch theme, toggle fullscreen, or adjust interface scale. |
| **Ctrl+0** | Return to the default text size. |
| **Wheel**, **PgUp** / **PgDn** | Scroll long tables in the Record and Character pages. |
| **Ctrl+S** | Save the journey. Closing the window does not save automatically. |

See the [dark tables](docs/tables.png), [expanded observatory](docs/observatory.png), [flooded valve room](docs/flood.png), and [coast](docs/sea.png).

## Room illustration guide

All drawing data compiles into the game. The screenshots in this guide are for reference only.

| Clock gallery | Conservatory |
| --- | --- |
| ![Clockwork, weights, crystals, and a chest](docs/clock.png) | ![Glazed screen, ferns and alchemical still](docs/garden.png) |

The [numeric tables](src/ds_room_data.inc) define shape coordinates, 22 props and 24 room arrangements. The [drawing routines](src/ds_room_art.inc) handle repeated geometry such as clock teeth and fern leaves. The [renderer](src/ds_wireframe.c) places the pieces in perspective. Doors, stairs and working mechanisms take priority over decoration.

Each row of `styles` gives the light, wall panel, principal feature, four corner objects and two rear objects. For example, `{0, 1, 1, {2, 1, 5, 10}, {0, 3}}` pairs hanging lamps and a mechanical clock with a telescope, chest, candlestand, balance, fern and crystals. Only the visible pieces are drawn. The level and room determine the arrangement, so turning or stepping does not reroll the room.

| Table field | Values |
| --- | --- |
| Light | 0 lantern, 1 globe, 2 chandelier |
| Wall panel | 0 pennant or vent, 1 glass, 2 fretwork |
| Principal feature | 0 books, 1 clock, 2 conservatory, 3 organ, 4 aquarium, 5 observatory shelves, 6 rose window, 7 orbital chart, 8 counting house |
| Prop | 0 fern, 1 chest, 2 telescope, 3 crystals, 4 still, 5 candlestand, 6 specimen, 7 urn, 8 hourglass, 9 harp, 10 balance |
| Prop (continued) | 11 birdcage, 12 gramophone, 13 diving helmet, 14 spinning wheel, 15 tide gauge, 16 shrine, 17 model ship, 18 compressor, 19 loom, 20 seed cart, 21 astrolabe |

To add a fixed object, append its drawing records using the existing `BLOCK`, `ROUND`, `STROKE` and `PANEL` examples. Use `SPOKES`, `STUDS`, `PETALS` and `GEAR` for repeating radial details. Register the shape at the end of `props` to preserve existing IDs, use its index in a style, and recompile. The origin is the center of its base. Negative Y goes upward. Colors refer to palette entries shared between themes.

## Travel and fuel

You can follow routes yourself or use the [spaceport option on the Hull page](docs/spaceport.png). It follows an open route with the fewest links and charges the sum of their travel times in one step. The trip takes no fuel. You arrive at the port and choose your flight separately.

Room kind 0 marks a hub. Fresh starts use level 0, room 0 at sites with explicit rooms. Each build checks that every Homeworld room and outdoor site has a path back to the primary hub, following the permitted direction of each passage, stair, road and crossing. It also checks for a launch that the starting vessel can afford. The game updates its route information if links change during play.

Each orbital route lists its fuel cost and duration separately. For example, Homeworld to Silt-Moon costs 12 fuel and takes 2 ticks. A failed launch consumes neither. Local travel uses no fuel.

Refuel at each body's primary hub (site 0, level 0, space 0 in the supplied system). A purchase costs one coin per unit and takes one tick. Each press buys up to 20 units, limited by available coins and tank space.

When a planet loads, DeepSky indexes its links, mechanisms, and locks by site in memory. Moving between rooms only checks records for the current site. Existing worlds and saves need no conversion for this index.

## Saves

The standalone game creates `%LOCALAPPDATA%\DeepSky v3\journey-<system>-<manifest hash>.delta` on the first save. Different worlds have independent saves. Opening a world folder explicitly uses its original `journey.delta` in that folder. The standalone game does not automatically import older journeys.

Use a separate external directory for each seed and scale. Rebuilding replaces the generated files and leaves the save in place. New saves record the system manifest hash and random generator state. If the save cannot be read or belongs to another world, startup stops to protect it. Restore the matching build or move the save aside to start fresh.

Older saves lack the manifest hash and random state. They can still load with a matching seed and system ID. Keep the original scale. Previously unscoped lock, link, and mechanism records are attributed to Homeworld because their original planet cannot be recovered.

## Tests

```powershell
.\tests\run.ps1
```

The runner builds an isolated quick world and runs the container, Datalog, VM, and world tests. It checks indexed navigation against a full scan, exercises travel and refueling, and verifies that invalid forge inputs and failed workers stop the build. Offscreen Windows tests check rendering, GDI object counts, and clicks on the view, directions, exits, and fuel controls.

The HUD tests send keyboard messages to a hidden game window, check both number rows and lock selection, and verify turns, skips, and travel costs. The standalone tests open all embedded bodies, save and resume in a disposable profile, and launch a renamed EXE in an otherwise empty folder. They check both window icons and verify that the game leaves no files beside the EXE. The runner removes its temporary outputs on exit.
