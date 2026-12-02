# FPS Working Title

Original multiplayer FPS. Unreal Engine 5.8 (launcher install), C++ first, art authored in Blender. Solo developer.

## Design pillars

1. **Fitting-based loadouts**: suit frames with slots, constrained by two budgets (processor and power). No fixed classes.
2. **Loss-on-death economy**: a fitting is paid for in marks, the standard currency, each time the player deploys in it, and is lost when they die; vehicles are lost when destroyed.
3. **Skill progression** with gear-tier caps per match bracket, so veterans cannot stomp new players.
4. **Deployable equipment**: player-placed spawns, ammo, repair, scanners.
5. **Fitted vehicles** called in mid-match.
6. **Persistent territory war**: player corporations own districts. Standalone; there is no link to any external meta-game.
7. **Chain of command**: squad, platoon and company leaders, each with abilities powered by map infrastructure. Every ability has exactly one structure type. Enemies shoot a structure to zero integrity to disable it, which takes the ability offline until the owning team repairs it to full; structures are never permanently destroyed. In an attack/defend match (`EFPSTeamRole`) some abilities and their structures belong to one side only (`UFPSCommandAbilityDef::RequiredRole`); in the symmetric modes both teams have every ability.

Match sizes: 16v16, 32v32 and 64v64. The command hierarchy is data-driven (`FFPSCommandStructure`) and must work at all three. Never hard-code squad or platoon counts. Only 64v64 has a company leader (the commander, `FFPSCommandStructure::bHasCompanyLeader`); at 16v16 and 32v32 there is no commander and the company-tier abilities are not available to anyone.

Each size has its own mode (`FFPSMatchModes::ForTeamSize`): 16v16 is team deathmatch, 32v32 king of the hill, 64v64 domination. Attack/defend still exists but belongs to no size; it is only played with `?Mode=AttackDefend`.

The game takes mechanics from the genre but uses its own setting, names, factions and art. Do not copy another game's IP.

## Layout

- `Source/FPSCore/`: the single game module. Class prefix `FPS`. The module name is deliberately neutral so the game can be renamed.
  - `Command/`: hierarchy shape, team roster (pure data keyed by player id), command ability definitions
  - `Infrastructure/`: map structures and the world subsystem that tracks them
  - `Fitting/`: frame and module definitions, fitting validation, the gear catalogue (`UFPSCatalog`, stable ids for every frame and module) and the local profile save (`UFPSProfileSave`: saved fittings, the offline wallet, the back-end account)
  - `Clan/`: what a clan may be called and how members are shown (`FFPSClanRules`, pure), and the badge a match replicates (`FFPSClanBadge`). The clans themselves are on the back end
  - `Backend/`: the game's side of the back end: `UFPSBackendSubsystem` (per game instance; HTTP), the structs its JSON is read into and the pure JSON helpers (`FFPSBackendJson`)
  - `Economy/`: the rules of the standard currency, marks (`FFPSEconomy`, pure: rewards, the starting balance, what a balance can afford). The currency is named in one place, `FFPSEconomy::GetCurrencyName`
  - `Combat/`: shield/armour vitals (pure data), health component, weapon component (server-side firing, limited reserve ammo), recoil (`FFPSRecoilProfile`, `FFPSRecoilState`, pure), equipment component, grenades (`UFPSGrenadeComponent`, `AFPSGrenade`, and the pure `FFPSGrenadeRules`), and the projectiles: ballistics maths (`FFPSBallistics`, pure), bullets (`UFPSProjectileSubsystem`), shells and bombs (`AFPSShell`), explosions (`AFPSExplosion`)
  - `Deployable/`: player-placed equipment (spawn beacon, ammo kit, repair kit, scanner)
  - `Player/`: character, what a soldier looks like (`FFPSCharacterLook`), the body's animation (`UFPSBodyAnimInstance`), movement component (`UFPSCharacterMovementComponent`: client-predicted sprint, crouch-slide, stamina and aim-down-sights (right mouse; the aim key travels in the move flags like sprint, and `fps.ForceAim 1` holds the sights up for unattended runs); stamina rules are pure data in `FFPSStamina`), player controller (input actions and key bindings built in code), canvas placeholder HUD
  - `Game/`: game mode (teams, deploy requests, reserves, gear-tier cap), game state, team state, player state, factions (`UFPSBuiltInFactions`), pure match rules shared by server and UI (`FFPSTeamBalance`, `FFPSSpawnRules`, `FFPSMatchModes` and `FFPSCaptureState` for the match modes and control points, and `FFPSCalloutRules` for callouts), the front-end game mode and travel URLs
  - `UI/`: Slate menus, no assets. `UFPSMenuSubsystem` (per local player) shows one required screen plus a stack of overlays; `FPSMenuFlow::GetRequiredScreen` decides the required screen from replicated state. The screens are private `SFPS*` widgets styled by `FPSMenuStyle`. `AFPSFittingPreview` is the soldier the fitting editor and deploy screen show (`SFPSFittingPreview`)
  - `Private/Tests/`: automation tests, all under the `FPS.` prefix
