-- test_threading.lua - Thread lifecycle, concurrency, error handling, kill

local H = require('harness')
local lunarsilo = require('lunarsilo')


-- ===================================================================
H.section("Threading: Lifecycle")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    H.ok("initial thread_status == idle", s:thread_status() == "idle")
    H.ok("initial exit_status == 0", s:thread_exit_status() == 0)

    -- Start + join a trivial thread
    s:start_thread("x = 1 + 1")
    -- thread_state is set to RUNNING before the OS thread is created,
    -- so this should be "running" or already "idle" if it finished fast
    local st = s:thread_status()
    H.ok("status after start", st == "running" or st == "idle",
        "got: " .. st)

    local exit = s:join_thread()
    H.ok("join_thread returns exit status", exit == 0)
    H.ok("status after join == idle", s:thread_status() == "idle")
    H.ok("thread_exit_status == 0", s:thread_exit_status() == 0)

    s:close()
end


-- ===================================================================
H.section("Threading: Successful Execution")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Thread that does real work and stores a result
    s:start_thread([[
        total = 0
        for i = 1, 1000 do
            total = total + i
        end
    ]])
    s:join_thread()

    s:getglobal("total")
    H.ok("thread computed sum(1..1000)", s:tointeger(-1) == 500500)
    s:pop(1)

    H.ok("status idle after success", s:thread_status() == "idle")
    H.ok("exit_status 0 after success", s:thread_exit_status() == 0)

    s:close()
end


-- ===================================================================
H.section("Threading: Error Handling")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Thread that errors
    s:start_thread("error('thread went boom')")
    s:join_thread()

    H.ok("status dead after error", s:thread_status() == "dead")
    H.ok("exit_status non-0", s:thread_exit_status() ~= 0)

    -- Error log should have the message
    H.ok("error_count == 1", s:error_count() == 1)

    local errors = s:errors()
    H.ok("errors() returns table", type(errors) == "table")
    H.ok("error message captured",
        type(errors[1]) == "string" and errors[1]:find("thread went boom") ~= nil,
        tostring(errors[1]))

    -- Cannot use state while dead
    local ok_call = pcall(function() s:gettop() end)
    H.ok("operations blocked while dead", not ok_call)

    -- Reset brings it back to life
    s:reset_thread()
    H.ok("status idle after reset", s:thread_status() == "idle")
    H.ok("gettop works after reset", type(s:gettop()) == "number")

    -- Clear errors
    s:clear_errors()
    H.ok("error_count == 0 after clear", s:error_count() == 0)

    s:close()
end


-- ===================================================================
H.section("Threading: Sequential Reuse")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Run 5 threads in sequence on the same state
    for i = 1, 5 do
        s:dostring("counter = " .. tostring((i - 1) * 10))
        s:start_thread("counter = counter + 10")
        s:join_thread()
        s:getglobal("counter")
        local val = s:tointeger(-1)
        s:pop(1)
        H.ok("sequential thread " .. i .. " result", val == i * 10,
            "expected " .. tostring(i * 10) .. " got " .. tostring(val))
    end

    s:close()
end


-- ===================================================================
H.section("Threading: Concurrent States")
-- ===================================================================

do
    local NUM = 4
    local states = {}
    local ranges = {
        {     1,  250000 },
        { 250001, 500000 },
        { 500001, 750000 },
        { 750001, 1000000 },
    }

    -- Create states and start threads
    for i = 1, NUM do
        local s = lunarsilo.new()
        s:openlibs()
        states[i] = s

        local code = string.format([[
            local count = 0
            for n = %d, %d do
                if n > 1 then
                    local prime = true
                    for d = 2, math.floor(math.sqrt(n)) do
                        if n %% d == 0 then prime = false; break end
                    end
                    if prime then count = count + 1 end
                end
            end
            result = count
        ]], ranges[i][1], ranges[i][2])

        s:start_thread(code)
    end

    -- All should be running (or possibly already done)
    local any_ran = false
    for i = 1, NUM do
        local st = states[i]:thread_status()
        if st == "running" then any_ran = true end
    end

    -- Join all and collect results
    local total = 0
    for i = 1, NUM do
        states[i]:join_thread()
        states[i]:getglobal("result")
        local count = states[i]:tointeger(-1) or 0
        states[i]:pop(1)
        total = total + count

        H.ok("thread " .. i .. " completed idle",
            states[i]:thread_status() == "idle")
    end

    -- primes below 1,000,000 = 78498
    H.ok("total primes(1M) == 78498", total == 78498,
        "got " .. tostring(total))

    for _, s in ipairs(states) do s:close() end
end


-- ===================================================================
H.section("Threading: Kill via Close")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Start an infinite loop
    s:start_thread("while true do end")

    -- Briefly confirm it's running
    H.ok("runaway thread is running", s:thread_status() == "running")

    -- Close kills the thread via the kill hook
    s:close()
    H.ok("close on running thread doesn't hang", true)
    H.ok("state is closed", tostring(s) == "Satellite (closed)")
end

do
    -- Verify kill doesn't corrupt other states
    local clean = lunarsilo.new()
    clean:openlibs()
    clean:dostring("alive = true")
    clean:getglobal("alive")
    H.ok("other state unaffected after kill", clean:toboolean(-1) == true)
    clean:close()
end


-- ===================================================================
H.section("Threading: Error Recovery")
-- ===================================================================

do
    local s = lunarsilo.new()
    s:openlibs()

    -- First run: crashes
    s:start_thread("error('attempt 1 failed')")
    s:join_thread()
    H.ok("attempt 1: dead", s:thread_status() == "dead")
    H.ok("attempt 1: error logged", s:error_count() == 1)

    -- Reset and retry
    s:reset_thread()
    s:clear_errors()

    -- Second run: succeeds
    s:start_thread("recovery = 'success'")
    s:join_thread()
    H.ok("attempt 2: idle", s:thread_status() == "idle")
    H.ok("attempt 2: no errors", s:error_count() == 0)

    s:getglobal("recovery")
    H.ok("attempt 2: result available", s:tostring(-1) == "success")
    s:pop(1)

    s:close()
end
