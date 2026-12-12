# CHANGES

<!-- The project's permanent, objective change ledger. Two sections: the INDEX
     (skim it) and the DETAILED LOG (jump to it via the C-id link).
     Voice: forward/objective — what the project IS and what was DONE.
     Entries are NEVER deleted, only superseded: leave them in place and append a
     [superseded by C-###] tag. A C-id always resolves.
     Anchors are explicit so links survive heading edits.
     Next id = highest C ever used + 1, never reused. -->

<!-- C-000 through C-008 were reconstructed on 2026-11-14 from git history (two
     commits), file modification times, and diffing the committed monolith against
     the working tree. Timestamps on reconstructed entries are the last-modified
     time of the newest file involved, not a true commit time. -->

## Index

<!-- One line per change, newest first: C-id · timestamp · short title. -->

- [C-019](#c-019) · 2026-12-12T10:39:19-08:00 · Uses the shared xmake rules; one Lua version per build, output per platform (T-003, T-004)
- [C-018](#c-018) · 2026-12-03T06:19:25-08:00 · Messages between running satellites (B-001)
- [C-017](#c-017) · 2026-12-03T03:45:31-08:00 · Short method list, `set`/`get`, and `sat.lua_api`
- [C-016](#c-016) · 2026-12-03T03:29:42-08:00 · Stack mistakes raise errors instead of damaging memory (I-014)
- [C-015](#c-015) · 2026-12-03T01:06:31-08:00 · Renamed `factory` to `lunarsilo`
- [C-014](#c-014) · 2026-12-02T22:05:04-08:00 · Current source, tests and build files committed (I-013)
- [C-013](#c-013) · 2026-12-02T21:56:19-08:00 · Project docs completed
- [C-012](#c-012) · 2026-12-02T21:54:34-08:00 · `pulltable()` memory overflow fixed (I-002)
- [C-011](#c-011) · 2026-12-02T21:54:34-08:00 · `xmove()` copies values between states (I-001)
- [C-010](#c-010) · 2026-12-02T21:53:13-08:00 · `luaFactory/` source merged; Lua 5.2 and 5.4.0-5.4.2 compile (I-003)
- [C-009](#c-009) · 2026-11-14T21:45:00-08:00 · Project documentation standard adopted; Linux arm64 build verified
- [C-008](#c-008) · 2026-08-15T00:39:00-07:00 · Test suite rebuilt: harness, runner, 6 suites, 203 tests
- [C-007](#c-007) · 2026-08-14T23:54:00-07:00 · jhttp concurrent-download proof script (silo_test.lua)
- [C-006](#c-006) · 2026-08-14T21:49:00-07:00 · xmake build restructured: per-version output folders, standard Lua naming
- [C-005](#c-005) · 2026-08-14T21:44:00-07:00 · Runtime Lua version check; f_version fixed for 5.2/5.3
- [C-004](#c-004) · 2026-05-10T04:55:00-07:00 · setup.lua bootstrap script
- [C-003](#c-003) · 2026-05-08T13:35:02-07:00 · Monolith factory.c and Makefile committed
- [C-002](#c-002) · 2026-05-08T12:19:47-07:00 · GitHub repository created
- [C-001](#c-001) · 2026-05-08T00:25:00-07:00 · Monolith split into factory.h + 12 module sources; blocked-libs list
- [C-000](#c-000) · 2026-05-05T11:01:00-07:00 · Baseline: luaFactory v0.1a monolith

## Detailed Log

<!-- Full story per change, newest first. Each anchored by its C-id. May cite the
     T-/I-ids it completed or resolved. -->

### <a id="c-019"></a>C-019 · 2026-12-12T10:39:19-08:00
The build uses the Lua libraries' shared xmake rules (`#ProjectManagement/xmake/lua.lua`; `LUA_XMAKE_RULES` overrides the
path). (completes T-003, T-004)
- Output is in `build/<os>-<libc>_<arch>/<lua_ver>/`, so platforms no longer share a folder. Old `build/bin/` folders
  are left alone.
- One Lua version per configure: `--lua_version=all`, comma lists, `--build_lua` and `--lua_link=static` are gone.
  Versions other than 5.4 have not been built this way yet (T-005).
- `xmake run test` and `xmake install` are new.

Verified with Lua 5.4.8: 290/290 tests on Windows (UCRT64) and Alpine x86_64. From a Windows toolkit, a satellite loads
liblunar and jhttp, fetches an HTTPS page and reports back through `satcom`.

### <a id="c-018"></a>C-018 · 2026-12-03T06:19:25-08:00
Running satellites can exchange messages. Implements ROADMAP B-001. (resolves I-004)
- `sat:send(...)` and `sat:receive(seconds)` in the main state, `satcom.send` and `satcom.receive` inside the satellite.
- `silo.channel(name)` / `satcom.channel(name)`: queues that every state in the process can use.
- Messages are copied through plain memory, so no Lua value is ever touched by two threads.
- `detonate()` also ends a satellite that is waiting for a message.
- Thread flags are read and written with atomic operations.
- `examples/gtk_workers.lua`: a GTK window and a pool of workers.

Verified: 290 tests on Lua 5.1.5, 5.2.4, 5.3.6, 5.4.8 and 5.5.1 (Windows x86_64). On 5.1.5 and 5.4.8 (Debian 13),
ThreadSanitizer and AddressSanitizer report nothing.

### <a id="c-017"></a>C-017 · 2026-12-03T03:45:31-08:00
Satellites list about 20 everyday methods instead of 120.
- New: `set`, `get` (by path, tables copied), `retire`, `silo.new(name)` and `silo.constellation`.
- `launch`, `join`, `status`, `exit_status`, `reset` and `detonate` replace `start_thread`, `join_thread`, `thread_status`,
  `thread_exit_status`, `reset_thread` and `close`.
- The Lua C API is in `sat.lua_api`. It is not listed while the thread runs.
- Old names still work but aren't listed. **Exception:** `sat:status()` is now the thread status; the C API function of that
  name is `sat.lua_api:status()`.

Verified: 268 tests on Lua 5.1.5, 5.2.4, 5.3.6, 5.4.8 and 5.5.1 (Windows x86_64), and on 5.1.5 and 5.4.8 under
AddressSanitizer (Debian 13).

### <a id="c-016"></a>C-016 · 2026-12-03T03:29:42-08:00
Stack mistakes raise normal errors instead of damaging memory. (resolves I-014, I-015 and I-016)
- Every stack position and count is checked, and room is made before pushing. Reading a position that doesn't exist
  still gives `nil`.
- An error inside a satellite is raised in the calling state. `call()` and `getfield()` used to end the process.
- `pulltable()` and `xmove()` copy each table once, so loops and shared tables are kept.
- `call()` and `pcall()` accept at most 250 results.

Verified: 236 tests on Lua 5.1.5, 5.2.4, 5.3.6, 5.4.8 and 5.5.1 (Windows x86_64), and over 200,000 random method calls
on 5.1.5 and 5.4.8 under AddressSanitizer (Debian 13).

### <a id="c-015"></a>C-015 · 2026-12-03T01:06:31-08:00
Renamed `factory` to `lunarsilo`: the module, its global, the library file, source files and C names. A `factory` object
is now a `Satellite`. Method names are unchanged. (completes T-001)

Code that still uses `require("factory")` keeps working with a `factory.lua` on the Lua path that contains
`return require("lunarsilo")`. A satellite refuses to load either name through `openlib`.

Verified: the compiled code is unchanged apart from names and messages (Lua 5.1.5, 5.2.4, 5.4.8 and 5.5.1), and all 210 tests pass.

### <a id="c-014"></a>C-014 · 2026-12-02T22:05:04-08:00
The split source, tests and build files are committed. Until now git only had the old single-file version.
`.gitignore` covers build output, `luaSrc/` and machine-specific tests, and `.gitattributes` sets LF line endings.
(completes T-002, resolves I-013)

### <a id="c-013"></a>C-013 · 2026-12-02T21:56:19-08:00
Project docs completed: `README.md` rewritten, `TODO.md` and `ISSUES.md` created, and errors in this file's
reconstructed entries corrected (C-000, C-006, C-009).

### <a id="c-012"></a>C-012 · 2026-12-02T21:54:34-08:00
`pulltable()` reserves stack space before copying nested tables. (resolves I-002)

Verified: AddressSanitizer is clean with 45 levels, and a test was added.

### <a id="c-011"></a>C-011 · 2026-12-02T21:54:34-08:00
`xmove()` copies values instead of passing pointers between Lua states. (resolves I-001)
- Strings, numbers, booleans, nil and tables are copied, then removed from the source.
- Functions, userdata and threads raise an error and nothing is moved. Inside a table they become placeholder
  text, as with `pulltable()`.

Verified: AddressSanitizer is clean, and 6 tests were added.

### <a id="c-010"></a>C-010 · 2026-12-02T21:53:13-08:00
Merged the `luaFactory/` source into this repo. (resolves I-003)
- From `luaFactory/` (2026-05-08 to 05-09): per-version headers in `src/compat/`, and the Allman / `//` code style.
- Kept from this repo: the runtime Lua version check (C-005), tests and build files.
- Of 160 compiled functions and tables, only the version check, `closeslot` and the method table differed.
- `closeslot` is now off by default on Lua 5.4.3; build with `-DFACTORY_HAS_CLOSESLOT` to enable it.

Verified: compiles on Lua 5.1.1 to 5.5.1. All 210 tests (with C-011 and C-012) pass on 5.1.5, 5.2.4, 5.3.6, 5.4.8
and 5.5.1 (Windows x86_64).

### <a id="c-009"></a>C-009 · 2026-11-14T21:45:00-08:00
Adopted the `/Volumes/Projects` documentation standard: CHANGES.md populated
(C-000..C-008 reconstructed), and project memory moved to `.claude/memory/`. ROADMAP.md lives outside `repo/` and is never committed.

Build verified on Linux aarch64 (Debian, gcc 14.2.0, xmake) against Lua 5.1.5,
5.4.8 and 5.5.0 with `--build_lua=y`: all three build clean apart from the known
`-Wunused-function` warnings, and all 203 tests pass on each.

### <a id="c-008"></a>C-008 · 2026-08-15T00:39:00-07:00
Replaced the early ad-hoc test scripts with a structured suite in `tests/`:
`harness.lua` (ok/warn/section/summary), `run.lua` (path setup, loads every suite,
reports the summary) and six suites — `test_core`, `test_transfer`,
`test_threading`, `test_io`, `test_isolation`, `test_showcase`. 203 tests, all
passing on Windows / Lua 5.4.8. The showcase suite demonstrates parallel
map-reduce, a watchdog kill, error-recovery retry, progress reporting, and a
4-worker state pool running 8 jobs.

The earlier scripts (`test.lua`, `test_threads.lua`, `threading_test.lua`) remain
in `tests/` but are not run by `run.lua`.

### <a id="c-007"></a>C-007 · 2026-08-14T23:54:00-07:00
Added `tests/download/silo_test.lua`: four child states, each running its own
jhttp download at the same time, which shows jhttp is safe to use from concurrent
states (unlike lua-cURL, whose `curl_global_init()` is not thread-safe). It ships
with the Windows binaries it needs (jhttp, jhttp.ssl, liblunar, lua54, factory)
and hard-coded Windows paths; it is not part of `run.lua`. `tests/download/moar_tests/`
holds a copy of jhttp's own test scripts (2026-06-12).

### <a id="c-006"></a>C-006 · 2026-08-14T21:49:00-07:00
Restructured `xmake.lua` as the primary build:
- Output goes to `build/bin/<3-digit version>/` (e.g. `build/bin/548/`).
- Standard Lua naming: `lua` / `lua.exe`, `lua54.dll` / `liblua54.so`.
- `--lua_version=<ver>|all|latest|<ver>,<ver>` selects among 27 supported
  versions (5.1.1–5.5.0).
- `--build_lua` (default off) also builds the interpreter and shared library.
- `--lua_link=dynamic|static`. In Windows dynamic mode factory links explicitly
  against the Lua DLL, which is always built in that mode.
- Lua sources are downloaded from lua.org into `luaSrc/` on demand.
- `xmake help` task prints project-specific usage.

Linux x86 and ARM builds were confirmed. This source did not compile on Lua 5.2.x or
5.4.0-5.4.2 (I-003).

### <a id="c-005"></a>C-005 · 2026-08-14T21:44:00-07:00
`luaopen_factory` now compares the runtime `_VERSION` against the compile-time
`LUA_VERSION` (major.minor) and raises
`factory: Lua version mismatch - runtime: … - required: … - compiled: <LUA_RELEASE>`
on mismatch, instead of loading into an incompatible interpreter. Patch-level
mismatches (5.4.0 vs 5.4.8) cannot be detected from Lua's version reporting.

`f_version` now handles `lua_version()` returning `const lua_Number *` in 5.2/5.3
versus a value in 5.4+. The monolith pushed the return value directly, which
breaks the build on 5.2/5.3.

### <a id="c-004"></a>C-004 · 2026-05-10T04:55:00-07:00
Added `setup.lua`, a bootstrap script with no external dependencies. It detects the
OS, finds xmake (offering to install it if missing), fetches the available Lua
versions from lua.org, presents a version-selection menu, then runs xmake.

### <a id="c-003"></a>C-003 · 2026-05-08T13:35:02-07:00
Commit `6fc9f98` ("First commit") added `src/factory.c` (3076 lines) and a
`Makefile`. This is a pre-split snapshot of the monolith. It lacks the blocked-libs
list from C-001, so it is older than the split sources that already existed in the
working tree. The split sources, and all later work, were not committed.

### <a id="c-002"></a>C-002 · 2026-05-08T12:19:47-07:00
Commit `104a6a6` ("Initial commit") created the GitHub repository
`ZapDragon/LunarSilo` with an MIT `LICENSE`, a two-line `README.md`, and a C/Lua
`.gitignore`.

### <a id="c-001"></a>C-001 · 2026-05-08T00:25:00-07:00
Split the monolith into a shared header and 12 module sources (file times
2026-05-07 19:49 → 2026-05-08 00:25):
`factory.h` (platform/threading abstraction, compat shims, Factory struct,
error-log and I/O buffer types, shared helpers, declarations), `factory_core`,
`factory_stack`, `factory_access`, `factory_push`, `factory_table`,
`factory_call`, `factory_debug`, `factory_xfer`, `factory_thread`, `factory_io`,
`factory_openlib`, `factory_repl`. The exposed function set is unchanged.

Added a blocked-libs list (`factory_blocked_libs` / `factory_is_blocked`) to
`factory_openlib.c`. `openlib("factory")` is refused, and `openlibs()` removes
`factory` from the child's globals, `package.loaded` and `package.preload`.

By August the code uses more `FACTORY_HAS_*` / `FACTORY_NO_*` compat flags than
the committed monolith did (86 references vs 66); exactly when those were added is
unknown.

### <a id="c-000"></a>C-000 · 2026-05-05T11:01:00-07:00
Baseline: **luaFactory v0.1a**, a single-file C library (`src/factory.c`) that
exposes the Lua C API as methods on `factory` objects, each wrapping an independent
`lua_State`. Capabilities at baseline:
- `factory.new()` creates a state; `factory.open` lists the active states.
- Essentially the full C API is available as methods (stack, access, push, table,
  call/load, debug/upvalue/ref, GC).
- Values transfer between host and child (`push`, `pull`, `pullpop`,
  `pulltable`, `xmove`).
- `start_thread()` runs a script file or string on an OS thread inside the state,
  one thread per state. The state's methods are locked while the thread runs, and
  the thread can be joined, reset, killed and queried for status.
- Error logs and I/O capture with selectable modes (`iomode`, `output`,
  `errors`, `clear_*`).
- `openlibs()` and selective `openlib()` via dynamic symbol lookup, with a
  function blacklist.
- An interactive REPL into a state.
- Compat flags (`FACTORY_HAS_*` / `FACTORY_NO_*`) targeting Lua 5.1.1–5.5.0.

Dated by the oldest surviving project file (`tests/test.lua`). An earlier build could
only create states; threading was added right after it.