- Blender sources belong outside `Content/` (e.g. `Art/`); export FBX/glTF into `Content/`. `Art/StyleGuide.md` is the art direction and asset conventions.
- Weapon models are optional: `UFPSWeaponDef::Mesh` is a soft reference to a skeletal mesh whose root is the grip, with the barrel along +X and a `Muzzle` bone. `AFPSCharacter` shows it on the camera for the owner (`ViewWeaponMesh`) and on the body for everyone else (`WorldWeaponMesh`). A weapon with no mesh still works. The first-person arms are the faction's (`UFPSFactionDef::ArmsMesh`); they attach to the gun's root and play the weapon's fixed hold pose (`UFPSWeaponDef::ArmsHoldPose`). See Characters.

The game runs with no content assets: the starter fitting (`Fitting/FPSStarterFitting.h`) and the default command ability roster (`UFPSBuiltInAbilities`) are defined in code, the infrastructure body and HUD are placeholders, and a soldier whose body content is missing is drawn as a placeholder cylinder. Tracers, shells and explosions use the content in `/Game/Effects` and are simply not drawn without it. Command abilities are carried out by `AFPSCommandEffect` actors spawned by the team state; cooldowns are per leader. In every mode a side loses by running out of reserves (one per death), which is all there is to team deathmatch. `AFPSObjective` actors are the control points: domination scores one point a second per point owned, king of the hill uses only the most central objective and scores while its owner stands on it unopposed, and the first team to the score limit wins (`AFPSTeamState::GetScore`, `AFPSGameState::GetScoreLimit`). In attack/defend the attackers win by capturing every objective. `?Mode=TDM|KOTH|Domination|AttackDefend` overrides the mode for the size. Vacant platoon and (at 64v64) company posts fill automatically from the leaders below (`FFPSTeamRoster::FillVacantPosts`). Team spawns are `PlayerStart` actors tagged `Team0`, `Team1`, and so on. A character that falls below the map's KillZ (into the sea) dies like any other death.

## Characters

Every body, armour set and pair of first-person arms is skinned to one skeleton, Epic's UE5 mannequin (`/Game/Characters/Mannequins/Meshes/SK_Mannequin`, copied with its rifle and death animations from the engine's template content), so they all share its animations. That content is Epic's and is not in the repository (it is git-ignored): after cloning, run `powershell -ExecutionPolicy Bypass -File Art/Characters/copy_mannequin.ps1` to copy it from the engine install. Without it soldiers are placeholder cylinders and `FPS.Character.Look` fails. **A mesh may move a bone but never turn one**; a test checks it (`FPS.Character.Look`).

