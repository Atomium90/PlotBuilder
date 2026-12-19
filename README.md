# PlotBuilder

Sandbox built with Unreal Engine 5.8. Individual capstone project (9 weeks, MSc Video Game Development, Gaming Campus).

The player runs a small demolition company: take a contract at the hub, go to an isolated generated house, and tear it down with tools while a structural portance graph (Valheim-style) decides what falls and when. A plot of land can also be bought to build a home with a modular piece kit (House Builder-style), where every placed piece carries its weight through the same graph. Four tools (explosive charge, sledgehammer, crowbar, jackhammer) damage pieces, and a piece's damage feeds back into the graph.

This README is the entry point: what is playable, the controls, how to run it. The full technical documentation is in [`Docs/TECHNICAL.md`](Docs/TECHNICAL.md).

## What is playable

| Map | What it is |
|---|---|
| `Lvl_Title` | Where the game starts: a generated house turns behind Continue, New game, Settings, Credits and Quit. A different house each visit |
| `Lvl_Hub` | The warehouse: the PC terminal (the board of contracts, the tools and the parcel to buy, and the career milestones; a new game offers one initiation contract first, and nothing is for sale until it is done), the truck to a mission, the way into the home (it opens once the player owns a parcel) |
| `Lvl_Mission` | A seeded lot with a generated house built from the contract taken at the PC (total, partial or renovation, with its conditions). The tools are the only way to act on it. Leaving by the truck ends the job: the client's report decides the payout, shown at the hub as a debrief |
| `Lvl_Home` | The player's own plot: Build Mode and paint, kept between visits |
| `Lvl_DemoTest` | A test map with everything on: the tools, the portance cascade, Build Mode |

## Interface mockups

