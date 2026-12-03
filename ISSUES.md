# ISSUES

<!-- Every issue ever filed, kept permanently, newest first. NEVER deleted —
     resolved/invalid/wontfix issues stay with their status so their I-id always
     resolves to something.
     Status (canonical, closed set):
       OPEN · INPROGRESS · BLOCKED · RESOLVED · WONTFIX · INVALID · DUPLICATE
     Resolving: set [RESOLVED], fill Applied Solution with the C-id, AND add the
     fix as a C-entry in CHANGES. The issue STAYS here.
     Next id = highest I ever used + 1, never reused. -->

<!-- I-006 to I-011 and I-013 were found 2026-11-14/15 and not re-tested when filed. -->

## I-017 · 2026-12-03T03:29:42-08:00 · [OPEN] Errors in `__close` still end the process

**Description:** If a value marked with `toclose()` (Lua 5.4+) fails while it is closed by `pop()` or `settop()`, Lua ends the process. Found by reading the code, not tested.
**Cause:** Those functions run `__close` outside a protected call.
**Suggested Solution:** Run the close inside the satellite, protected, or remove `toclose` and `closeslot`.
**Applied Solution:** _(open)_

---

## I-016 · 2026-12-03T03:29:42-08:00 · [RESOLVED] `pulltable()` never finishes on tables that contain themselves

**Description:** Pulling `_G`, or any table that loops back on itself, kept copying until the 50-level limit, which takes practically forever.
**Cause:** Every reference was copied again.
**Suggested Solution:** Copy each table once.
**Applied Solution:** C-016.

---

## I-015 · 2026-12-03T03:29:42-08:00 · [RESOLVED] Lua errors inside a satellite could end the whole process

**Description:** For example `getfield` on `nil`, or `call()` of a function that fails.
**Cause:** These ran outside a protected call, and Lua ends the process when nothing catches an error.
**Suggested Solution:** Run them protected and raise the error in the calling state.
**Applied Solution:** C-016.

---

## I-014 · 2026-12-03T03:29:42-08:00 · [RESOLVED] Stack functions could damage memory or crash the process

**Description:** `pop()` on an empty stack, invalid positions, and pushing about 1000 values in a loop wrote outside the stack. On Lua 5.1 it often went unnoticed at first.
**Cause:** Positions and counts were passed to the Lua C API unchecked, and no room was made before pushing.
**Suggested Solution:** Check them in one place.
**Applied Solution:** C-016.

---

## I-013 · 2026-12-02T21:56:19-08:00 · [RESOLVED] `.gitignore` and line endings are not ready for a commit

**Description:** `build/`, `.xmake/` and `luaSrc/` are not ignored. Tracked files show as modified only because of CRLF line endings.
**Cause:** No `.gitattributes`; incomplete `.gitignore`.
**Suggested Solution:** Add both before the next commit (T-002).
**Applied Solution:** C-014.

---

## I-012 · 2026-12-02T21:56:19-08:00 · [OPEN] Many `-Wunused-function` warnings

**Description:** About 160 warnings per build with `-Wall`, which hide real ones.
**Cause:** `factory.h` defines static helpers, and every `.c` file includes it.
**Suggested Solution:** Move the helpers into a `.c` file, or mark them `static inline`.
**Applied Solution:** _(open)_

---

## I-011 · 2026-12-02T21:56:19-08:00 · [OPEN] Old test scripts are not part of the suite

**Description:** `tests/test.lua`, `test_threads.lua` and `threading_test.lua` are not run by `run.lua`. `tests/download/` holds Windows binaries and fixed `D:/` paths.
**Cause:** Left over from before the suite was rebuilt (C-008).
**Suggested Solution:** Move anything still useful into the suite and remove the rest.
**Applied Solution:** _(open)_

---

## I-010 · 2026-12-02T21:56:19-08:00 · [OPEN] `Makefile` does not build

**Description:** It compiles `src/factory.c`, which no longer exists.
**Cause:** Not updated when the source was split (C-001).
**Suggested Solution:** Update it or remove it; `xmake.lua` is the working build.
**Applied Solution:** _(open)_