- **What a soldier wears** is `FFPSCharacterLook`: the faction gives the body (`UFPSFactionDef::BodyMesh`), and the frame's `ArmourWeight` picks one of the faction's three armour sets (`ArmourMeshes`), worn over the body and following its pose. The server sets it when the fitting is applied and it replicates; the pawn and the menu preview dress through the same function (`Dress`). All three factions wear the Cinder soldier until they have their own.
- **Third person**: the body is `ACharacter`'s mesh, hidden from its owner. There is no animation blueprint: `UFPSBodyAnimInstance` works the pose out in code from the mannequin's sequences, found by path (idle, eight-way walk and jog, fall, deaths), then bends the spine to the aim pitch and crouches by lowering the hips and re-planting the feet. The gun hangs from `hand_r`: its place in the palm comes from the weapon's hold pose, its direction from the idle pose (`FFPSCharacterLook::GetGrip`).
- **First person** is as before: the faction's arms on the gun's root, in the weapon's hold pose.
- **Fitting preview**: `AFPSFittingPreview` stands a dressed soldier far above the map on lighting channel 1 with its own lights, and a scene capture draws it into the texture `SFPSFittingPreview` shows. It draws only while a screen is showing it; drag to turn it.
- **Content** is built from scripts, like the effects. `Art/Characters/Cinder/build_cinder.py` builds the blockout body, the armour, the arms and the rifle hold pose in Blender on the mannequin's reference pose (`Art/Characters/mannequin_ref_pose.json`; shared code in `character_kit.py`); the gloves are the modelled gauntlet in the rifle's `.blend`. `Art/Characters/import_characters.py` then makes the materials and imports everything into `/Game/Characters/<Faction>`, checking each mesh bone for bone against the mannequin.
- **Known gaps**: the body is a blockout; the eye (`BaseEyeHeight`) is lower than the model's visor; the left hand follows Epic's rifle, not ours; sprinting and sliding reuse the jog and crouch; nothing is played for reloading, throwing or being hit.

```powershell
# Rebuild the Cinder soldier (editor closed)
& "C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" -b Art/Weapons/Cinder/Rifle/Cinder_Rifle.blend -P Art/Characters/Cinder/build_cinder.py
& "$ue\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$proj" -ExecCmds="py C:/Dev/FPS_WorkingTitle/Art/Characters/import_characters.py" -unattended -nullrhi -nosplash -nosound -stdout
```

## Projectiles and explosions

Nothing is hitscan. A projectile is where and how fast it started (`FFPSBallistics`); its position at any time follows from that, so server and clients fly the same path without replicating movement. There is no drag.