The validated screens of the interface (PC terminal, debrief, HUD, notebook, shop, bag, focus card, then the pause menu and the settings page) are in a [gallery](Docs/UI/README.md), with an [interactive version](https://atomium90.github.io/PlotBuilder/Docs/UI/ui-mockups.html) of the whole design canvas. The pause menu and the Controls page are built; the Video, Audio and Game pages are drawn and come next.

## Controls

| Action | Input |
|---|---|
| Move / Look / Jump | ZQSD / Mouse / Space |
| Interact | E |
| Use the equipped tool | Left Click (primary), Right Click (secondary) |
| Switch tool | Left / Right arrow |
| Build Mode on or off | Tab |
| Place | F |
| Rotate the ghost (Build Mode) | A / E |
| Change the build level / the roof step | Numpad + and - / O and P |
| Select in the hotbar | Mouse Wheel |
| Shop / Bag | B / I |
| Mission notebook (in a mission) | N |
| Controls reminder | H (open at the start of a map unless the Game setting says otherwise, then a small chip in the top right corner) |
| Pause menu (Resume, Mission notebook in a mission, Settings, Back to the warehouse from the home, Credits, Quit) | Esc |

Esc freezes the game at the hub, in a mission and at the home. In Settings, Controls, a slider sets the mouse sensitivity and a switch inverts the vertical look, and every action of the Move, Tools, Menus and Build mode groups can be given two keys (click a key, press the new one; a key already in use asks to swap, `Del` empties a slot, a line or the whole page can be reset). The table above lists the defaults, and the labels of the screens follow a remapped key. A search box over the list finds an action by its name, its group or its keys. The settings are kept between sessions.

Settings has three more sections. Video sets the field of view, V-Sync, the frame-rate cap, the window mode and the resolution; nothing changes until Apply, and a new resolution or window mode asks "Keep these display settings?" and goes back by itself after 12 seconds. Audio sets the master and the effects volume and whether the game goes silent in the background. Game sets whether the controls card opens at the start of a map, and holds Start a new game, which erases the money, tools, parcel and house after two confirmations (the settings and keys stay). Credits lists what comes from elsewhere. Console commands help: `pb.Pause` opens the menu where Esc would stop the editor's play session, `pb.Controls` prints every line with its keys, `pb.Settings` prints and changes the video, audio and game settings, and `pb.NewGame` does what Start a new game does (see [`TECHNICAL.md`](Docs/TECHNICAL.md), "Debugging tools"). The resolution and the window mode only change in a game launched with `-game` or in a packaged build, not in the editor's play window.

In the shop, the plus and minus of a row fill the cart (Shift moves ten at a time) and Confirm buys it all or nothing. In the bag, a left click picks up or places a stack and a right click places a single item.

Where the tool belt is locked (the hub), Left and Right Click are the older Grab and Push bindings instead (kept for now, to be removed). What a map allows (building, demolition, the belt itself) is set per map.

## Setup

- Unreal Engine 5.8
- Git LFS required before cloning (`git lfs install`): `.uasset`/`.umap` files are tracked via LFS
- Open `PlotBuilder.uproject`, generate project files if needed, build
- Open `Content/Maps/Lvl_Title` to play the whole game from the title, or `Content/Maps/Lvl_Hub` to play the loop (hub, mission, hub), `Lvl_Home` for construction, or `Lvl_DemoTest` for the demolition tools and the portance cascade, and press Play

## Repository layout

| Path | Content |
|---|---|
| `Source/PlotBuilder/` | C++ by area: `Player`, `Interaction` (inventory, shop cart, tool belt, Build Mode, paint brush), `Buildables` (pieces and sockets), `Environment` (the plot, the structural graph, zones, the mission ground), `Destruction` (durability, tools, rules, fragments), `Generation` (the house generator), `Contracts` (the offers, the mission director, the contract binding and the report), `Flow` (where the player is in the loop), `Hub`, `Home`, `Progress` (the saved progress and the tool shop), `Props`, `UI` (widget base classes, the style, the messages), `Debug` (the `pb.*` console commands) |
| `Content/Buildable/` | Piece Blueprints, greybox meshes, fracture collections, ghost materials |
| `Content/Generation/` | House archetypes and plans, the roof kit, the furnishing table |
| `Content/Destruction/` | The tool Blueprints and their data |
| `Content/Maps/` | The four levels above |
| `Content/UI/` | The widget Blueprints, the style Data Asset `DA_UIStyle`, fonts and icons |
| `Content/Input/` | Enhanced Input actions and mapping contexts |
| `Content/Environment/` | The plot, the dressing of the hub and the missions, textures |
| `Content/Props/` | Physics props, and the tool meshes under `Props/Tools` |
| `Content/Audio/` | Impact, explosion and jackhammer sounds |
| `Content/Debug/` | Debug Blueprints, including `BP_SocketDebugger` |
| `Docs/` | `GDD.md` (the design), `TECHNICAL.md` (the technical documentation), `PROFILING.md` (the measurements), `UI/` (the interface mockups) |

## Technical overview

`APlayerCharacter` carries a handful of single-responsibility components rather than one large Blueprint: `UInteractionComponent` detects and relays to whatever implements the generic `IInteractable` interface, `UPhysicsManipulationComponent` is the Hands tool (grab and throw on physics bodies), `UHotbarComponent` is a stacking grid inventory that also handles the shop purchase (through the cart in `UShopCartComponent`), acquisition and instant placement for `APhysicsProp`, and `UBuildModeComponent` layers a dedicated preview/snap/confirm flow on top of it for `ABuildablePiece` - either the flush-snap path or a grid-based one (`EBuildAnchor`), depending on the piece. A `APlot` bounds the buildable area and owns `UStructuralSupportComponent`, the portance graph that every placed piece registers into: pieces declare sockets in their Blueprint (not on their mesh), stability propagates from the foundations' anchors and is reduced by a piece's own damage (`c(h)`), and a piece with no stable chain joins a staggered collapse queue instead of vanishing outright. `UToolbeltComponent` and its four demolition tools deal damage through the generic `IDamageable` interface, resolved per hit by each piece's own `UDurabilityComponent` against the tool x material matrix in `DA_DemolitionRules` - tools and the portance graph never reference each other directly. A destroyed piece breaks into one of the authored Chaos Geometry Collections of its mesh when it has any, and into generic shards otherwise.

Around that core, `AHouseGenerator` builds a validated, seeded house through the same placement function Build Mode uses, `AMissionDirector` sets up a mission level and binds the contract to the house, `UContractEvaluator` turns what happened into the client's report and the payout (plain arithmetic, tested without a level), and the hub, the home and the saved progress (`UProgressSubsystem`) tie the levels together. The interface is UMG with its logic in C++ (a base class per widget, one `UUIStyle` Data Asset for the look).

See [`Docs/TECHNICAL.md`](Docs/TECHNICAL.md) for the full technical documentation: every class's role, how each system works, the physics, building, demolition and portance models, generation, missions, the interface, the Chaos setup, the debugging tools, and the key technical choices made.

## Credits

Furniture props, the mission and hub environment kits and the impact sounds: Kenney (kenney.nl, CC0). Storage shed and shelves: Quaternius (CC0). Ground textures: ambientCG (CC0). Explosion and jackhammer sounds: isolated from the Sonniss GDC Game Audio Bundle 2026 (sonniss.com). Fonts: Barlow and Barlow Condensed (SIL Open Font License). Demolition tool placeholder meshes, caution props and interface icons: self-generated. Character mannequins and the first-person template content: Epic Games' Unreal Engine templates.

Full attribution and licenses: [`CREDITS.md`](CREDITS.md). Where each asset is used in the project: [`ASSETS.md`](ASSETS.md).
