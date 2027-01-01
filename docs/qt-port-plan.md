# Qt Port Plan

This is a plan for adding a Qt front end to Xastir while the existing Motif
program keeps working and keeps being released. Both programs would live in this
repository and share as much code as is reasonable.

It is a proposal. Nothing here commits the project to a date, and the early work
improves the Motif program even if the Qt program is never finished.

## Contents

- [Summary](#summary)
- [Where we are starting from](#where-we-are-starting-from)
- [Goals and non-goals](#goals-and-non-goals)
- [Target structure](#target-structure)
- [Prerequisites](#prerequisites)
- [The work](#the-work)
- [Building on the hjf/qt branch](#building-on-the-hjfqt-branch)
- [Working in parallel](#working-in-parallel)
- [Milestones](#milestones)
- [Decisions to make](#decisions-to-make)
- [Risks](#risks)
- [Testing](#testing)
- [Future of the Motif program](#future-of-the-motif-program)
- [Appendix: how the code was measured](#appendix-how-the-code-was-measured)

## Summary

1. Separate the parts of Xastir that have nothing to do with the screen into a
   C core that builds without X11 or Motif.
2. Put a small drawing layer under the map code, so the same map code can draw
   through Xlib or through Qt.
3. Write a Qt front end on top of those two pieces, one dialog at a time.
4. Keep shipping the Motif program, during the port and after it. It uses the
   same core and the same drawing layer, so fixes reach both programs.

This is an extraction, not a rewrite. Every step is a normal pull request to
`master` that leaves the Motif program working.

## Where we are starting from

A Qt port has a reputation as a herculean effort. It is a large job, but the code
is in better shape for it than its size suggests. Xastir has about 169,000 lines
of C in `src/`, and the toolkit is not spread evenly through them.

| Part of the code               |  Lines | Share | What the port needs                        |
|--------------------------------|-------:|------:|--------------------------------------------|
| Core, no real toolkit use      | 44,500 |   26% | Header cleanup only                        |
| `db.c` and `messages.c`        | 19,200 |   11% | A few dozen toolkit uses removed           |
| Maps, symbols and text drawing | 33,500 |   20% | A drawing layer                            |
| Main window, menus and dialogs | 68,700 |   41% | New Qt UI, logic extracted                 |
| Not classified                 |  3,500 |    2% | Mostly code compiled out of the test build |

### What is already in our favor

- **The networking and radio code is nearly toolkit-free.** `interface.c`,
  `igate.c`, `gps.c`, `x_spider.c`, `wx.c`, `alert.c`, `util.c` and `xa_config.c`
  never call X or Motif directly. They fail to build without X mainly because of
  the headers they include.
- **The station database is close.** `db.c` is 17,500 lines, but its toolkit code
  is confined to the message window, the packet display and two warnings.
- **All drawing goes through few operations.** The map code uses about ten Xlib
  drawing calls, such as lines, polygons, arcs, rectangles, text and image
  copies, plus the settings that control them.
- **Threading already fits.** Packets are decoded on the GUI thread, from a
  timer. Qt can drive the same code from its own timer.
- **Tests exist.** There are more than 500 tests, including checks of the exact
  bytes we transmit.
- **Logic is already moving out of the big files** into modules such as
  `object_utils.c`, `path_utils.c` and `mgrs_utils.c`.
- **It has been tried.** The `qt` branch of the
  [hjf/Xastir](https://github.com/hjf/Xastir/tree/qt) fork runs a Qt program on
  decoding and database code shared from Xastir. Several pieces of it can be
  reused here. See [Building on the hjf/qt branch](#building-on-the-hjfqt-branch).

### What is hard

- **There are 65 dialogs.** None is difficult alone, but together they are the
  largest part of the job. Many mix layout, validation and the resulting action
  in one function.
- **`main.c` is 30,700 lines.** It holds 22 of the dialogs, the settings, and
  `UpdateTime()`, a timer function of about 1,470 lines that does everything from
  GPS polling to beaconing to redrawing the map.
- **Map loaders draw as they parse.** Reading a file and drawing it are mixed
  together, and the loaders also process GUI events while they run.
- **State is global.** The map position, scale and settings are global variables
  used everywhere.

The hard parts are mostly volume, not unknowns. That kind of work can be cut into
small pieces and shared out.

## Goals and non-goals

**Goals**

- A Qt program with all the functionality of the Motif program.
- One copy of the decoding, database, transmit, igate, messaging and map code.
- A Motif program that stays releasable at every commit.
- Work that several people can do at the same time.

**Non-goals**

- Sharing dialog layouts. A layer that hides both toolkits would be more work
  than it saves, and would suit neither.
- Rewriting working C code in C++. The core stays in C.
- Replacing the network and serial code with Qt classes. That would create a
  second transmit path to keep correct.
- Making the Qt program look exactly like the Motif one.
- New features during the port. They can come once both programs are on the core.

## Target structure

```text
      xastir (Motif, C)            xastir-qt (Qt, C++)
   menus, dialogs, main window   menus, dialogs, main window
              |                             |
              +--------------+--------------+
                             |
        +--------------------+--------------------+
        |                                         |
   shared map code (C)                    shared core (C)
   loaders, grids, symbols        decode, station database, messages,
        |                         objects, weather, igate, interfaces,
   canvas.h                       GPS, settings, language strings
     |-- Xlib backend
     '-- Qt backend
```

Three boundaries hold this together. The file names are suggestions.

**`ui_hooks.h`: the core telling the front end something.** Examples are "show
this status line", "a station changed", "a message arrived" and "the map needs
redrawing". These are ordinary C functions that each front end implements and the
linker connects. The test programs already replace functions this way with stubs.
The core never sees a widget.

**`core_tick()`: the front end driving the core.** Motif calls it from an Xt
timer and Qt calls it from a `QTimer`. It does the parts of today's
`UpdateTime()` that are not about the screen.

**`canvas.h`: drawing.** This is a small set of operations with an Xlib backend
and a Qt backend. The Xlib backend is the existing calls moved behind functions,
so Motif output should not change.

### Repository layout

Everything stays in this repository, so a change to a boundary and to both
front ends is one pull request.

```text
src/         core, map code and Motif program, as now
src/qt/      Qt program
tests/       tests for the core and both drawing backends
config/      language files and other data, shared by both programs
```

The core starts as a list of files in `src/Makefile.am`. Moving files into
subdirectories can wait until the boundary has settled, because moving them now
would conflict with every open branch.

The Qt program is built only with `./configure --with-qt`, off by default at
first. Nobody needs Qt or a C++ compiler to build the Motif program.

## Prerequisites

These should be finished before the main work starts. They are useful regardless
of Qt.

| Prerequisite                          | Why it comes first                | Size   |
|---------------------------------------|-----------------------------------|--------|
| Agree on the approach                 | Sets the direction for everyone   | Small  |
| Finish the `interface.c` refactor     | Settles the largest core file     | Medium |
| Add a CI check for toolkit-free files | Stops new toolkit use creeping in | Small  |
| Split the shared headers              | Unblocks about 39,000 lines       | Medium |
| Keep I/O threads out of the GUI       | Qt will not tolerate it           | Small  |
| Add decoder regression tests          | Protects the `db.c` work          | Medium |

### Agree on the approach

The maintainers should agree on this plan and on the items in
[Decisions to make](#decisions-to-make) that are marked as needed first. In
particular, that includes accepting C++ and Qt in this repository.

### Finish the interface.c refactor

The remaining pieces are extracting device setup and the transmission logic from
`output_my_aprs_data()` and `output_my_data()`. The transmitted bytes must not
change, and the existing interface tests check that. When it is done, remove the
unused Motif include.

### Add a CI check for toolkit-free files

Compile a list of core files with a directory of fake X11 and Motif headers
placed first in the include path. Each fake header contains only `#error`. Any
file that pulls in the toolkit then fails to compile. The full Ubuntu
configuration should be used, so that more of the optional code is checked too.

These files pass today and can start the list:

```text
ambiguity_utils   dialog_place_utils   mutex_utils             timer_utils
awk               encoding             object_utils            hashtable
dbfawk            fetch_remote         path_utils              hashtable_itr
rpl_malloc        string_assembly_utils
```

The list grows with every later step, and is the simplest measure of progress.

### Split the shared headers

Three headers block most of the core. Do one per pull request, in this order,
when few other branches are open.

1. **`xastir.h` and `messages.h`.** `xastir.h` includes `X11/Intrinsic.h` and
   mixes widgets and pixmaps with plain declarations. It also includes
   `messages.h`, whose `Message_Window` structure is made of widgets. Move the
   toolkit parts to new GUI headers.
2. **`main.h`.** It has the same problem with about 50 toolkit declarations.
3. **Leftover includes.** `gps.c`, `igate.c`, `wx.c`, `db_gis.c` and
   `xa_config.c` include the Motif headers without calling Motif.

### Keep I/O threads out of the GUI

`port_read()`, `port_write()` and `net_connect_thread()` run on their own threads
and call `update_interface_list()`. When the Interface Control dialog is open,
that function changes Motif widgets from the wrong thread. This is a problem in
the current program as well. Have the threads set a flag that the GUI thread
checks from its timer.

### Add decoder regression tests

The transmit side has byte-level tests, but the receive side has little coverage.
`tests/test_db.c` checks a few helper functions and how `decode_ax25_line()`
handles line endings, not what ends up in the station database. Before `db.c`
changes, add tests that feed in a file of recorded and hand-written packets and
compare the resulting station data with a saved result. Remove or replace private
message content in any recorded packets.

## The work

The work is divided into five tracks. Sizes are relative: a small task is one
modest pull request, a medium task is a few, and a large task is many.

### Core track

Goal: the core builds and runs with no toolkit.

| Task                                       | Depends on                  | Size   |
|--------------------------------------------|-----------------------------|--------|
| Define `ui_hooks.h` and the Motif side     | Header splits               | Medium |
| Remove toolkit use from `db.c`             | `ui_hooks.h`, decoder tests | Medium |
| Separate message data from message windows | `ui_hooks.h`                | Medium |
| Move settings out of `main.c`              | Header splits               | Medium |
| Split `UpdateTime()` into core and GUI     | `ui_hooks.h`                | Large  |
| Move startup and shutdown into the core    | `UpdateTime()` split        | Medium |
| Build a headless test program              | All of the above            | Small  |

- **Messages.** `messages.c` finds a conversation by reading the callsign out of
  a text field. It needs a plain data structure that both front ends display.
- **`UpdateTime()`.** Split it one responsibility at a time, for example GPS,
  beacon timing, packet intake, alerts and redraw decisions.
- **The headless program.** It connects, decodes, igates and beacons with no
  display. It proves the separation is real before any Qt code depends on it,
  and gives the tests something to run.

### Drawing track

Goal: map code that draws through either backend.

| Task                                    | Depends on                | Size   |
|-----------------------------------------|---------------------------|--------|
| Capture reference map images            | Nothing                   | Small  |
| Define `canvas.h` and the Xlib backend  | Header splits             | Medium |
| Put the map view in one structure       | Header splits             | Medium |
| Convert `map_pop.c` and `map_gnis.c`    | `canvas.h`                | Small  |
| Convert `map_shp.c`                     | `map_pop.c`, `map_gnis.c` | Large  |
| Convert `map_tif.c`                     | `map_pop.c`, `map_gnis.c` | Medium |
| Convert `map_geo.c`                     | `map_pop.c`, `map_gnis.c` | Medium |
| Convert `map_OSM.c` and `map_WMS.c`     | `map_pop.c`, `map_gnis.c` | Medium |
| Convert `map_dos.c`                     | `map_pop.c`, `map_gnis.c` | Small  |
| Convert grids and labels in `maps.c`    | `canvas.h`                | Medium |
| Convert symbols, trails and CAD objects | `canvas.h`                | Medium |
| Write the Qt backend                    | `canvas.h`                | Medium |

- **Start with the simplest loaders.** `map_pop.c` and `map_gnis.c` are the
  "first loaders" in the diagram under
  [Working in parallel](#working-in-parallel). They prove the interface before
  the shapefile code depends on it.
- **Prototype the difficult cases early.** These are XOR drawing (used for
  grids, CAD objects and GeoTIFF maps, among others), stipple patterns, and
  polygons with holes in shapefiles.
- **Event handling.** Loaders call `HandlePendingEvents()` while drawing.
  Replace this with a call that asks whether drawing should stop.

### Dialog track

Goal: dialog logic that both programs share.

Each dialog follows the same steps:

1. If it is in `main.c`, move it to its own file with no other change.
2. Write down its settings as a plain C structure.
3. Extract functions to load, validate and apply that structure, with tests.
4. Change the Motif dialog to use them.
5. Write the Qt dialog.

Steps 1 to 4 need only the header splits. Step 5 needs the Qt main window. The
steps can be done by different people.

| Dialog group                   | Motif files                                              | Dialogs |
|--------------------------------|----------------------------------------------------------|--------:|
| Main program and configuration | `main.c`                                                 |      22 |
| Interfaces                     | `interface_gui.c`                                        |      13 |
| Station information            | `db_gui.c`                                               |       4 |
| Find and jump to locations     | `locate_gui.c`, `location_gui.c`                         |       5 |
| Messages and bulletins         | `messages_gui.c`, `view_message_gui.c`, `bulletin_gui.c` |       5 |
| Weather                        | `wx_gui.c`                                               |       3 |
| CAD objects                    | `cad_objects.c`                                          |       3 |
| Geocoding                      | `geocoder_gui.c`                                         |       2 |
| Tracking                       | `track_gui.c`                                            |       2 |
| Printing                       | `maps.c`                                                 |       2 |
| Objects and items              | `objects_gui.c`                                          |       1 |
| Station lists                  | `list_gui.c`                                             |       1 |
| Symbol chooser                 | `draw_symbols.c`                                         |       1 |
| Popup messages                 | `popup_gui.c`                                            |       1 |

A suggested order is interfaces, station configuration, messages, station
information, objects, station lists, then the rest.

If a Motif dialog is painful to restructure and rarely changes, leave it alone
and accept some duplicated logic. Dialogs that affect what we transmit should
always share their logic.

### Qt track

Goal: a usable Qt program that grows by one feature at a time.

| Task                                  | Depends on           | Size   |
|---------------------------------------|----------------------|--------|
| Add `--with-qt` and an empty window   | Decisions            | Small  |
| Connect the core through `ui_hooks.h` | Headless program     | Medium |
| Map window with pan and zoom          | Qt backend, map view | Medium |
| Live stations, symbols and labels     | Symbols converted    | Medium |
| Menus, toolbar and status bar         | Empty window         | Medium |
| Qt dialogs                            | Dialog steps 1 to 3  | Large  |
| Printing and image export             | Map window           | Medium |
| Installation, icons and packaging     | Map window           | Medium |

- Text comes from the existing `langcode()` strings, so the language files
  apply to both programs.
- Core headers need `extern "C"` guards and must not use C++ keywords as names.
- The first useful version shows a map, connects to APRS-IS and displays live
  stations. Expect it to expose mistakes in the three boundaries, and leave room
  to correct them.

### Test and CI track

Goal: problems found by machines rather than users.

| Task                       | Depends on       | Size   |
|----------------------------|------------------|--------|
| Decoder regression tests   | Nothing          | Medium |
| Toolkit-free compile check | Nothing          | Small  |
| Map image comparison tool  | Reference images | Small  |
| Headless end-to-end tests  | Headless program | Medium |
| CI job for the Qt build    | Empty window     | Small  |
| Feature parity checklist   | Nothing          | Small  |

The first two tasks are also prerequisites.

## Building on the hjf/qt branch

The `qt` branch of [hjf/Xastir](https://github.com/hjf/Xastir/tree/qt) took the
opposite route from this plan. It built a Qt program first and extracted C code
from Xastir as each feature needed it. This plan separates the core first. The
branch is therefore not a base for this work, but parts of it do jobs that are
on our list.

### C modules to use as a guide

All of these modules compile without X11 or Motif headers, and they carry the
same license terms as Xastir (GPL version 2 or later). All except `vector_map.c`
were extracted from Xastir and are also used by the Motif code on that branch.

| Module                              | Helps with                     | Notes                                   |
|-------------------------------------|--------------------------------|-----------------------------------------|
| `aprs_position.c`, `aprs_mice.c`    | Splitting up `db.c`            | Position, weather and Mic-E parsing     |
| `station_db.c`                      | Splitting up `db.c`            | Station records, history and expiry     |
| `message_core.c`, `message_store.c` | Separate messages from windows | A design to adapt, not to copy          |
| `station_view.c`                    | Dialog logic                   | Station lists, distances and units      |
| `object_core.c`                     | Dialog logic for objects       | Name checks and repeat timing           |
| `ax25_core.c`, `kiss_core.c`        | Tidying `interface.c`          | Compare after the current refactor      |
| `vector_map.c`                      | Early Qt preview               | Simple reader, not a loader replacement |

The `db.c` modules make that file smaller and easier to test. They do not remove
its toolkit calls, which are in the message window and packet display code.

`tests/core/` on the branch has tests for these modules. They are worth taking,
adapted to the code we extract from `master`. They do not replace the decoder
regression tests in the prerequisites, which are how we would check that a
module behaves like the code it replaces.

### What we must not lose

The modules are not exact copies of the code they came from. Some behavior was
changed or left out, and `master` has gained fixes since the branch split off.
Taking them unchanged would lose the following.

| Module            | What would be lost or changed                            |
|-------------------|----------------------------------------------------------|
| `message_core.c`  | Sending and receiving text that is not plain ASCII       |
| `message_core.c`  | Messages containing a vertical bar, tilde or extra brace |
| `message_core.c`  | Our own sent messages in the Motif Send Message window   |
| `message_core.c`  | Restarting or cancelling retries from that window        |
| `message_core.c`  | Changing the path of messages already queued             |
| `message_core.c`  | The "Retries Exceeded" popup and the retry details       |
| `station_db.c`    | A different trail color for each station                 |
| `station_view.c`  | Source and age filters applying to our own objects       |
| `aprs_position.c` | The fix that carries 60 minutes into the next degree     |
| `ax25_core.c`     | The warning when an address cannot be sent               |
| `ax25_core.c`     | One `*` in the path for Linux AX.25 ports, not several   |
| Several           | Debug messages controlled by the debug level             |

Most of the message losses come from the way the Motif program was connected to
the new module, which keeps its own queue and history. The design is still
useful, but messaging should be extracted from the current code, with every item
above kept.

The risk is much lower for `station_db.c`, `aprs_position.c` and `aprs_mice.c`.
They are mostly the original functions with global variables turned into
parameters, so the items above can simply be put back.

### Improvements to keep

These changes on the branch are better than what `master` does today. Each one
changes behavior, so each should be its own decision and its own pull request,
separate from moving the code.

| Change                                | What `master` does today               |
|---------------------------------------|----------------------------------------|
| Separate the parts of a message's key | Can confuse messages from two stations |
| Reject impossible positions           | Accepts 99 degrees or 75 minutes       |
| Check the length of received frames   | Reads fields without checking          |
| Escape special bytes in KISS settings | Sends them as they are                 |
| Use the radio port on multi-port KISS | Always sends on port 0                 |
| Release queued messages in order      | Can go out of order when IDs wrap      |

The multi-port KISS change alters transmitted bytes. Today's behavior should be
recorded as a `quirk_` test before anything changes, as was done for the other
interface code.

Messages longer than 67 bytes need a decision as well. `master` tries to split
them but queues repeated copies instead, and the branch refuses them. The shared
code should split them correctly.

### Qt code to borrow from

| Branch code                                | Helps with                                        |
|--------------------------------------------|---------------------------------------------------|
| `legacy_menus.json`                        | Parity checklist: it lists the Motif menu entries |
| `map_widget.cpp`, `map_projection.cpp`     | Map window with pan and zoom                      |
| `tile_source.cpp`, `tile_cache.cpp`        | Tile maps in an early preview                     |
| `aprs_symbols.cpp`                         | Drawing APRS symbols in Qt                        |
| `station_views.cpp`, `station_details.cpp` | Station list and information dialogs              |
| `message_ui.cpp`, `bulletin_ui.cpp`        | Message and bulletin dialogs                      |
| `qt/tests/`                                | Testing Qt windows without a display              |

These files would need changes. They use Qt's own translation function rather than
the Xastir language files, and are written against the branch's own C++ classes.

### What to do differently

| Area                            | On the branch          | In this plan                  |
|---------------------------------|------------------------|-------------------------------|
| Choosing how to handle a packet | Written again in C++   | One copy, in the core         |
| Network and serial connections  | Qt classes             | The existing `interface.c`    |
| Beacon and object timing        | Qt timers              | `core_tick()`                 |
| Maps                            | Separate Qt map code   | Shared loaders and `canvas.h` |
| Settings                        | Separate Qt settings   | One shared file               |
| Build                           | CMake beside autotools | Autotools for both            |

The first two matter most. A second copy of packet handling or of the transmit
path would have to be corrected separately every time.

### An earlier preview

The branch shows that a simple tile map is enough for a useful first Qt window.
If early feedback is worth more than avoiding throwaway work, the Qt track can
start with that map code and move to the shared loaders once `canvas.h` is ready.
This removes the dependency between the Qt preview and the drawing track.

### How to bring code across

- **Keep the credit.** Preserve the original author on commits taken from the
  branch, and name them in commits that adapt its code.
- **One module per pull request,** extracted from `master`, with its tests and
  with the Motif program using it. Qt code, tests and improvements taken from the
  branch go in separately. Many commits there mix core and Qt changes, so most
  will need to be split.
- **Start from the code in `master`.** Use the branch to see where to cut, then
  move the current functions. This keeps every fix made since the branch left
  `master` in September 2026.
- **Move first, improve later.** The pull request that moves code must not change
  what it does. Decoder results and transmitted bytes must match before and
  after.
- **Write the test before the move.** Each item in
  [What we must not lose](#what-we-must-not-lose) should have a test, or an entry
  on the parity checklist where a test is not practical.

## Working in parallel

Once the prerequisites are done, up to five people can work with little overlap.
One person can equally do it all in order, taking the core track first.

```text
 prerequisites
      |
      +--> core:     ui_hooks --> db, messages, timer --> headless
      |                                                      |
      +--> drawing:  canvas --> first loaders --> others     |
      |                 |                                    |
      |                 +--> Qt backend ----------+          |
      |                                           v          v
      +--> Qt:       empty window, menus ------> live map --> features
      |                                                         ^
      +--> dialogs:  move out of main.c --> extract logic ------+
      |
      +--> tests:    image comparison, parity checklist, Qt CI
```

### What can be picked up independently

- **Map loaders.** After `canvas.h` has been proven on the first two, each
  loader is its own task.
- **Dialogs.** After the header splits, each dialog is its own task.
- **The Qt backend for the canvas.** It needs only `canvas.h`, and can be tested
  without the Qt program.
- **Core modules guided by the hjf/qt branch.** Most can be extracted separately,
  although those that change `db.c` should go in one at a time.
- **Test tools and the parity checklist.** These need no knowledge of Qt, and are
  a good starting point for new contributors.

### Where people will collide

| File                     | Who touches it   | How to avoid conflicts                |
|--------------------------|------------------|---------------------------------------|
| `xastir.h`, `main.h`     | Everyone         | Split before other work starts        |
| `main.c`                 | Core, dialogs    | Small pull requests, merged quickly   |
| `maps.c`                 | Drawing, dialogs | Move the print dialogs out first      |
| `db.c`                   | Core, drawing    | Convert trails after the core changes |
| `ui_hooks.h`, `canvas.h` | All tracks       | One owner each, agreed changes        |
| `src/Makefile.am`        | Everyone         | One file per line                     |
| `config/language-*.sys`  | Dialogs, Qt      | Add new keys in their own commit      |

### Ground rules

- Open an issue for each task and assign it before starting.
- Keep moves and changes in separate commits. A move should be easy to review as
  "nothing changed".
- Merge to `master` often. Avoid a long-lived Qt branch, because it would drift
  away from the core.
- Agree on the first version of `ui_hooks.h` and `canvas.h` early, even if
  incomplete. Other tracks can then work against them.
- Every pull request leaves the Motif program working and the tests passing.

## Milestones

| Milestone         | It is done when                                       |
|-------------------|-------------------------------------------------------|
| Ready to start    | All prerequisites are merged                          |
| Core separated    | The headless program decodes, igates and beacons      |
| Drawing separated | All loaders use the canvas and Motif images match     |
| Qt preview        | The Qt program shows live stations on a map           |
| Qt usable         | It covers everyday operation on its own               |
| Qt parity         | Every item on the parity checklist is done or dropped |

"Core separated" and "Drawing separated" do not depend on each other. The preview
needs the core, but only a few of the map loaders, or none if it starts with a
tile map.

If the work stops after any milestone, what has been merged is still useful.

## Decisions to make

| Question                                 | Suggestion                       | Needed           |
|------------------------------------------|----------------------------------|------------------|
| Accept C++ and Qt in this repository?    | Yes, as an optional build        | First            |
| Which Qt version?                        | Qt 6, Widgets                    | First            |
| Oldest Qt 6 release to support?          | 6.4, then check target systems   | Before Qt track  |
| Which build system?                      | Keep autotools for both programs | Before Qt track  |
| Program name?                            | `xastir-qt`, alongside `xastir`  | Before Qt track  |
| New features in Motif once Qt is usable? | Welcome, but not required        | Before Qt usable |
| Which features to drop?                  | Decide from the parity checklist | Before parity    |

- **Build system.** Autotools needs a C++ compiler check and a rule to run Qt's
  `moc` tool. A second build system would mean keeping two lists of source files.
  Revisit this if autotools becomes a burden for the Qt build.
- **Drawing library.** Cairo could serve both programs with one backend. It is
  not suggested because it would change the Motif output and make an optional
  dependency mandatory.

## Risks

| Risk                                | What we do about it                        |
|-------------------------------------|--------------------------------------------|
| The port stalls halfway             | Every step improves Motif or the tests     |
| Features lost when code is moved    | Move current code unchanged, test first    |
| Received packets decode differently | Decoder tests before touching `db.c`       |
| Transmitted packets change          | Existing byte-level tests on every change  |
| Maps look different                 | Compare images, prototype hard cases early |
| Boundaries turn out wrong           | Build the Qt preview early and adjust      |
| Two programs drift apart            | Share logic, fix bugs in the core          |
| Settings get lost between programs  | See below                                  |
| Too few people                      | Small tasks, useful in any order           |

**Settings.** Both programs should use the same configuration file. Xastir
rewrites the whole file from the settings it knows, so it would drop any that only
the Qt program knows. Shared settings therefore belong in the core, and
settings for one front end, such as window positions, belong in a separate file.
Xastir already refuses to start twice using the same directory. That check should
move into the core so that it covers both programs.

## Testing

- **Unit tests** cover code as it moves into the core, using the existing test
  framework.
- **Decoder tests** compare station data from a fixed set of packets.
- **Transmit tests** compare the exact bytes, as they do now.
- **Image tests** compare maps before and after each loader is converted. Motif
  images should match exactly. Qt images will differ slightly in text and
  smoothing, so they need a tolerance or a visual check.
- **Manual checks** cover each dialog, using the parity checklist.

## Future of the Motif program

This plan does not include retiring the Motif program. The expectation is that
both programs are maintained side by side, and that this may continue long after
the Qt program is complete.

The structure is meant to make that affordable. With the core and map code
shared, what remains specific to Motif is its menus, dialogs and Xlib drawing
backend. Fixes to decoding, transmitting, messaging, igating and maps reach both
programs without extra work.

Two things keep the cost low over time:

- CI keeps building and testing both programs.
- New features put their logic in the core. Adding the matching dialog to the
  other program is welcome, but does not hold up the feature.

Retiring Motif remains an option if the maintainers ever want it, for example if
Motif stops being available on the systems we support or nobody is left to look
after it. That would be a separate decision, made at the time.

## Appendix: how the code was measured

The figures come from commit `f98884bb` in December 2026. Line counts are
rounded and include comments and blank lines.

Each file in `src/` was compiled on macOS in two ways:

1. With X11 and Motif headers replaced by files containing only `#error`. Files
   that still compiled have no toolkit dependency.
2. With replacement headers that declare toolkit types but no functions. Files
   that compiled only this way depend on toolkit headers, but do not call the
   toolkit.

| Result                  | Files |  Lines |
|-------------------------|------:|-------:|
| No toolkit dependency   |    14 |  5,100 |
| Blocked only by headers |    27 | 39,400 |
| `db.c` and `messages.c` |     2 | 19,200 |
| Map and drawing code    |    13 | 33,500 |
| Main window and dialogs |    16 | 68,700 |
| Not classified          |     8 |  3,500 |

Limits of this measurement:

- The build had the map cache, Nominatim, Festival and the SQL databases turned
  off, so code for those features was not fully checked.
- A file that never calls the toolkit can still call one of our own functions
  that does. Those calls are what `ui_hooks.h` replaces.
- "Not classified" covers code that was compiled out, plus small helper and test
  programs.