- **Bullets** are not actors. `UFPSProjectileSubsystem` moves each along its path once a frame and traces the distance covered. The server's bullets do the damage; each client is told of the shot (`UFPSWeaponComponent::MulticastShotFired`) and flies a harmless copy to draw the tracer and impact flash. Speed and drop are per weapon (`UFPSWeaponDef::MuzzleVelocity`, `BulletGravityScale`). The flight starts at the shooter's eye; the tracer is drawn leaving the muzzle and merges onto the true path.
- **Recoil** is per gun: every weapon definition has its own `FFPSRecoilProfile` (`UFPSWeaponDef::Recoil`: climb and its limit, sideways drift, weave, scatter, recovery), and a test fails if two guns share one. Each shot adds a kick to an offset that settles back by itself (`FFPSRecoilState`, worked out from the time of the last shot, so nothing ticks). The offset is part of the character's view (`AFPSCharacter::GetViewRotation`), so it moves the camera, the gun and the server's next bullet together, and the player fights it by pulling the other way. The server's state is the real one; it sends each kick to the owner (`UFPSWeaponComponent::ClientShotKicked`), whose copy only draws it.
- **Shells and bombs** are `AFPSShell` actors (`AFPSMortarShell`, `AFPSArtilleryShell`, `AFPSBomb`), launched by the fire missions (`AFPSFireMission` and subclasses). Mortar and artillery shells are fired by the structure that powers the ability, in a high arc at a fixed elevation, so they arrive later the further the target is from it, burst on anything in the way, and stop coming if that structure is knocked out mid-mission. Air-strike bombs are released at an aircraft's height and speed along the leader's facing; the aircraft is not shown yet.
- **Grenades** (hold G): the grenade slot of a fitting holds a `UFPSGrenadeDef` (count, fuse, explosion, `FFPSGrenadeFlight`); every starter carries the free frag (`Grenade.Frag`). Pressing the key primes one and starts its fuse (cooking), and the HUD shows the fuse and the arc a throw would take; letting go throws it with the fuse that is left. Held to the end it goes off in the hand, and a holder who dies drops it where they fell, still counting down (`AFPSCharacter::Die`). The gun cannot be fired with a grenade in the hand. It is server-side like the weapon (`AFPSCharacter::ServerSetGrenadeHeld`, `UFPSGrenadeComponent`). In the air it is an `AFPSGrenade`, which bounces (`FFPSGrenadeRules::Bounce`) and explodes on its fuse, not on contact. The server replicates the start of each leg between bounces; clients fly the leg and work the bounces out themselves, taking the server's leg when it arrives. The throw the HUD draws and the one the server makes come from the same pure functions. Ammo kits do not restock grenades.
- **Explosions**: everything that explodes goes through `AFPSExplosion::Detonate` (server: radial damage with linear falloff, then a replicated actor each client animates). The look is scaled spheres animated in code (fireball, shock wave, sparks, smoke, flash, camera shake), standing in for a particle system.
- **Content**: `Art/Effects/Ordnance/build_ordnance.py` models the shells and bomb in Blender and exports FBX; `Art/Effects/build_effects.py` then makes the effect materials (`M_Effect_Glow`, `M_Effect_Smoke`) and imports the models into `/Game/Effects`. Both rebuild from nothing. The code finds these assets by path (`FFPSEffectAssets`, `AFPSShell::Mesh`).
- **Impact marks and muzzle flash**: a bullet that hits anything but a pawn leaves a mark (a dark scorch with a pale chip) for a few seconds, drawn by `UFPSProjectileSubsystem` like the tracers but at a fixed size in the world, so playtests can see where shots land. Each shot shows a flash on the muzzle of the gun mesh and kicks the first-person gun back (`AFPSCharacter::NotifyShotFired`).
- **Aiming** zooms the view but not the gun: the first-person gun is squeezed towards the line of sight by the zoom (`AFPSCharacter::TickAim`; `fps.AimGunShrink 0` turns that off to compare). The HUD draws a red dot at the centre of the screen while aimed.
- **Dev console commands** (server or standalone, not in shipping builds): `fps.Explode [Radius] [Distance]`, `fps.FireMission <Mortar|Artillery|AirStrike> [Distance]` (no rank, structure or cooldown checks), `fps.ForceFire <0|1>`, `fps.ForceGrenade <0|1>` (1 primes and cooks a grenade, 0 throws it), `fps.Look <Pitch> [Turn]` to point the view, `fps.Dummy [Distance] [Frame id] [Crouch] [Turn]` to stand a soldier in front of the player, `fps.Menu <Screen>` to open a menu screen, and `fps.After <Seconds> <Command>` to script an unattended run from `-ExecCmds` (`shot` in such a run saves a screenshot with the HUD to `Saved/Screenshots`; `shot showui` includes the menus).

```powershell
# Rebuild the effects content (editor closed)
& "C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" -b -P Art/Effects/Ordnance/build_ordnance.py
& "$ue\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$proj" -ExecCmds="py C:/Dev/FPS_WorkingTitle/Art/Effects/build_effects.py" -unattended -nullrhi -nosplash -nosound -stdout
```

## Maps

Hosting from the menu picks the map by size (`FFPSTravel::GetMatchMap`): 16v16 plays `/Game/Maps/Shipyard`; the other sizes still use the test map, `/Game/Maps/TestRange`.

- **Shipyard** (16v16) is an island shipyard, 220 m by 150 m, mirrored west/east. Three lanes: the container quay across the dry-dock gate (north), the dry dock itself, over the ship's deck or under its hull (middle), and the fabrication hall (south). It is a grey-box blockout generated from code: `Art/Levels/Shipyard/shipyard_layout.py` is the layout as pure data, `build_shipyard.py` rebuilds the whole level from it inside the editor, and `render_plan.py` draws a top-down plan (needs Pillow). **Edit the layout and rebuild; anything changed by hand in the level is lost on the next build.** Its materials are instances of `/Game/Environment/Blockout/M_Blockout`, made by the same script.