---

## I-009 · 2026-12-02T21:56:19-08:00 · [OPEN] Parallel benchmark reports no speedup on Linux

**Description:** `tests/test_showcase.lua` shows `speedup=1.0x`.
**Cause:** `os.clock()` on POSIX adds up CPU time across all threads. Test bug only.
**Suggested Solution:** Measure wall-clock time.
**Applied Solution:** _(open)_

---

## I-008 · 2026-12-02T21:56:19-08:00 · [OPEN] Prebuilt files in `luaSrc/` only suit one platform

**Description:** An existing `liblua.a` is reused without checking which platform built it, so a shared folder can break `--lua_link=static` on another OS.
**Cause:** `xmake.lua` only checks that the file exists.
**Suggested Solution:** Build Lua objects outside `luaSrc/`, per platform.
**Applied Solution:** _(open)_

---

## I-007 · 2026-12-02T21:56:19-08:00 · [OPEN] `luaSrc/lua-5.4.8` is not stock Lua

**Description:** It has LunarToolbox patches in `luaconf.h`, `loadlib.c` and `loslib.c`. One adds `os.setenv`, which changes the environment of the whole process from any state.
**Cause:** LunarToolbox edits made in this folder on 2026-07-11.
**Suggested Solution:** Make sure LunarToolbox has its own copy, then restore stock Lua.
**Applied Solution:** _(open)_

---

## I-006 · 2026-12-02T21:56:19-08:00 · [OPEN] A state can still load `factory` itself

**Description:** `openlibs()` removes `factory` from a state, but `require("factory")` finds it again through `package.cpath`.
**Cause:** Only globals, `package.loaded` and `package.preload` are cleared.
**Suggested Solution:** _(to be decided; see ROADMAP B-003)_
**Applied Solution:** _(open)_

---

## I-005 · 2026-12-02T21:56:19-08:00 · [OPEN] Windows: loading into the wrong Lua version crashes

**Description:** A Lua 5.4 `factory.dll` loaded by Lua 5.5 crashes the process instead of reporting a version mismatch, if `lua54.dll` can be found.
**Cause:** The version check itself calls functions in `lua54.dll` with a Lua 5.5 state.
**Suggested Solution:** Check the host version before making any Lua API call.
**Applied Solution:** _(open)_

---

## I-004 · 2026-12-02T21:56:19-08:00 · [RESOLVED] Thread flags are read without a lock

**Description:** ThreadSanitizer reports data races on `thread_state` and `kill_flag` when a state is closed while its thread runs. No crash was seen; closing waits for the thread first.
**Cause:** `factory_check`, `f_close` and the kill hook read them without taking `mutex`.
**Suggested Solution:** Use the mutex or atomic variables.
**Applied Solution:** C-018.

---

## I-003 · 2026-12-02T21:56:19-08:00 · [RESOLVED] Does not compile on Lua 5.2.x and 5.4.0-5.4.2

**Description:** `lua_rotate` and `lua_closeslot` were used on versions that lack them.
**Cause:** Version flags too broad.
**Suggested Solution:** Use the per-version headers from `luaFactory/`.
**Applied Solution:** C-010.

---

## I-002 · 2026-12-02T21:56:19-08:00 · [RESOLVED] `pulltable()` corrupts memory on deeply nested tables

**Description:** AddressSanitizer reports a heap buffer overflow for a table nested 45 levels deep; 15 levels is fine.
**Cause:** Nested copies pushed values without reserving stack space.
**Suggested Solution:** Reserve the space first.
**Applied Solution:** C-012.

---

## I-001 · 2026-12-02T21:56:19-08:00 · [RESOLVED] `xmove()` shares memory between separate Lua states

**Description:** A string moved to another state was read after the first state was closed (AddressSanitizer: heap use after free).
**Cause:** `lua_xmove` only works between threads of one state. Every `factory` object is its own state.
**Suggested Solution:** Copy the values.
**Applied Solution:** C-011.

---

