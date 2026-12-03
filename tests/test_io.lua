-- test_io.lua - IO modes (inherit, null, capture), output buffer, error log

local H = require('harness')
local lunarsilo = require('lunarsilo')


-- ===================================================================
H.section("IO: Capture Mode")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()
    s:iomode("capture")

    s:dostring("print('captured line 1')")
    s:dostring("print('captured line 2')")

    local out = s:output()
    H.ok("output() returns string", type(out) == "string")
    H.ok("output contains line 1", out:find("captured line 1") ~= nil)
    H.ok("output contains line 2", out:find("captured line 2") ~= nil)

    -- clear_output
    s:clear_output()
    H.ok("output empty after clear", s:output() == "")

    -- more output after clear
    s:dostring("print('after clear')")
    H.ok("output works after clear", s:output():find("after clear") ~= nil)

    s:close()
end


-- ===================================================================
H.section("IO: Null Mode")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()
    s:iomode("null")

    s:dostring("print('this should vanish')")
    s:dostring("print('this too')")

    -- Switch to capture to verify nothing leaked
    s:iomode("capture")
    s:dostring("print('only this')")

    local out = s:output()
    H.ok("null mode discards output", out:find("should vanish") == nil)
    H.ok("capture after null works", out:find("only this") ~= nil)

    s:close()
end


-- ===================================================================
H.section("IO: Mode Switching")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Start in capture
    s:iomode("capture")
    s:dostring("print('phase1')")
    local phase1 = s:output()
    H.ok("phase 1 captured", phase1:find("phase1") ~= nil)

    -- Switch to null
    s:iomode("null")
    s:dostring("print('phase2')")

    -- Switch back to capture
    s:clear_output()
    s:iomode("capture")
    s:dostring("print('phase3')")
    local phase3 = s:output()

    H.ok("phase 2 not in capture", phase3:find("phase2") == nil)
    H.ok("phase 3 captured", phase3:find("phase3") ~= nil)

    s:close()
end


-- ===================================================================
H.section("IO: Capture with Threads")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()
    s:iomode("capture")

    s:start_thread([[
        for i = 1, 5 do
            print("thread line " .. i)
        end
    ]])
    s:join_thread()

    local out = s:output()
    H.ok("thread output captured", out ~= nil and #out > 0)
    for i = 1, 5 do
        H.ok("thread line " .. i .. " present",
            out:find("thread line " .. i) ~= nil)
    end

    s:close()
end

do
    local s = lunarsilo.new()
    s:openlibs()
    s:iomode("capture")

    -- Thread that prints tab-separated values
    s:start_thread("print('a', 'b', 'c')")
    s:join_thread()

    local out = s:output()
    H.ok("multi-arg print uses tabs", out:find("a\tb\tc") ~= nil, out:gsub("\n", "\\n"))

    s:close()
end


-- ===================================================================
H.section("IO: Error Log")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    H.ok("initial error_count == 0", s:error_count() == 0)
    H.ok("initial errors() is empty", #s:errors() == 0)

    -- Trigger an error via thread
    s:start_thread("error('error one')")
    s:join_thread()

    H.ok("error_count after 1 error", s:error_count() == 1)

    local errs = s:errors()
    H.ok("errors()[1] contains message", errs[1]:find("error one") ~= nil)

    -- Reset and trigger another error
    s:reset_thread()
    s:start_thread("error('error two')")
    s:join_thread()

    H.ok("error_count accumulates", s:error_count() == 2)
    local errs2 = s:errors()
    H.ok("errors()[2] contains message", errs2[2]:find("error two") ~= nil)

    -- Clear
    s:clear_errors()
    H.ok("error_count after clear", s:error_count() == 0)
    H.ok("errors() empty after clear", #s:errors() == 0)

    s:reset_thread()
    s:close()
end


-- ===================================================================
H.section("IO: Thread Error + Output Combined")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()
    s:iomode("capture")

    -- Thread prints some output, then errors
    s:start_thread([[
        print("before crash")
        print("still going")
        error("kaboom")
    ]])
    s:join_thread()

    local out = s:output()
    H.ok("output captured before crash", out:find("before crash") ~= nil)
    H.ok("output captured up to crash", out:find("still going") ~= nil)

    H.ok("error logged from crash", s:error_count() == 1)
    H.ok("error contains message",
        s:errors()[1]:find("kaboom") ~= nil)

    H.ok("thread is dead", s:thread_status() == "dead")

    s:reset_thread()
    s:close()
end
