# The nav map

**The maintainer, 7 Nov 2026:** "send an agent to research how modern AAA games do their map screens, and I want you to replicate that behavior in FLvibed.
Much of it will require ground up work, so make it so." Then, on the research's scheme against the tap / double-tap rule: "Go for research best
practices." The research's conclusions (19 sources): the modern pad map is a free cursor on the left stick, not snap (hard jumps between objects read as
jarring); triggers zoom, the right stick pans, a stick click recentres; one press to act, a hold only for what is destructive; a destination list is the
non-cursor route to every target; the touchpad is a bonus, never the only path; the map takes 68-100 % of the screen with panels floating over it.

## What it is

**The game's map, grown over the screen, under HUD 2's own page.** The game keeps the logic: objects, lanes, zones, patrols, the selection, the hit
test, waypoints, best path, the universe view with its art. FLvibed drives its zoom and centre (`core\game\navview.*` over the tested
`navview_rules.h`), grows it (`modules\hud\src\navnew.*`), presses its buttons (`navskin.*`) and draws everything round it as one page of the window kit
(`h2_dockmap.cpp`, `h2_dockfill_map.h`, its hand `h2_dockhand.h` MapStep). The pad on the map itself: `modules\controller\src\impl\padmap.*`.

- **Left panel, three tabs:** the places near (LOCATIONS, in space), KNOWN BASES (each coloured by its faction's standing with its word; sorted by name,
  faction or system; a press flies the view there, through Sirius when it lies in another system), and OBJECTIVES (ROUTE without a mission): the mission's stops,
  then the player's own waypoints, one never hiding the other.
- **It opens on OBJECTIVES** in space when there is a mission or a route, and at the briefing as the ship launches; else on the places near; in a room on the
  known bases (`h2_dockfacts.h` MapOpensOn; the maintainer, OW 2630).
- **Right panel:** the layers, only those with content; the infocard's words in their place while they are read.
- **At the click:** the selection's name, a line on it, and what can be done with it, each action on a button's plate (OW 2658).
- **Only what can be pressed now is shown.** The game alone decides when a waypoint or a route may be set or taken away; in a mission that forbids it no
  button, key or prompt offers it (OW 2653-2656). A place not found yet does not give its name away.
- **Waypoints are violet**, on the map as in space. The way to the objective or waypoint is also drawn in the world (`hud2_flight.md`, the navigation line;
  its row "navigation line" on the options page, on by default).

## The controls

| Input | Action |
|---|---|
| LS / RS / LT, RT | cursor / move the map / zoom about the cursor; LT held on at the widest: Sirius; RT there opens the system under the cursor |
| A | select; A again on the same spot = plot the route to it |
| X | a waypoint at the cursor, chained, selection or none |
| X hold | removes the waypoint it began on; begun on none: clears all |
| Y | fly the route (the map closes); in the bases' list: sort |
| B | leaves a panel; on the map: closes it |
| D-pad left / right | the list / the layers |
| D-pad up / down | walks the list, the map showing each place |
| RS click / LS click | Sirius and back / find me |
| View | closes the map; LB / RB the Neural Net's tabs |
| Touchpad | one finger drags, two zoom, the click is View (`map_touchpad`, default on); each has its stick route |
| Mouse | click selects, its popup offers the rest; right click sets a waypoint, or removes the one it points at; wheel zooms about the cursor; drag moves the map; a list row shows its place, clicked again it plots |

While the map stands the ship takes no flight key and no gun fires (`input::SetFlightLock`); the autopilot flies on under it.

## Rules
- The game's own calls do the work: selection, Set / Clear Waypoint, Clear All, Best Path.
- Every action has a button route and a list route; nothing only on the touchpad.
- **Zoom** is one value, Z from 1 (the whole system) to 8.6 (the game's sector level), exponential, eased, toward the cursor; past the widest a short detent, so a zoom
  out never overshoots into the universe. The universe itself does not scale: its mesh has no placement call and the hit test 0x492410 ignores Z there.
- **Pan** is in screen terms and clamped so that the map's edge never leaves the viewport.
- **Marks** stand on the models by the map's own camera (`navview::Project`), never by a transform sum (100 px off at Z 4).
- The sector's background is a blur far below Z 8.6: it fades in from Z 2.5 to 6.
- The legend stands by its box, whose tick is its one answer; the political layer brings it by itself, and a press closes it there too
  (`h2_dockhand.h` LegendStands).
- The legend says, in the game's words: POLITICAL MAP / FRIENDLY SPACE / NEUTRAL SPACE / HOSTILE SPACE / COLOR = YOUR REPUTATION WITH THE STRONGEST FACTION / BIGGER, BRIGHTER = MORE SHIPS / ALTERNATING = MIXED FACTIONS.
- **Pause:** the map and every Neural Net window pause single player (`nn_pause`), the mission's dialogue with it: `docs\design\neuronet.md` (Pause); the addresses:
  `docs\game\windows.md` 6. The game's own pause 0x42D6F0 is not used: it closes the window at once.

## Opening and closing
Opening and closing the map is animated and plays the game's own sound, as every change between menus, docked screens and Neural Net pages (OW 2626, 2630).

## Not verified
A real pad, a real mouse wheel, a server.

## Open ideas

The live rows of the former research backlog, shortened; the status in brackets.

- **U72** Route card: legs, distance, time, jumps; route warnings from the hazards table (partly: the ROUTE tab has the stops and their distances)
- **U73** Trade on the map: sell-here tint and best runs from seen prices (0x66DABC, unread) (open)
- **U74** Four probes that widen the overlay: background handles -1, a non-square box, hiding the 3D records, reading seen prices (open)
- **U75** FLvibed's own map instead of the game's grown one (U44 rejected it): the undecoded-zones ground is weakened by FLUF's ini route; 4,899 lines of cost stand (open, the maintainer decides)
- An own legend row, search in the list, friction on objects, danger tints, custom pins (new per-save data), prices seen only or all as an assist row (open)

## Decisions
The maintainer's standing decisions on the map (the latest word wins).

- Replicate how modern AAA games do their map screens, ground-up work where needed; follow the research's best practices
  over the tap / double-tap rule (7 Nov 2026).
- Prompts are self-explanatory and say what the press does here and now; a prompt or button shows only where it does something
  (7 Nov, 12 Nov 2026; OW 2656). FLvibed does not change when the game allows a waypoint (OW 2656).
- Side panels appear only contextually; button prompts start a flow (7 Nov 2026).
- HUD 2's map supports keyboard and mouse as well as the pad (7 Nov 2026).
- The map's own list replaces the game's boxes ("HUD 2's own list").
- It opens on the objectives, not on the known bases (OW 2630); what it offers at a click stands on plates (OW 2658).
- A paused game pauses the mission's dialogue too (OW 2639).
- Still open on the maintainer's word: a map of FLvibed's own ("too small and looks archaic", 7 Nov 2026; U75); magnetism of the cursor.