```powershell
# Rebuild the Shipyard level (editor closed). The script quits the editor itself.
& "$ue\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$proj" -ExecCmds="py C:/Dev/FPS_WorkingTitle/Art/Levels/Shipyard/build_shipyard.py" -unattended -nullrhi -nosplash -nosound -stdout
```

## Player flow

Main menu, then host or join, faction select, deploy screen, play; dying returns to the deploy screen. Escape or F10 opens the pause menu (use F10 in PIE, where Escape stops the session).

- **Front end**: the game boots into `/Engine/Maps/Entry` with `?game=Menu` (`AFPSMenuGameMode`), set in `Config/DefaultEngine.ini`; there is no menu map asset. Host and Join travel with `TRAVEL_Absolute`. Launching straight into a map (PIE, or a map on the command line) skips the front end.
- **Factions are match sides**: each team is given a `UFPSFactionDef`, and choosing a faction chooses the team. The server refuses a join that would leave that side more than `MaxTeamImbalance` ahead. Changing faction while alive counts as a death and has a cooldown.
- **Deploying**: nothing spawns until the player asks (`AFPSGameMode::RequestDeploy`), choosing base, their squad's rally point, or a spawn beacon owned by them or a squad mate. `?AutoDeploy=1` (or `bAutoDeploy` on the game mode) restores automatic team assignment and timed respawns with no menus, for quick or headless runs.
- **Fittings**: the three starters plus fittings built in the editor screen and saved to the local profile. The client sends catalogue ids (`FFPSFittingSpec`); the server resolves and validates them itself.
- **Marks**: the starter gear is free; every other frame and module has a `Price`, and a fitting costs the sum (`UFPSFittingLibrary::GetFittingPrice`). The server charges it as the player deploys (`AFPSPlayerState::PayForDeploy`, from `AFPSGameMode::FinishRestartPlayer`); a player who cannot pay is put back on their starter, and the picker greys the fitting out by the same rule (`FFPSEconomy::CanAfford`). Kills, captures and finishing a match pay marks, and a player alive at the end is refunded the fitting they are wearing. The balance replicates to its owner only. With a back end the balance is held there (see Back end); with none it is saved in the local profile and reported to the server on joining (`AFPSPlayerController::ServerReportWallet`), which takes it on trust. All the numbers are placeholders.
- **Clans** are kept on the back end and need it: with none configured the Clan button is greyed. From the main menu's Clan screen a player joins by invite code (free) or founds one for the back end's `ClanFoundingPrice` (50,000 marks, not refunded). A clan has one founder, who sees the invite code, can replace it (the old one stops working) and can remove members; if the founder leaves, the clan passes to its longest-standing member, or ends with its last. Names and tags are unique. In a match, auto-assign sends a player to the side their clan mates are on when the balance rule allows it (`FFPSTeamBalance::PickAutoWithCompanions`), and a player joining a team goes into a squad with clan mates if one has room (`FFPSTeamRoster::AddPlayer`). There are no officer ranks and no ranked matches yet.
- Menu clients ask through Server RPCs on `AFPSPlayerController`; anything a screen greys out must be decided by the same pure rule the server enforces.
- **Callouts** (middle mouse): a tap on a place shows it to the caller's squad; a tap at or just beside a visible enemy soldier or deployable marks it for the whole team, and the mark follows it for a few seconds. Holding the key opens a wheel (drawn by the HUD; the mouse moves its cursor instead of the view, release to choose, centre to cancel) with every type in `EFPSCalloutType`: here, enemy, attack, defend, need ammo, need repairs. The two requests go on the caller. Adding a type means the enum, `FFPSCalloutWheel::GetOptions`, a name and a colour (`AFPSHUD::GetCalloutColour`). In code this is a "callout", because "ping" is already the gunfire blip (`UFPSPingSubsystem`) and "marks" is the currency. The rules are pure (`FFPSCalloutRules`, `FFPSCalloutWheel`, `FFPSCalloutBoard` in `Game/FPSCallouts.h`). The client picks the target, the server checks range and line of sight (`AFPSPlayerController::ServerCallOut`) and sends the callout only to the players meant to see it (`ClientReceiveCallout`), so it never reaches the other side.
- **Command abilities** (hold Q): nothing about them is on the HUD until a leader holds the key, which opens a wheel of their abilities at once, each with its state (ready, cooldown, structure offline). Release over one to use it where the player is looking; centre cancels. A player with no abilities gets no wheel. Both wheels share their geometry (`FFPSWheel` in `Game/FPSWheel.h`, pure) and their backing (`AFPSHUD::DrawWheelBase`); only one is open at a time.

