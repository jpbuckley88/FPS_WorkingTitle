# FPS Working Title

Original multiplayer FPS. Unreal Engine 5.8 (launcher install), C++ first, art authored in Blender. Solo developer.

## Design pillars

1. **Fitting-based loadouts**: suit frames with slots, constrained by two budgets (processor and power). No fixed classes.
2. **Loss-on-death economy**: each death consumes a copy of the fitting; vehicles are lost when destroyed.
3. **Skill progression** with gear-tier caps per match bracket, so veterans cannot stomp new players.
4. **Deployable equipment**: player-placed spawns, ammo, repair, scanners.
5. **Fitted vehicles** called in mid-match.
6. **Persistent territory war**: player corporations own districts. Standalone; there is no link to any external meta-game.
7. **Chain of command**: squad, platoon and company leaders, each with abilities powered by map infrastructure. Every ability has exactly one structure type. Enemies shoot a structure to zero integrity to disable it, which takes the ability offline until the owning team repairs it to full; structures are never permanently destroyed. Matches are attack/defend (`EFPSTeamRole`), and some abilities and their structures belong to one side only (`UFPSCommandAbilityDef::RequiredRole`).

Match sizes: 16v16, 32v32 and 64v64. The command hierarchy is data-driven (`FFPSCommandStructure`) and must work at all three. Never hard-code squad or platoon counts.

The game takes mechanics from the genre but uses its own setting, names, factions and art. Do not copy another game's IP.

## Layout

- `Source/FPSCore/`: the single game module. Class prefix `FPS`. The module name is deliberately neutral so the game can be renamed.
  - `Command/`: hierarchy shape, team roster (pure data keyed by player id), command ability definitions
  - `Infrastructure/`: map structures and the world subsystem that tracks them
  - `Fitting/`: frame and module definitions, fitting validation
  - `Combat/`: shield/armour vitals (pure data), health component, weapon component (server-side hitscan, limited reserve ammo), equipment component
  - `Deployable/`: player-placed equipment (spawn beacon, ammo kit, repair kit, scanner)
  - `Player/`: character, player controller (input actions and key bindings built in code), canvas placeholder HUD
  - `Game/`: game mode (teams, respawn, reserves, gear-tier cap), game state, team state, player state
  - `Private/Tests/`: automation tests, all under the `FPS.` prefix
- Blender sources belong outside `Content/` (e.g. `Art/`); export FBX/glTF into `Content/`.

The game runs with no content assets: the starter fitting (`Fitting/FPSStarterFitting.h`) and the default command ability roster (`UFPSBuiltInAbilities`) are defined in code, and the pawn body, infrastructure body, tracers, explosions and HUD are placeholders. Command abilities are carried out by `AFPSCommandEffect` actors spawned by the team state; cooldowns are per leader. Attackers win by capturing every `AFPSObjective` on the map; either side loses by running out of reserves. Vacant platoon and company posts fill automatically from the leaders below (`FFPSTeamRoster::FillVacantPosts`). Two stand-ins exist until there are proper screens: the L key cycles the three free starter fittings for the next spawn (instead of a loadout screen), and players respawn at their squad's rally point, else their own spawn beacon, else a squad mate's, else base (instead of spawn selection). The test map is `/Game/Maps/TestRange`. Team spawns are `PlayerStart` actors tagged `Team0`, `Team1`, and so on.

## Build and test

The editor must be closed (or Live Coding disabled) to build the editor target from the command line.

```powershell
$ue = "C:\Program Files\Epic Games\UE_5.8"
$proj = "C:\Dev\FPS_WorkingTitle\FPS_WorkingTitle.uproject"

# Editor build
& "$ue\Engine\Build\BatchFiles\Build.bat" FPS_WorkingTitleEditor Win64 Development -project="$proj" -waitmutex

# Game build (works while the editor is open)
& "$ue\Engine\Build\BatchFiles\Build.bat" FPS_WorkingTitle Win64 Development -project="$proj" -waitmutex

# Tests; results are in Saved\Logs\FPS_WorkingTitle.log
& "$ue\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$proj" -ExecCmds="Automation RunTests FPS.; Quit" -unattended -nullrhi -nosplash -nosound -stdout
```

## Unreal MCP

Uses Epic's built-in experimental `ModelContextProtocol` plugin (no third-party server). It is enabled in the `.uproject` for editor targets with a handful of toolset plugins, auto-starts via `Config/DefaultEditorPerProjectUserSettings.ini`, and listens on `http://127.0.0.1:8000/mcp` while the editor has this project open. `.mcp.json` registers it as `unreal-mcp`. It exposes three meta-tools (`list_toolsets`, `describe_toolset`, `call_tool`); discover the real tools through those. More toolsets live in `Engine/Plugins/Experimental/Toolsets`.

## Known constraints

- **Fab plugin is disabled in the `.uproject`.** The installed Fab plugin (0.0.22) added a `FabToolset` module that the engine's precompiled build rules do not know, which fails every C++ build with a `RulesError`. Re-enable it only after an engine update fixes the mismatch.
- **Dedicated servers need a source build of the engine.** The launcher install cannot build a Server target. 64v64 will need one.
- Engine headers emit deprecation warnings (C4996) during builds; they are not from project code.
