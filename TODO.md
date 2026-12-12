# TODO

<!-- Open, committed tasks only. Newest first. Each has a T-id + timestamp.
       Done      -> remove from here; record as a C-entry in CHANGES (cite the T-id).
       Abandoned -> if it touched code, note in CHANGES ("dropped T-### — reason");
                    else demote to ROADMAP's DEPRECATED. A T-id never just vanishes.
     Defects go to ISSUES.md, not here (they may later spawn a task here).
     Next id = highest T ever used + 1, never reused. -->

- **T-005** · 2026-12-12T10:39:19-08:00 · **[RESOLVED]** 290/290 on 2026-12-12, from a fresh clone; no code change needed. Test-build against Lua 5.1.5 on Debian 13 x86_64 (glibc) with the shared xmake rules, which replaced `--lua_version=all` (C-019): the production bot runs it. An earlier 5.1.5 build from 2026-12-03 is in `build/bin/515/`; what the bot, which is off site, actually runs is not known here. Other versions and platforms are out of scope for now.
- **T-004** · 2026-12-11T07:57:49-08:00 · **[RESOLVED, C-019]** Output dir `build/bin/<ver>/` has no platform in it: Windows and Linux builds share `build/bin/548/`. Move to `build/<os>-<libc>_<arch>/<lua_ver>/` as in liblunar. Built and tested on Alpine musl x86_64 2026-12-11 (290/290).
- **T-003** · 2026-12-02T21:56:19-08:00 · **[RESOLVED, C-019]** Add Lua 5.5.1 to the version list in `xmake.lua` (it ends at 5.5.0).
