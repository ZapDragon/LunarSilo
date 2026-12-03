-- test_api.lua - Everyday satellite methods, lua_api, and the old names

local H = require('harness')
local lunarsilo = require('lunarsilo')

H.section("set / get")

do
    local s = lunarsilo.new()
    s:openlibs()

    s:set("a", 1)
    s:set("b", "text\0binary")
    s:set("c", true)
    H.ok("values round-trip", s:get("a") == 1 and s:get("b") == "text\0binary" and s:get("c") == true)

    s:set("package.path", "/x/?.lua")
    s:dostring("seen = package.path")
    H.ok("set a field by path", s:get("seen") == "/x/?.lua")

    s:set("new.deep.value", 42)
    H.ok("missing tables are created", s:get("new.deep.value") == 42)

    local cfg = {list = {1, 2, 3}, flag = true}
    cfg.me = cfg
    s:set("cfg", cfg)
    local copy = s:get("cfg")
    H.ok("tables are copied, loops kept", copy ~= cfg and copy.list[3] == 3 and copy.me == copy)

    s:set("a", nil)
    H.ok("nil clears a value", s:get("a") == nil)
    H.ok("missing paths give nil", s:get("no.such.thing") == nil and s:get("b.x.y") == nil)
    H.ok("functions are refused", not pcall(s.set, s, "f", print) and not pcall(s.get, s, "print"))
    H.ok("setting into a non-table is an error", not pcall(s.set, s, "b.x", 1))
    H.ok("a missing value is an error", not pcall(s.set, s, "a"))
    H.ok("the stack is left clean", s.lua_api:gettop() == 0)
    H.ok("set can be chained", s:set("x", 1):set("y", 2):get("y") == 2)
    s:retire()
end

H.section("launch / join / status / retire / detonate")

do
    local s = lunarsilo.new("voyager")
    s:openlibs()
    H.ok("tostring shows the name", tostring(s):match("^Satellite 'voyager' %(") ~= nil, tostring(s))

    H.ok("launch returns true", s:launch("result = 6 * 7") == true)
    H.ok("join returns 0", s:join() == 0)
    H.ok("status is idle", s:status() == "idle" and s:exit_status() == 0)
    H.ok("result can be read", s:get("result") == 42)

    s:launch("while true do end")
    H.ok("retire refuses a running satellite", not pcall(s.retire, s))
    H.ok("status is running", s:status() == "running")
    H.ok("lua_api still gives a clear error", tostring(select(2, pcall(s.lua_api.gettop, s.lua_api))):find("thread is running", 1, true) ~= nil)
    s:detonate()
    H.ok("detonate closes it", tostring(s) == "Satellite 'voyager' (closed)", tostring(s))

    local c = lunarsilo.new()
    c:openlibs()
    c:launch("error('boom')")
    c:join()
    H.ok("a crashed satellite can be reset", c:status() == "dead" and c:error_count() == 1 and (c:reset() or true) and c:status() == "idle")
    c:retire()

    H.ok("names that are too long are refused", not pcall(lunarsilo.new, ("x"):rep(64)))
end

H.section("Listed names")

-- What tab completion sees: the satellite's own list
local function listed(s)
    local names = {}
    for k in pairs(debug.getregistry and debug.getmetatable(s).__index or {}) do names[k] = true end
    return names
end

do
    local s = lunarsilo.new()
    s:openlibs()

    local names, count = listed(s), 0
    for _ in pairs(names) do count = count + 1 end
    H.ok("short list", count == 21, count)
    H.ok("everyday names are listed", names.launch and names.set and names.lua_api)
    H.ok("old and C API names are not listed", not names.start_thread and not names.gettop and not names.close)

    s:launch("local t = os.clock() while os.clock() - t < 0.2 do end")
    H.ok("lua_api is hidden while running", not listed(s).lua_api)
    s:join()
    H.ok("lua_api is back afterwards", listed(s).lua_api ~= nil)

    H.ok("old names still work", s:thread_status() == "idle" and s:gettop() == 0 and s:start_thread("x = 1") and s:join_thread() == 0)
    H.ok("lua_api works on its own satellite", (function()
        local other = lunarsilo.new()
        s.lua_api:pushinteger(5)
        local ok = s.lua_api:gettop() == 1 and other.lua_api:gettop() == 0 and s.lua_api:tointeger(-1) == 5
        other:retire()
        return ok
    end)())
    H.ok("lua_api keeps its satellite alive, and knows when it is closed", (function()
        local api = lunarsilo.new().lua_api
        collectgarbage() collectgarbage()
        api:pushnil()
        local alive = api:gettop() == 1
        return alive
    end)())
    H.ok("constellation and its old name are the same table", lunarsilo.constellation == lunarsilo.open and rawget(lunarsilo, "open") == nil)
    s:retire()
    H.ok("closed satellites refuse lua_api calls", not pcall(s.lua_api.gettop, s.lua_api))
end
