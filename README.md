# DeepSky v3

The root build script compiles the C17 sources in `src/` for Windows x64. The local Git tag `before-consolidation` preserves both original source trees. Generated worlds, journeys, and native build products stay outside version control.

## Play on Windows x64

Download **DeepSky.exe** from [the latest release](https://github.com/ianrastall/deepsky/releases/latest), copy it anywhere, and open it. The EXE contains the rules, four generated systems with five bodies apiece, the room geometry, and the Windows icon.

The game opens your most recently saved journey. On a fresh profile it can start in **Solis**, **Ember**, **Tidemark**, or **Far Reach**. Press **F8** or open **Records → Worlds** to choose a system directly. Each system has its own journey. Switching systems saves the open journey before loading the next one.

For a permanent shortcut, keep the EXE in a stable folder such as `%LOCALAPPDATA%\Programs\DeepSky v3` and pin it to the taskbar. You can move a separate copy freely. If you move the pinned copy, update its shortcut.

**Ctrl+S** saves progress under `%LOCALAPPDATA%\DeepSky v3`. All copies of the same world use the same save on your Windows account. To continue on another PC, copy the matching save there too.

The book faces are embedded. Bookinsanity sets the prose, Mr Eaves sets page headings, Nodesto sets the masthead, and Scaly Sans sets labels and table entries. Cinzel Bold sets the table headings. [Font credits and licenses](third_party/homebrew-fonts/NOTICE.md) are included with the source and embedded in the EXE.

## Build

Use PowerShell 7 and Visual Studio with the Desktop development with C++ workload. Run from the project root.

```powershell
.\build-system.ps1
.\bin\deepsky.exe
```

The default quick build writes the game to `bin/DeepSky.exe` and generates Solis in `build/sys-001/`. The build verifies the primary system and three additional systems, then embeds them and the generated icon as Windows resources. The extra systems are in separate `extra-*` folders under the primary output directory. Only the game EXE needs to be distributed. Close instances using those paths before rebuilding, or choose separate directories for both outputs.

```powershell
.\build-system.ps1 -Scale standard -SystemId 7 -BinDir .\bin-alt -OutDir '.\build\second world'
.\bin-alt\DeepSky.exe
```

To play a world on disk, including an earlier journey, pass its folder and optional decimal system ID (default 1). Pass `--world` and an ID to open an embedded system directly.

```powershell
.\bin\DeepSky.exe .\build\sys-001 1
.\bin\DeepSky.exe --world 3
.\bin-alt\deepsky.exe '.\build\second world' 7
```

Use `-SkipCompile` to generate external files with an existing forge executable. Rebuild without that switch to update the embedded world. Available scales are `quick`, `standard`, and `dense`. The default output directory follows the system ID.

## Exploring

On a fresh launch, every pre-generated hub room in the four systems has an equal chance. That includes every body and both floors. Opening a world directly with **F8**, `--world`, or a world folder uses the hubs in that system. A saved journey resumes at its recorded location. To try another start without affecting an existing save, use a separate world directory as shown above.

![A surveyed dungeon floor with four hub exits, loops and a one-way shortcut](docs/survey.png)

The game opens in **Explore → View**. Three smaller drawings show the same room to your left, behind you, and to your right. Click a drawing, click a point on the compass, or press **← / →** to turn in place. The compass needle follows the camera as it turns. **Space** enlarges the forward view and keeps the routes at the bottom. Clues, mechanisms, gates, and dispatch leads appear above the room when present. Selecting one opens its notes.

Door trim matches the compass, with one inlay for north, two for east, three for south and four for west. Geometry changes with the location, room type, exits and room conditions. Drawing the scene leaves the simulation's random sequence intact.

**Dispatch [J]** follows a local story. Explore two rooms to learn the seal and thread of a hidden dispatch. Match both clues to a locker to recover the original and read the contact's enclosed note, then take it back to the hub. Publishing it earns coin and supplies and halves encounter risk on that floor. Selling the only copy pays four times the coin and leaves the floor's risk as it was. The notice above the book records story beats and the results of other actions.

You choose the party's goals and routes. All five companions act independently of the character sheet you're reading. They choose who acts and how, weighing skills, attributes, strain, injuries and available techniques. At mystery sites they record evidence as they visit rooms S1–S4 on L0. **Solve mystery** uses that evidence to deduce a unique answer. If a clue is missing, the party explains what it still needs.

The copper buttons set goals. Teal buttons choose routes and port services. A numbered marker in the picture works like the matching button. Hover over a route or select it with **Tab** to highlight its passage on the current floor.

Each hub has four two-way doors on its own floor. Keys **5**, **6**, **7** and **8** lead east, south, west and north respectively. Stairs, roads and flights are additional routes. Each built site has two floors of 10, 13 or 16 rooms depending on world scale.

**Atlas → Map** has six scales. **System** charts orbital distances, routes, and launch costs. **Planet** groups countries by stratum on the party's current body. Click a country, a region, or a site to inspect it at the next scale. **Region** plots sites and roads at their stored coordinates. **Site** shows local roads and crossings. **Dungeon** is a north-up floor plan with doorway marks, room dimensions, and the party's position and heading. Teal marks the last hallway crossed, arrows mark one-way passages, and short dashed leads show unexplored exits. The atlas is read-only. Travel happens in **Travel → Routes** or through room-view doorway markers.

Routes into non-hub rooms show the chance of meeting creatures. The encounter sheet shows the party and creatures side by side. The party resolves each exchange once, then plays attacks, treatment, and counterattacks in order, with HP and Focus updating as each action lands. Companions with Field Triage automatically treat badly wounded, downed, or poisoned allies when they have Focus.

By default the party tries to retreat to an open, known room when a companion is down or critically hurt, or when defeat looks likely. If the exit is blocked, they keep fighting. Change the combat policy under **Records → Settings** or with **F10**. **Recover** lets the party treat injuries or rest with supplies after the encounter.

New companions begin at level 0 with zero XP. They become seasoned at 25 XP, unlocking level 1 techniques and trained skill checks. Sable begins with cantrips. Novice healers can still give First Aid, and Field Triage unlocks at level 1. Each level increases maximum HP by 4 and maximum Focus by 2.

Combat XP comes from the encounter's reward pool. Each companion earns their percentage of the pool, rounded to the nearest XP, based on damage dealt, actual treatment and damage prevented while guarding. The solver earns XP for settling a mystery. The companions who lead the way into a new room or record new evidence earn a little XP for those discoveries.

Use the top horizontal tabs to choose a chapter, the left vertical tabs to choose a section, and the horizontal tabs inside that section to change its view. **Act → Goals** holds party actions. **Travel → Routes** holds destinations. The companion selector is in **Expedition → Characters**. Each section gets the full working area below the masthead.

Choose a doorway and the camera takes the shortest turn toward it, then moves down the passage. When you already face the exit, the approach starts immediately. **Esc** finishes the trip early. Travel costs apply once on arrival. Flights, outdoor crossings without a doorway, and the spaceport shortcut remain immediate.

| Control | Action |
| --- | --- |
| **V**, **←** / **→** | Open View or turn a quarter turn. |
| **Shift+←** / **Shift+→** | Sidestep one square inside the room while keeping the same facing. |
| **↑** / **↓** | Move one square forward or back, including through an open hallway ahead. While in a hallway, **Esc** returns to the room you left. Stairs, roads and flights use the route controls. |
| **Space** or click an unmarked area | Expand the drawing for a clear view without markers. **Esc** returns to the panels. |
| **M** | Open the party's dungeon map. Choose **System** in the map's horizontal tabs for orbital routes. |
| **F6** / **F7** | Return to the last section on the Action or Archive side. |
| **Ctrl+←/→**, **Ctrl+↑/↓**, **[** / **]** | Cycle chapters, sections in the current chapter, or views in the current section. |
| **W**, **1–4**, **5–9** and **0** | Show all exits, choose an action, or take one of the first six routes. The top row and numeric keypad with Num Lock on both work. |
| **Tab** / **Shift+Tab**, **Enter** | Highlight the next or previous choice, then confirm. This reaches every route, including those without a number. While a choice is highlighted, arrows cycle choices and **Esc** clears the highlight. |
| **E** | Inspect creatures and room conditions. |
| **H** then **P** | On Homeworld, preview the trip to the spaceport, then travel there. You can also click **Spaceport** and **Travel to spaceport**. |
| **H**, **F** | Open the Spaceport tab or request fuel at a port. Ship status is under **Expedition** on the right. |
| **F1–F5**, **Ctrl+D** | View a companion's sheet or request a random drop. |
| **Enter** / **Esc** in a prompt | Confirm or cancel a flight, fuel purchase or random drop. |
| **F8** | Open the world list. |
| **F9**, **F11**, **Ctrl +/−** | Switch theme, toggle fullscreen, or adjust interface scale. |
| **Ctrl+0** | Return to the default text size. |
| **Wheel**, **PgUp** / **PgDn** | Scroll long tables in the Record and Character pages. |
| **Ctrl+S** | Save the journey. Closing the window does not save automatically. |

See the [dark tables](docs/tables.png), [expanded observatory](docs/observatory.png), [flooded valve room](docs/flood.png), and [coast](docs/sea.png).

## Room illustration guide

All drawing data compiles into the game. The 3D renderer uses raylib's rlgl and raymath modules. Their source and license are in [third_party/raylib](third_party/raylib). The renderer caches the current room's geometry and uses simpler geometry for the small map previews. Outdoor scenes and Windows systems without an OpenGL context use the illustration renderer. The screenshots below show that illustration style.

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

You can follow routes yourself or use [Travel → Spaceport](docs/spaceport.png). It follows an open route with the fewest links and charges the sum of their travel times in one step. The trip takes no fuel. You arrive at the port and choose your flight separately.

Room kind 0 marks a hub. Fresh starts sample those rooms directly from the generated tables. Each build checks that every Homeworld room and outdoor site has a path back to the primary hub, following the permitted direction of each passage, stair, road and crossing. It also checks for a launch that the starting vessel can afford. The game updates its route information if links change during play.

Each orbital route lists its fuel cost and duration separately. For example, Homeworld to Silt-Moon costs 12 fuel and takes 2 ticks. A failed launch consumes neither. Local travel uses no fuel.

Refuel at each body's primary hub (site 0, level 0, space 0 in the supplied system). A purchase costs one coin per unit and takes one tick. Each confirmed purchase buys up to 20 units, limited by available coins and tank space.

The [floor plans](src/ds_routes.c) store room positions as numbers. The verifier and game use the same level seed to place the packed passages, connect all four sides of the hub and add shortcuts. The original room and passage IDs stay intact. When a planet loads, DeepSky indexes its links, mechanisms and locks by site in memory. Moving between rooms only checks records for the current site.

## Saves

The standalone game creates `%LOCALAPPDATA%\DeepSky v3\journey-<system>-<manifest hash>.delta` on the first save. Different worlds have independent saves. Opening a world folder explicitly uses its original `journey.delta` in that folder. The standalone game does not automatically import older journeys.

Use a separate external directory for each seed and scale. Rebuilding replaces the generated files and leaves the save in place. New saves record the system manifest hash and random generator state. If the save cannot be read or belongs to another world, startup stops to protect it. Restore the matching build or move the save aside to start fresh.

New saves remember surveyed rooms and the current encounter. Journeys saved before map history was introduced begin their survey at the resumed room. Older saves without a manifest hash and random state can still load with a matching seed and system ID. Keep the original scale. Previously unscoped lock, link, and mechanism records are attributed to Homeworld because their original planet cannot be recovered.

## Tests

```powershell
.\tests\run.ps1
```

The runner builds an isolated quick world and runs the container, Datalog, VM, and world tests. It checks indexed navigation against a full scan, exercises travel and refueling, and verifies that invalid forge inputs and failed workers stop the build. Offscreen Windows tests check rendering, GDI object counts, and clicks on the view, directions, exits, and fuel controls.

The HUD tests send keyboard messages to a hidden game window, check number keys and confirmation prompts, and verify turns, skips, map inspection and travel costs. World tests check all floor templates, hub exits, one-way passages, routes to space, party decisions, deductions, encounters and saved surveys. The standalone tests open all embedded bodies, save and resume in a disposable profile, and launch a renamed EXE in an otherwise empty folder. They check both window icons and verify that the game leaves no files beside the EXE. The runner removes its temporary outputs on exit.
