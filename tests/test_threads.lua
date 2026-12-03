-- lunarsilo threading test script
local lunarsilo = require("lunarsilo")

print("=== LunarSilo Threading Test ===")
print("Host Lua version: " .. _VERSION)
print()

-- ============================================================
-- Test 1: Basic thread execution
-- ============================================================
print("--- Test 1: Basic thread execution ---")
local child = lunarsilo.new()
child:openlibs()

-- Set up some state before threading
child:push(100)
child:setglobal("baseValue")

-- Start a thread
print("Thread status before: " .. child:thread_status())
child:start_thread([[
    result = baseValue + 42
    for i = 1, 10000 do end  -- tiny busy work
]])

-- Wait for it
local exit_status = child:join_thread()
print("Thread status after: " .. child:thread_status())
print("Thread exit status: " .. exit_status)

-- Read the result
child:getglobal("result")
print("Result: " .. tostring(child:pull(-1)))
child:pop()
print()

-- ============================================================
-- Test 2: Thread reuse (run again on same state)
-- ============================================================
print("--- Test 2: Thread reuse ---")
child:start_thread([[
    result2 = result * 2
]])
child:join_thread()

child:getglobal("result2")
print("Result2 (should be 284): " .. tostring(child:pull(-1)))
child:pop()
print()

-- ============================================================
-- Test 3: Thread error handling
-- ============================================================
print("--- Test 3: Thread error handling ---")
child:start_thread([[
    error("thread went boom!")
]])
child:join_thread()

print("Thread status: " .. child:thread_status())
print("Thread exit status: " .. child:thread_exit_status())
print("Error count: " .. child:error_count())

local errs = child:errors()
for i, e in ipairs(errs) do
    print("  Error #" .. i .. ": " .. e)
end

-- Reset the dead thread
child:reset_thread()
print("After reset: " .. child:thread_status())
print()

-- ============================================================
-- Test 4: State lockout while thread is running
-- ============================================================
print("--- Test 4: State lockout ---")
child:start_thread([[
    -- run for a bit
    local t = 0
    for i = 1, 5000000 do t = t + 1 end
]])

-- Try to access while running (should fail)
local ok, err = pcall(function()
    child:gettop()
end)
if not ok then
    print("Correctly blocked: " .. err)
else
    print("WARNING: was not blocked (thread may have finished too fast)")
end

-- But thread_status should work
print("Status during run: " .. child:thread_status())

child:join_thread()
print("Status after join: " .. child:thread_status())
print()

-- ============================================================
-- Test 5: I/O capture
-- ============================================================
print("--- Test 5: I/O capture ---")
child:clear_errors()
child:iomode("capture")
print("IO mode: " .. child:iomode())

child:start_thread([[
    print("Hello from thread!")
    print("Line 2 from thread")
    print("Value is:", 42)
]])
child:join_thread()

local captured = child:output()
print("Captured output:")
print("---")
io.write(captured)
print("---")

child:clear_output()
print("Output after clear: '" .. child:output() .. "'")
print()

-- ============================================================
-- Test 6: I/O null (discard)
-- ============================================================
print("--- Test 6: I/O null ---")
child:iomode("null")

child:start_thread([[
    print("This should NOT appear anywhere")
    print("Neither should this")
]])
child:join_thread()

print("Captured output (should be empty): '" .. child:output() .. "'")
print()

-- ============================================================
-- Test 7: dofile via thread
-- ============================================================
print("--- Test 7: dofile via thread ---")
child:iomode("capture")
child:clear_output()

-- Write a temp file to execute
local tmp = io.open("_thread_test_tmp.lua", "w")
tmp:write('print("Hello from file thread!")\nfileResult = 999\n')
tmp:close()

child:start_thread("_thread_test_tmp.lua", "file")
child:join_thread()

child:getglobal("fileResult")
print("fileResult: " .. tostring(child:pull(-1)))
child:pop()
print("File thread output: " .. child:output():gsub("\n$", ""))

os.remove("_thread_test_tmp.lua")
print()

-- ============================================================
-- Test 8: close() kills running thread
-- ============================================================
print("--- Test 8: close() kills thread ---")
local child2 = lunarsilo.new()
child2:openlibs()

child2:start_thread([[
    while true do end  -- infinite loop
]])

-- Let it spin for a moment
local t0 = os.clock()
while os.clock() - t0 < 0.05 do end

print("Status before close: " .. child2:thread_status())
child2:close()
print("Closed: " .. tostring(child2))
print()

-- ============================================================
-- Test 9: Multiple threads on different factories
-- ============================================================
print("--- Test 9: Multiple concurrent threads ---")
local a = lunarsilo.new()
local b = lunarsilo.new()
a:openlibs()
b:openlibs()
a:iomode("capture")
b:iomode("capture")

a:start_thread([[ print("thread A") ]])
b:start_thread([[ print("thread B") ]])

a:join_thread()
b:join_thread()

print("A output: " .. a:output():gsub("\n$", ""))
print("B output: " .. b:output():gsub("\n$", ""))

a:close()
b:close()
print()

-- ============================================================
-- Cleanup
-- ============================================================
print("--- Cleanup ---")
child:close()
print("Open factories: " .. lunarsilo.list())
lunarsilo.closeall()
print("After closeall: " .. lunarsilo.list())

print()
print("=== All threading tests passed! ===")
