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

Press **W** for all exits, **1–8** for quick actions, **F1–F5** to focus a party member, **Ctrl+D** for a random drop, and **Ctrl+S** to save. Closing the window does not save automatically.

## Saves

Each world directory holds one `journey.delta`. Use a separate directory for each seed and scale. Rebuilding replaces the generated files and leaves the save in place. New saves record the system manifest hash and random generator state. If the save cannot be read or belongs to another world, startup stops to protect it. Restore the matching build or move the save aside to start fresh.

Older saves lack the manifest hash and random state. They can still load with a matching seed and system ID. Keep the original scale. Previously unscoped lock, link, and mechanism records are attributed to Homeworld because their original planet cannot be recovered.

## Tests

```powershell
.\tests\run.ps1
```

The runner builds an isolated quick world in a temporary directory, runs the container, Datalog, VM, and world tests, and checks that invalid forge inputs and failed workers stop the build. It removes its temporary outputs on exit.
