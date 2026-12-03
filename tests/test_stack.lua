-- test_stack.lua - Misusing a satellite's stack must raise an error, never damage memory or end the process

local H = require('harness')
local lunarsilo = require('lunarsilo')

local unpack = table.unpack or unpack

H.section("Stack Safety")

-- name, function, true if it must raise an error
local cases = {
    {"pop on an empty stack",            function(s) s:pop() end, true},
    {"pop more than there is",           function(s) s:push(1) s:pop(2) end, true},
    {"pop a negative count",             function(s) s:push(1) s:pop(-1) end, true},
    {"settop below the bottom",          function(s) s:settop(-50) end, true},
    {"settop beyond the limit",          function(s) s:settop(100000000) end, true},
    {"remove from an empty stack",       function(s) s:remove(-1) end, true},
    {"insert at an invalid position",    function(s) s:insert(5) end, true},
    {"replace on an empty stack",        function(s) s:replace(1) end, true},
    {"setglobal on an empty stack",      function(s) s:setglobal("x") end, true},
    {"setfield on an empty stack",       function(s) s:setfield(-2, "x") end, true},
    {"settable on an empty stack",       function(s) s:settable(1) end, true},
    {"concat more than there is",        function(s) s:concat(50) end, true},
    {"call more arguments than there are", function(s) s:call(5, 0) end, true},
    {"call with the largest integer",    function(s) s:getglobal("print") s:call(2147483647, 0) end, true},
    {"call with too many results",       function(s) s:getglobal("print") s:call(0, 100000) end, true},
    {"getfield on nil",                  function(s) s:pushnil() s:getfield(-1, "x") end, true},
    {"call a function that fails",       function(s) s:loadstring("error('boom')") s:call(0, 0) end, true},
    {"next on an empty stack",           function(s) s:next(1) end, true},
    {"rawset with a nil key",            function(s) s:newtable() s:pushnil() s:pushnil() s:rawset(1) end, true},
    {"typename of an invalid type",      function(s) s:typename(1000) end, true},
    {"read a position that isn't there", function(s) assert(s:pull(-99) == nil and s:type(-99) == lunarsilo.const.TNONE) end, false},
    {"pullpop a position that isn't there", function(s) s:push(1) assert(s:pullpop(-99) == nil and s:gettop() == 1) end, false},
    {"push 1000 values one by one",      function(s) for i = 1, 1000 do s:pushinteger(i) end assert(s:gettop() == 1000 and s:pull(1) == 1 and s:pull(1000) == 1000) end, false},
    {"push 200 values at once",          function(s) local t = {} for i = 1, 200 do t[i] = i end s:push(unpack(t)) assert(s:gettop() == 200 and s:pull(200) == 200) end, false},
}

for _, case in ipairs(cases) do
    local s = lunarsilo.new()
    s:openlibs()

    local ok, err = pcall(case[2], s)
    H.ok(case[1], ok == not case[3], tostring(err))

    -- The satellite must still work afterwards
    s:settop(0)
    s:dostring("check = 40 + 2")
    s:getglobal("check")
    if s:pull(-1) ~= 42 then H.ok(case[1] .. ": satellite still works", false) end
    s:close()
end

H.section("Self-referencing Tables")

do
    local s = lunarsilo.new()
    s:openlibs()

    s:dostring("T = {n = 1} T.me = T  shared = {} T.a = shared T.b = shared")
    s:getglobal("T")
    local t = s:pulltable(-1)
    H.ok("pulltable keeps loops and shared tables", t.me == t and t.a == t.b and t.n == 1)

    s:getglobal("_G")
    local g = s:pulltable(-1)
    H.ok("pulltable copies _G", g._G == g and g.T.n == 1)

    s:close()
end
