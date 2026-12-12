--
-- xmake.lua - LunarSilo: new Lua states ("satellites") on their own OS threads
--
--   xmake                        build (Lua 5.4 by default; see the shared options)
--   xmake run test               the test suite (tests/run.lua)
--   xmake install -o <prefix>    <prefix>/lib/lua/<ver>/lunarsilo.<so|dll>
--
-- Lua, platforms, output layout and the common options come from the shared rules:
-- #ProjectManagement/xmake/lua.lua (override the path with LUA_XMAKE_RULES).
--

set_project("lunarsilo")
set_version("0.1.0")
set_xmakever("2.8.0")

includes(os.getenv("LUA_XMAKE_RULES") or "../../../#ProjectManagement/xmake/lua.lua")
lua_project()

-- Listed explicitly, not globbed, so a work-in-progress file is never built by accident.
local SOURCES = {
    "silo_core.c", "silo_stack.c", "silo_access.c", "silo_push.c", "silo_table.c", "silo_call.c",
    "silo_debug.c", "silo_xfer.c", "silo_thread.c", "silo_io.c", "silo_openlib.c", "silo_repl.c",
    "silo_api.c", "silo_comms.c",
}

target("lunarsilo")
    add_rules("lua.module")
    set_warnings("allextra")
    set_optimize("faster")      -- -O2

    for _, f in ipairs(SOURCES) do add_files(path.join("src", f)) end
    add_headerfiles("src/*.h")
    add_includedirs("src")
    -- The helpers in lunarsilo.h are static, and no file uses them all
    add_cflags("-Wno-unused-function")

    if not is_plat("mingw") then add_syslinks("m", "dl", "pthread") end
target_end()

lua_tests("test", { dep = "lunarsilo", files = { "tests/run.lua" } })