## Back end

`Backend/` is a separate ASP.NET Core (.NET 10) service with a SQLite database: accounts, wallets (marks) and clans. `FPSBackend/` is the service (`Program.cs` is every endpoint, `Contracts.cs` the JSON and the options, `ClanRules.cs` the naming rules, which must agree with `FFPSClanRules`); `FPSBackend.Tests/` starts it in memory.

- **Off by default.** With no back end configured the game plays as before: the wallet is the local profile's, taken on trust (`ServerReportWallet`), and there are no clans. Tests, PIE and headless runs need no service. Turn it on with `-Backend=<url>`, or `BaseUrl` under `[FPSBackend]` in the game ini.
- **Accounts** are device accounts: the game makes one on first run and keeps its id and secret in the profile (`UFPSProfileSave::Backend`), per back-end URL. Whoever has the profile has the account; there is no recovery until accounts are tied to a store login. The back end stores only hashes of secrets, session tokens and tickets.
- **Joining a match**: the client gets a single-use ticket (`POST /v1/tickets`) and hands it to the match server (`AFPSPlayerController::ServerPresentTicket`), which redeems it with the server key and so learns the player's account, balance and clan from the back end, not from the player. A server with a back end ignores `ServerReportWallet`. A player with no valid ticket plays on the free starters with nothing.
- **Marks in a match** are tracked on the player state as before; the game mode reports what each player has earned and spent since the last report (`AFPSGameMode::ReportWallets`: every `WalletReportInterval` seconds, on leaving, at the end of the match). Each report has an id and is applied once however often it is sent.
- **The server key** (`Backend:ServerKey` there; `-BackendServerKey=`, the `FPS_BACKEND_SERVER_KEY` environment variable, or `ServerKey` in a local unversioned ini here) is what lets a match server redeem tickets and change balances. Never check one in or ship one. A listen server is run by a player, so whoever hosts with the key can pay out anything: this is only sound once matches run on dedicated servers, and until then the key is for development.
- The founding price, starting balance and clan size limit are the back end's (`appsettings.json`); the game is told the price, it does not know it.
- `EnsureCreated` makes the database on first run; there are no migrations yet, so a schema change means deleting `fpsbackend.db` (and the accounts in it).

```powershell
# Run it (http://127.0.0.1:5080, server key "dev-server-key" in Development) and its tests
dotnet run --project Backend/FPSBackend
dotnet test Backend

# The game against it
& "$ue\Engine\Binaries\Win64\UnrealEditor.exe" "$proj" -game -Backend=http://127.0.0.1:5080 -BackendServerKey=dev-server-key
```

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
- `-ExecCmds` separates commands with commas, and a `Quit` there is ignored during start-up (the `Automation` command handles its own `; Quit`). A Python script run that way must end with `unreal.SystemLibrary.quit_editor()`. `-RenderOffscreen` crashes the editor on this machine.
- Engine headers emit deprecation warnings (C4996) during builds; they are not from project code.
- The module builds as unity files, so two `.cpp` files can clash over names in their anonymous namespaces, or a local can shadow another file's (C4459). Which files share a unity file changes when files are added.
- A test that ticks its own world must increment `GFrameCounter` after each `World->Tick`, or actors and timers tick only once (see `FPSProjectileTests.cpp`).
