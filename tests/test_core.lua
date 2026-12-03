-- test_core.lua - Lifecycle, stack operations, types, tables, constants, code execution

local H = require('harness')
local lunarsilo = require('lunarsilo')


-- ===================================================================
H.section("Core: Lifecycle")
-- ===================================================================

do
    local s = lunarsilo.new()
    H.ok("new() returns userdata", type(s) == "userdata")
    H.ok("tostring shows Satellite + pointer", tostring(s):match("^Satellite %(") ~= nil, tostring(s))
    H.ok("tostring includes stack count", tostring(s):match("%[stack: %d+%]") ~= nil)
    H.ok("fresh state gettop == 0", s:gettop() == 0)
    s:close()
    H.ok("tostring after close", tostring(s) == "Satellite (closed)")
end

do
    local s = lunarsilo.new()
    s:close()
    s:close()
    H.ok("double close doesn't crash", true)
end

do
    lunarsilo.closeall()
    local s1 = lunarsilo.new()
    local s2 = lunarsilo.new()
    H.ok("lunarsilo.list() tracks open states", lunarsilo.list() == 2, tostring(lunarsilo.list()))
    s1:close()
    H.ok("list decrements on close", lunarsilo.list() == 1)
    s2:close()
end

do
    lunarsilo.closeall()
    local s1 = lunarsilo.new()
    local s2 = lunarsilo.new()
    local s3 = lunarsilo.new()
    local closed = lunarsilo.closeall()
    H.ok("closeall returns count", closed == 3, tostring(closed))
    H.ok("list == 0 after closeall", lunarsilo.list() == 0)
end

do
    for i = 1, 20 do
        lunarsilo.new()
    end
    collectgarbage("collect")
    collectgarbage("collect")
    H.ok("GC of 20 unreferenced states", true)
    lunarsilo.closeall()
end


-- ===================================================================
H.section("Core: Stack Operations")
-- ===================================================================

do
    local s = lunarsilo.new()

    s:pushnil()
    H.ok("pushnil: gettop == 1", s:gettop() == 1)
    H.ok("pushnil: isnil", s:isnil(-1))

    s:pushboolean(true)
    H.ok("pushboolean(true)", s:toboolean(-1) == true)

    s:pushboolean(false)
    H.ok("pushboolean(false)", s:toboolean(-1) == false)

    s:pushnumber(3.14159)
    H.ok("pushnumber: tonumber", math.abs(s:tonumber(-1) - 3.14159) < 1e-10)

    s:pushinteger(42)
    H.ok("pushinteger: tointeger", s:tointeger(-1) == 42)

    s:pushstring("hello world")
    H.ok("pushstring: tostring", s:tostring(-1) == "hello world")

    H.ok("gettop after 6 pushes", s:gettop() == 6)

    -- pop
    s:pop(3)
    H.ok("pop(3): gettop == 3", s:gettop() == 3)

    -- settop
    s:settop(1)
    H.ok("settop(1): gettop == 1", s:gettop() == 1)
    H.ok("bottom element still nil", s:isnil(1))

    -- pushvalue
    s:pushstring("duplicate me")
    s:pushvalue(-1)
    H.ok("pushvalue: both slots match", s:tostring(-1) == s:tostring(-2))
    H.ok("pushvalue: gettop == 3", s:gettop() == 3)

    -- absindex
    s:settop(3)
    H.ok("absindex(-1) == gettop", s:absindex(-1) == s:gettop())
    H.ok("absindex(1) == 1", s:absindex(1) == 1)

    -- checkstack
    H.ok("checkstack(100)", s:checkstack(100))

    -- settop(0) clears
    s:settop(0)
    H.ok("settop(0) clears stack", s:gettop() == 0)

    s:close()
end


-- ===================================================================
H.section("Core: Type Checking")
-- ===================================================================

do
    local s = lunarsilo.new()

    s:pushnil()
    H.ok("isnil on nil", s:isnil(-1))
    H.ok("type() == TNIL", s:type(-1) == lunarsilo.const.TNIL)
    H.ok("typename(TNIL) == 'nil'", s:typename(lunarsilo.const.TNIL) == "nil")

    s:pushboolean(false)
    H.ok("isboolean on false", s:isboolean(-1))
    H.ok("type() == TBOOLEAN", s:type(-1) == lunarsilo.const.TBOOLEAN)

    s:pushnumber(0)
    H.ok("isnumber on 0", s:isnumber(-1))
    H.ok("type() == TNUMBER", s:type(-1) == lunarsilo.const.TNUMBER)

    s:pushstring("")
    H.ok("isstring on empty string", s:isstring(-1))
    H.ok("type() == TSTRING", s:type(-1) == lunarsilo.const.TSTRING)
    H.ok("rawlen of empty string == 0", s:rawlen(-1) == 0)

    s:pushstring("abc")
    H.ok("rawlen of 'abc' == 3", s:rawlen(-1) == 3)

    s:newtable()
    H.ok("istable on newtable", s:istable(-1))
    H.ok("type() == TTABLE", s:type(-1) == lunarsilo.const.TTABLE)

    -- isnone / isnoneornil on invalid index
    H.ok("isnone on invalid index", s:isnone(999))
    H.ok("isnoneornil on invalid index", s:isnoneornil(999))
    H.ok("isnoneornil on nil (index 1)", s:isnoneornil(1))
    H.ok("not isnoneornil on string", not s:isnoneornil(-2))

    -- typenameof
    H.ok("typenameof string", s:typenameof(-2) == "string")
    H.ok("typenameof table", s:typenameof(-1) == "table")

    s:close()
