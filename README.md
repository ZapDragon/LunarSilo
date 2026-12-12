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
- Messages between running satellites, and queues shared by all of them
- Nearly all of the Lua C API, as `sat.lua_api`
- Captured output and error logs per satellite
- Choose which standard libraries a satellite gets
- Interactive prompt inside a satellite

## Install / Build
Needs [xmake](https://xmake.io), a C compiler (on Windows MSYS2's UCRT64 GCC) and the shared Lua build rules
(`lua.lua`; set `LUA_XMAKE_RULES` to its path if it isn't found). Lua's source is downloaded if none is given.
```
xmake                                      # Lua 5.4
xmake f --lua_version=5.1 && xmake         # another version, one at a time
xmake run test
xmake install -o <prefix>                  # <prefix>/lib/lua/<version>/lunarsilo.<so|dll>
```
The output is in `build/<os>-<libc>_<arch>/<version>/`. `xmake f --help` lists the Lua options.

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
| `send(...)`, `receive(seconds)` | messages to and from a running satellite |
| `retire()` | close a satellite that isn't running |
| `detonate()` | stop its thread if needed, then close it |
| `errors()`, `error_count()`, `clear_errors()` | errors from its thread |
| `iomode(mode)`, `output()`, `clear_output()` | capture what it prints |
| `repl()` | interactive prompt inside it |
| `lua_api` | the Lua C API, for example `sat.lua_api:gettop()` |

While a thread runs, only `send`, `receive`, `status`, `join`, `detonate` and the error and output methods work. `silo.constellation` holds all open satellites, and `silo.closeall()` closes them.

The names from before the rename, such as `start_thread` and `close`, still work.

### Messages
Satellites have a global table `satcom` to talk to the rest of the program while they run.

```lua
sat:launch([=[
    local job = satcom.receive()              -- waits for a message
    satcom.send({result = job.n * 2})
]=])

sat:send({n = 21})
print(sat:receive(5).result)                  -- 42; waits up to 5 seconds

local jobs = silo.channel("jobs")             -- a queue any state can use by name
jobs:send("anything")                         -- in a satellite: satcom.channel("jobs"):receive()
```

Messages are copied, so states never share memory. They can hold anything but functions, userdata and threads, and the first value can't be `nil`. `receive()` waits, `receive(0)` only checks. It returns `nil` if there is nothing, or if the satellite has ended.

[`examples/gtk_workers.lua`](examples/gtk_workers.lua) runs a GTK window in one satellite and workers in others.

## License
[MIT](LICENSE)
