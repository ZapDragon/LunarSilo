-- test_transfer.lua - Cross-state data transfer: push, pull, pullpop, pulltable

local H = require('harness')
local lunarsilo = require('lunarsilo')


-- ===================================================================
H.section("Transfer: Host to Child (push)")
-- ===================================================================

do
    local s = lunarsilo.new()

    -- push nil
    s:pushnil()
    H.ok("push nil to child", s:isnil(-1))

    -- push boolean
    s:pushboolean(true)
    H.ok("push boolean to child", s:toboolean(-1) == true)

    -- push integer
    s:pushinteger(12345)
    H.ok("push integer to child", s:tointeger(-1) == 12345)

    -- push number
    s:pushnumber(2.718281828)
    H.ok("push float to child", math.abs(s:tonumber(-1) - 2.718281828) < 1e-9)

    -- push string
    s:pushstring("transferred!")
    H.ok("push string to child", s:tostring(-1) == "transferred!")

    -- push empty string
    s:pushstring("")
    H.ok("push empty string", s:tostring(-1) == "" and s:rawlen(-1) == 0)

    -- push string with embedded nuls
    s:pushstring("ab\0cd")
    H.ok("push string with nul bytes", s:rawlen(-1) == 5)

    H.ok("gettop after 7 pushes", s:gettop() == 7)
    s:close()
end


-- ===================================================================
H.section("Transfer: Child to Host (pull)")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Set up values in child state
    s:dostring("result_num = 3.14")
    s:dostring("result_str = 'from child'")
    s:dostring("result_bool = true")
    s:dostring("result_int = 777")

    -- Pull number
    s:getglobal("result_num")
    local n = s:tonumber(-1)
    H.ok("pull number from child", math.abs(n - 3.14) < 1e-10, tostring(n))

    -- Pull string
    s:getglobal("result_str")
    H.ok("pull string from child", s:tostring(-1) == "from child")

    -- Pull boolean
    s:getglobal("result_bool")
    H.ok("pull boolean from child", s:toboolean(-1) == true)

    -- Pull integer
    s:getglobal("result_int")
    H.ok("pull integer from child", s:tointeger(-1) == 777)

    s:close()
end


-- ===================================================================
H.section("Transfer: pulltable")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Simple flat table
    s:dostring([[
        flat = {
            name = "test",
            value = 42,
            flag = true,
        }
    ]])
    s:getglobal("flat")
    local flat = s:pulltable(-1)
    s:pop(1)

    H.ok("pulltable returns a table", type(flat) == "table")
    H.ok("pulltable string field", flat.name == "test")
    H.ok("pulltable number field", flat.value == 42)
    H.ok("pulltable boolean field", flat.flag == true)

    -- Nested table
    s:dostring([[
        nested = {
            level1 = {
                level2 = {
                    deep = "found it"
                }
            },
            items = {10, 20, 30}
        }
    ]])
    s:getglobal("nested")
    local nested = s:pulltable(-1)
    s:pop(1)

    H.ok("pulltable nested access", nested.level1.level2.deep == "found it")
    H.ok("pulltable array element 1", nested.items[1] == 10)
    H.ok("pulltable array element 2", nested.items[2] == 20)
    H.ok("pulltable array element 3", nested.items[3] == 30)

    -- Empty table
    s:dostring("empty = {}")
    s:getglobal("empty")
    local empty = s:pulltable(-1)
    s:pop(1)

    H.ok("pulltable empty table", type(empty) == "table")
    H.ok("pulltable empty has no keys", next(empty) == nil)

    -- Mixed keys
    s:dostring([[
        mixed = { [1] = "one", [2] = "two", key = "val" }
    ]])
    s:getglobal("mixed")
    local mixed = s:pulltable(-1)
    s:pop(1)

    H.ok("pulltable integer key", mixed[1] == "one")
    H.ok("pulltable string key with int keys", mixed.key == "val")

    s:close()
end


-- ===================================================================
H.section("Transfer: Between Two States")
-- ===================================================================

do
    local a = lunarsilo.new()
    local b = lunarsilo.new()
    a:openlibs()
    b:openlibs()

    -- Compute in A, transfer result to B
    a:dostring("answer = 6 * 7")
    a:getglobal("answer")
    local val = a:tointeger(-1)
    a:pop(1)

    b:pushinteger(val)
    b:setglobal("received")
    b:dostring("result = received * 2")
    b:getglobal("result")

    H.ok("value flows A -> host -> B", b:tointeger(-1) == 84)

    a:close()
    b:close()
end

do
    local src = lunarsilo.new()
    local dst = lunarsilo.new()
    src:openlibs()
    dst:openlibs()

    -- Build a table in src, pull to host, then push elements to dst
    src:dostring([[
        data = { x = 100, y = 200, label = "point" }
    ]])
    src:getglobal("data")
    local data = src:pulltable(-1)
    src:pop(1)

    dst:pushinteger(data.x + data.y)
    dst:setglobal("sum")
    dst:pushstring(data.label)
    dst:setglobal("label")

    dst:getglobal("sum")
    dst:getglobal("label")
    H.ok("table transfer: sum correct", dst:tointeger(-2) == 300)
    H.ok("table transfer: label correct", dst:tostring(-1) == "point")

    src:close()
    dst:close()
end

H.section("Transfer: Child to Child (xmove)")

do
    local a = lunarsilo.new()
    local b = lunarsilo.new()
    a:openlibs()
    b:openlibs()

    -- The values must survive the source state: xmove copies, it never shares memory
    a:push("keep", ("text "):rep(20), 42)
    a:xmove(b, 2)
    H.ok("xmove pops only the moved values", a:gettop() == 1 and a:pull(1) == "keep")

    a:dostring("T = {1, {deep = 'x'}}")
    a:getglobal("T")
    a:xmove(b, 1)
    a:close()
    H.ok("xmove values survive closing the source", b:pull(1) == ("text "):rep(20) and b:pull(2) == 42)

    local t = b:pulltable(3)
    H.ok("xmove copies tables", t[1] == 1 and t[2].deep == "x")

    b:close()
end

do
    local a = lunarsilo.new()
    local b = lunarsilo.new()
    a:openlibs()

    a:push(1)
    a:getglobal("print")
    local moved, err = pcall(a.xmove, a, b, 2)
    H.ok("xmove rejects functions", not moved and err:find("cannot transfer function") ~= nil)
    H.ok("rejected xmove moves nothing", a:gettop() == 2 and b:gettop() == 0)
    H.ok("xmove rejects a count above the stack size", not pcall(a.xmove, a, b, 99))

    a:close()
    b:close()
end

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Deep enough to need more stack than Lua provides by default
    s:dostring("D = {} local p = D for i = 1, 45 do p.n = {} p = p.n end")
    s:getglobal("D")
    local t, depth = s:pulltable(-1), 0
    while type(t) == "table" do
        t = t.n
        depth = depth + 1
    end
    H.ok("pulltable copies deeply nested tables", depth == 46)

    s:close()
end
