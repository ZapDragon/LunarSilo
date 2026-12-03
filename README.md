# LunarSilo

> Create isolated Lua states from Lua, and run them on their own OS threads.

## What it is
A C library for Lua 5.1 to 5.5. Each object it creates wraps a separate `lua_State` with its own memory and globals. You can run code in it directly or on its own thread, and copy values in and out.

## Purpose & scope
- Run several Lua scripts at the same time in one process.
- Keep untrusted or crash-prone scripts away from your main state's globals.

States never share Lua values: data is copied between them. Anything that belongs to the whole process is still shared, such as environment variables, the current directory and open files. C libraries loaded in several states must be thread-safe themselves.

## Features
- One OS thread per satellite: launch, join, reset, query status
- Copy values in and out with `set` and `get`, tables included
- Nearly all of the Lua C API, as `sat.lua_api`
- Captured output and error logs per satellite
- Choose which standard libraries a satellite gets
- Interactive prompt inside a satellite

## Install / Build
Needs [xmake](https://xmake.io) and a C compiler. Lua's source is downloaded if it's missing.
```
xmake f --lua_version=5.4.8 --build_lua=y
xmake
```
On Windows with MinGW, add `-p mingw` to the first command. The output is in `build/bin/548/`. To run the tests:
```
cd build/bin/548
./lua ../../../tests/run.lua
```

## Usage
```lua
local silo = require("lunarsilo")

local sat = silo.new("voyager")             -- the name is optional
sat:openlibs()
sat:set("package.path", package.path)
sat:set("job", {from = 1, to = 1000000})

-- Runs on its own OS thread, in its own Lua state
sat:launch([[
    sum = 0
    for i = job.from, job.to do sum = sum + i end
]])

-- ... the main state keeps working here ...

if sat:join() == 0 then
    print(sat:get("sum"))
end

sat:retire()
```

| Method | What it does |
|---|---|
| `set(path, value)`, `get(path)` | copy a global or field in or out |
| `openlibs()`, `openlib(name)` | load standard libraries |
| `dostring(code)`, `dofile(file)` | run code now, in the calling thread |
| `launch(code)`, `launch(file, "file")` | run code on the satellite's own thread |
| `join()`, `status()`, `exit_status()`, `reset()` | wait for, check, or recover the thread |
| `retire()` | close a satellite that isn't running |
| `detonate()` | stop its thread if needed, then close it |
| `errors()`, `error_count()`, `clear_errors()` | errors from its thread |
| `iomode(mode)`, `output()`, `clear_output()` | capture what it prints |
| `repl()` | interactive prompt inside it |
| `lua_api` | the Lua C API, for example `sat.lua_api:gettop()` |

While a thread runs, only `status`, `join`, `detonate` and the error and output methods work. `silo.constellation` holds all open satellites, and `silo.closeall()` closes them.

The names from before the rename, such as `start_thread` and `close`, still work.

## License
[MIT](LICENSE)
