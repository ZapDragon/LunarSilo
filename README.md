# LunarSilo

> Create isolated Lua states from Lua, and run them on their own OS threads.

## What it is
A C library for Lua 5.1 to 5.5. Each object it creates wraps a separate `lua_State` with its own memory and globals. You can run code in it directly or on its own thread, and copy values in and out.

The module is currently named `factory`.

## Purpose & scope
- Run several Lua scripts at the same time in one process.
- Keep untrusted or crash-prone scripts away from your main state's globals.

States never share Lua values: data is copied between them. Anything that belongs to the whole process is still shared, such as environment variables, the current directory and open files. C libraries loaded in several states must be thread-safe themselves.

## Features
- One OS thread per state: start, join, reset, query status
- Copy values between states: `push`, `pull`, `pullpop`, `pulltable`, `xmove`
- Nearly all of the Lua C API as methods
- Captured output and error logs per state
- Choose which standard libraries a state gets
- Interactive prompt inside a state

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
local factory = require("factory")

local sat = factory.new()
sat:openlibs()

-- Runs on its own OS thread, in its own Lua state
sat:start_thread([[
    local sum = 0
    for i = 1, 1e6 do sum = sum + i end
    result = sum
]])

-- ... the main state keeps working here ...

if sat:join_thread() == 0 then
    sat:getglobal("result")
    print(sat:pull(-1))
end

sat:close()
```

## License
[MIT](LICENSE)
