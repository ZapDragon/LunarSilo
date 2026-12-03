-- lunarsilo test script
local lunarsilo = require("lunarsilo")

print("=== LunarSilo Library Test ===")
print("Host Lua version: " .. _VERSION)
print("LunarSilo constants version: " .. lunarsilo.const.VERSION)
print()

-- Create a new child state
local child = lunarsilo.new()
print("Created: " .. tostring(child))

-- Open standard libraries in the child
child:openlibs()
print("Opened standard libraries in child state")
print()

-- === Stack manipulation ===
print("--- Stack manipulation ---")
print("Stack top (empty): " .. child:gettop())

child:pushinteger(42)
child:pushstring("hello from the other side")
child:pushboolean(true)
child:pushnil()
child:pushnumber(3.14)

print("Stack top (after pushes): " .. child:gettop())

-- Read values back
print("  [1] number?   " .. tostring(child:isnumber(1)) .. " -> " .. tostring(child:tonumber(1)))
print("  [2] string?   " .. tostring(child:isstring(2)) .. " -> " .. tostring(child:tostring(2)))
print("  [3] boolean?  " .. tostring(child:isboolean(3)) .. " -> " .. tostring(child:toboolean(3)))
print("  [4] nil?      " .. tostring(child:isnil(4)))
print("  [5] number?   " .. tostring(child:isnumber(5)) .. " -> " .. tostring(child:tonumber(5)))

-- Type names
for i = 1, child:gettop() do
    print("  [" .. i .. "] type = " .. child:typenameof(i))
end

-- Pop them all
child:settop(0)
print("Stack cleared: " .. child:gettop())
print()

-- === Execute code in the child state ===
print("--- Execute code in child ---")
local status, err = child:dostring([[
    x = 10 + 32
    greeting = "Hello from child state!"
    tbl = {1, 2, 3, "four", "five"}
]])
print("dostring status: " .. status .. (err and (" error: " .. err) or " (ok)"))

-- Read a global from the child
child:getglobal("x")
print("child.x = " .. tostring(child:pull(-1)))
child:pop()

child:getglobal("greeting")
print("child.greeting = " .. tostring(child:pull(-1)))
child:pop()

print()

-- === Push values from host into child globals ===
print("--- Push host values into child ---")
child:push(999)
child:setglobal("fromHost")

child:push("injected by host!")
child:setglobal("hostMessage")

local status2, err2 = child:dostring([[
    print("  child sees fromHost = " .. tostring(fromHost))
    print("  child sees hostMessage = " .. tostring(hostMessage))
]])
print("dostring status: " .. status2 .. (err2 and (" error: " .. err2) or " (ok)"))
print()

-- === Table manipulation in child ===
print("--- Table manipulation ---")
child:newtable()                    -- push new table
child:push("value_one")            -- push a value
child:setfield(-2, "key1")         -- tbl.key1 = "value_one"
child:push(42)
child:setfield(-2, "key2")         -- tbl.key2 = 42
child:setglobal("myTable")         -- _G.myTable = tbl

local status3, err3 = child:dostring([[
    print("  child myTable.key1 = " .. tostring(myTable.key1))
    print("  child myTable.key2 = " .. tostring(myTable.key2))
]])
print("dostring status: " .. status3 .. (err3 and (" error: " .. err3) or " (ok)"))
print()

-- === Error handling ===
print("--- Error handling ---")
local status4, err4 = child:dostring([[
    error("intentional error!")
]])
print("dostring status: " .. status4 .. " (expected non-zero)")
print("error message: " .. tostring(err4))
print()

-- === Multiple factories ===
print("--- Multiple factories ---")
local child2 = lunarsilo.new()
child2:openlibs()

child2:dostring([[ myVar = "I am child 2" ]])
child:dostring([[ myVar = "I am child 1" ]])

child:getglobal("myVar")
child2:getglobal("myVar")
print("child1.myVar = " .. tostring(child:pull(-1)))
print("child2.myVar = " .. tostring(child2:pull(-1)))
child:pop()
child2:pop()

print("Open factories: " .. lunarsilo.list())
print()

-- === Pull/Push convenience ===
print("--- pull/push convenience ---")
child:push(1, 2, 3, "four", true)
print("Pushed 5 values, stack: " .. child:gettop())
print("  pullpop top: " .. tostring(child:pullpop()))
print("  pullpop top: " .. tostring(child:pullpop()))
print("  pullpop top: " .. tostring(child:pullpop()))
print("  stack now: " .. child:gettop())
child:settop(0)
print()

-- === Constants ===
print("--- Constants ---")
print("TNIL      = " .. lunarsilo.const.TNIL)
print("TBOOLEAN  = " .. lunarsilo.const.TBOOLEAN)
print("TNUMBER   = " .. lunarsilo.const.TNUMBER)
print("TSTRING   = " .. lunarsilo.const.TSTRING)
print("TTABLE    = " .. lunarsilo.const.TTABLE)
print("MULTRET   = " .. lunarsilo.const.MULTRET)
print("VERSION   = " .. lunarsilo.const.VERSION)
print()

-- === Cleanup ===
print("--- Cleanup ---")
child2:close()
print("Closed child2: " .. tostring(child2))
child:close()
print("Closed child1: " .. tostring(child))
print("Open factories after close: " .. lunarsilo.list())
print()

print("=== All tests passed! ===")