end


-- ===================================================================
H.section("Core: Table Operations")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- newtable + setfield/getfield
    s:newtable()
    H.ok("newtable: istable", s:istable(-1))

    s:pushstring("value_one")
    s:setfield(-2, "key1")

    s:getfield(-1, "key1")
    H.ok("setfield/getfield round-trip", s:tostring(-1) == "value_one")
    s:pop(1)

    -- rawseti/rawgeti
    s:pushstring("array_elem")
    s:rawseti(-2, 1)

    s:rawgeti(-1, 1)
    H.ok("rawseti/rawgeti round-trip", s:tostring(-1) == "array_elem")
    s:pop(1)

    H.ok("rawlen after array insert == 1", s:rawlen(-1) == 1)

    s:pop(1)

    -- setglobal / getglobal
    s:pushinteger(999)
    s:setglobal("test_global")
    s:getglobal("test_global")
    H.ok("setglobal/getglobal round-trip", s:tointeger(-1) == 999)
    s:pop(1)

    -- metatable
    s:newtable()
    s:newtable()
    s:pushstring("meta_value")
    s:setfield(-2, "__marker")
    s:setmetatable(-2)

    H.ok("getmetatable returns truthy (has mt)", s:getmetatable(-1))
    s:getfield(-1, "__marker")
    H.ok("metatable field round-trip", s:tostring(-1) == "meta_value")

    s:settop(0)
    s:close()
end


-- ===================================================================
H.section("Core: Constants")
-- ===================================================================

do
    H.ok("const table exists", type(lunarsilo.const) == "table")
    H.ok("VERSION is string", type(lunarsilo.const.VERSION) == "string")
    H.ok("RELEASE is string", type(lunarsilo.const.RELEASE) == "string")
    H.ok("VERSION_NUM is number", type(lunarsilo.const.VERSION_NUM) == "number")

    H.ok("TNIL == 0", lunarsilo.const.TNIL == 0)
    H.ok("TBOOLEAN == 1", lunarsilo.const.TBOOLEAN == 1)
    H.ok("TNUMBER == 3", lunarsilo.const.TNUMBER == 3)
    H.ok("TSTRING == 4", lunarsilo.const.TSTRING == 4)
    H.ok("TTABLE == 5", lunarsilo.const.TTABLE == 5)
    H.ok("TFUNCTION == 6", lunarsilo.const.TFUNCTION == 6)

    H.ok("REGISTRYINDEX is negative", lunarsilo.const.REGISTRYINDEX < 0)
    H.ok("MULTRET == -1", lunarsilo.const.MULTRET == -1)
    H.ok("OK == 0", lunarsilo.const.OK == 0)
end


-- ===================================================================
H.section("Core: Code Execution")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- dostring success
    local status = s:dostring("x = 40 + 2")
    H.ok("dostring returns 0 on success", status == 0)
    s:getglobal("x")
    H.ok("dostring sets global correctly", s:tointeger(-1) == 42)
    s:pop(1)

    -- dostring syntax error
    local status2 = s:dostring("if if if")
    H.ok("dostring returns non-0 on syntax error", status2 ~= 0)

    -- dostring runtime error
    local status3 = s:dostring("error('intentional')")
    H.ok("dostring returns non-0 on runtime error", status3 ~= 0)

    -- loadstring + pcall
    local lstatus = s:loadstring("return 7 * 6")
    H.ok("loadstring returns 0", lstatus == 0)
    H.ok("loadstring pushes a function", s:isfunction(-1))

    local pstatus = s:pcall(0, 1, 0)
    H.ok("pcall returns 0 on success", pstatus == 0)
    H.ok("pcall result == 42", s:tointeger(-1) == 42)
    s:pop(1)

    -- pcall with error
    s:loadstring("error('boom')")
    local estatus = s:pcall(0, 0, 0)
    H.ok("pcall catches runtime error", estatus ~= 0)
    H.ok("error message on stack", s:isstring(-1))
    H.ok("error message contains 'boom'", (s:tostring(-1) or ""):find("boom") ~= nil)
    s:pop(1)

    -- multiple dostrings build up state
    s:dostring("a = 10")
    s:dostring("b = 20")
    s:dostring("c = a + b")
    s:getglobal("c")
    H.ok("accumulated state across dostrings", s:tointeger(-1) == 30)
    s:pop(1)

    s:close()
end
