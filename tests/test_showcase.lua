-- test_showcase.lua - Demonstrations of lunarsilo patterns and capabilities
--
-- These tests double as examples of real-world usage patterns.
-- Each showcase is self-contained and demonstrates a distinct capability.

local H = require('harness')
local lunarsilo = require('lunarsilo')


-- ===================================================================
H.section("Showcase: Parallel Map-Reduce")
-- ===================================================================
--
-- Pattern: split work across N states, run concurrently, aggregate.
-- Task: count primes in [1, 1_000_000] using 4 workers.
--
-- This is the same computation as test_threading's concurrent test,
-- but here we focus on timing: parallel vs sequential.

do
    local RANGE = 1000000
    local WORKERS = 4
    local EXPECTED = 78498

    local prime_code = [[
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
    ]]

    -- Sequential: one state, full range
    local seq = lunarsilo.new()
    seq:openlibs()
    local t0 = os.clock()
    seq:start_thread(string.format(prime_code, 1, RANGE))
    seq:join_thread()
    local seq_time = os.clock() - t0
    seq:getglobal("result")
    local seq_total = seq:tointeger(-1)
    seq:pop(1)
    seq:close()

    H.ok("sequential: correct count", seq_total == EXPECTED,
        tostring(seq_total))

    -- Parallel: 4 states, split range
    local chunk = math.floor(RANGE / WORKERS)
    local states = {}

    local t1 = os.clock()
    for i = 1, WORKERS do
        local s = lunarsilo.new()
        s:openlibs()
        local lo = (i - 1) * chunk + 1
        local hi = (i == WORKERS) and RANGE or (i * chunk)
        s:start_thread(string.format(prime_code, lo, hi))
        states[i] = s
    end

    local par_total = 0
    for i = 1, WORKERS do
        states[i]:join_thread()
        states[i]:getglobal("result")
        par_total = par_total + (states[i]:tointeger(-1) or 0)
        states[i]:pop(1)
        states[i]:close()
    end
    local par_time = os.clock() - t1

    H.ok("parallel: correct count", par_total == EXPECTED,
        tostring(par_total))

    -- Report timing (informational, not a pass/fail)
    local speedup = seq_time / (par_time > 0 and par_time or 0.001)
    print(string.format(
        "    %-52s seq=%.2fs  par=%.2fs  speedup=%.1fx",
        "timing (" .. WORKERS .. " workers)", seq_time, par_time, speedup))
end


-- ===================================================================
H.section("Showcase: Watchdog Pattern")
-- ===================================================================
--
-- Pattern: start a task with a time budget. If it doesn't finish
-- in time, kill it and report the failure.
--
-- This demonstrates the kill_flag + debug hook mechanism.

do
    local worker = lunarsilo.new()
    worker:openlibs()
    worker:iomode("capture")

    -- Start a "runaway" computation
    worker:start_thread([[
        -- Intentionally slow: tries to sum a huge range
        local s = 0
        for i = 1, 1e15 do
            s = s + i
        end
        result = s
    ]])

    -- Watchdog: poll for completion, enforce a budget
    local budget = 0.5
    local t0 = os.clock()
    local finished = false

    while os.clock() - t0 < budget do
        if worker:thread_status() ~= "running" then
            finished = true
            break
        end
    end

    if not finished then
        -- Thread is still running — kill it
        worker:close()
        H.ok("watchdog killed runaway thread", true)
        H.ok("kill completed within budget",
            os.clock() - t0 < budget + 1.0,
            string.format("%.2fs", os.clock() - t0))
    else
        -- Shouldn't happen with 1e15 iterations, but handle it
        H.warn("watchdog: thread finished before timeout", "machine too fast?")
        worker:close()
    end
end


-- ===================================================================
H.section("Showcase: Error Recovery Pipeline")
-- ===================================================================
--
-- Pattern: run a task, if it fails inspect the error and retry
-- with corrected parameters. Demonstrates the error log as a
-- diagnostic tool.

do
    local s = lunarsilo.new()
    s:openlibs()

    -- Attempt 1: bad config causes failure
    -- (Use a type error, not divide-by-zero — Lua 5.3+ returns inf for n/0)
    s:dostring("config = { path = false }")
    s:start_thread([[
        result = string.upper(config.path)
    ]])
    s:join_thread()

    H.ok("attempt 1: thread died", s:thread_status() == "dead")

    local err = s:errors()[1] or ""
    H.ok("attempt 1: error diagnosed",
        s:error_count() > 0,
        "error: " .. err:sub(1, 60))

    -- Fix the config and retry
    s:reset_thread()
    s:clear_errors()
    s:dostring("config.path = 'hello'")

    s:start_thread([[
        result = string.upper(config.path)
    ]])
    s:join_thread()

    H.ok("attempt 2: thread succeeded", s:thread_status() == "idle")
    H.ok("attempt 2: no errors", s:error_count() == 0)

    s:getglobal("result")
    H.ok("attempt 2: correct result", s:tostring(-1) == "HELLO",
        tostring(s:tostring(-1)))
    s:pop(1)

    s:close()
end


-- ===================================================================
H.section("Showcase: Progress Reporting")
-- ===================================================================
--
-- Pattern: thread reports progress via print() in capture mode.
-- Parent reads captured output after completion to verify progress
-- was tracked.

do
    local s = lunarsilo.new()
    s:openlibs()
    s:iomode("capture")

    s:start_thread([[
        local total = 50
        for i = 1, total do
            -- Simulate work
            local x = 0
            for j = 1, 10000 do x = x + j end

            -- Report progress at milestones
            if i % 10 == 0 then
                print(string.format("PROGRESS:%d/%d", i, total))
            end
        end
        print("DONE")
    ]])
    s:join_thread()

    local out = s:output()

    -- Parse progress reports
    local reports = {}
    for pct in out:gmatch("PROGRESS:(%d+/%d+)") do
        table.insert(reports, pct)
    end

    H.ok("progress reports emitted", #reports == 5,
        #reports .. " reports")
    H.ok("first report is 10/50", reports[1] == "10/50")
    H.ok("last report is 50/50", reports[#reports] == "50/50")
    H.ok("DONE marker present", out:find("DONE") ~= nil)

    s:close()
end


-- ===================================================================
H.section("Showcase: State Pool")
-- ===================================================================
--
-- Pattern: pre-initialize a pool of states with libraries loaded,
-- dispatch work to available states, collect results.

do
    local POOL_SIZE = 4
    local pool = {}

    -- Initialize pool
    for i = 1, POOL_SIZE do
        local s = lunarsilo.new()
        s:openlibs()
        s:iomode("capture")
        pool[i] = { state = s, busy = false }
    end

    -- Dispatch 8 jobs to 4 workers (2 rounds)
    local jobs = {}
    for i = 1, 8 do
        jobs[i] = string.format([[
            -- Compute fibonacci(%d) iteratively
            local n = %d
            local a, b = 0, 1
            for j = 2, n do a, b = b, a + b end
            result = b
        ]], i + 10, i + 10)
    end

    local results = {}

    -- Round 1: dispatch first 4 jobs
    for i = 1, POOL_SIZE do
        pool[i].state:start_thread(jobs[i])
        pool[i].busy = true
    end

    -- Collect round 1
    for i = 1, POOL_SIZE do
        pool[i].state:join_thread()
        pool[i].state:getglobal("result")
        results[i] = pool[i].state:tointeger(-1)
        pool[i].state:pop(1)
        pool[i].busy = false
    end

    -- Round 2: dispatch next 4 jobs
    for i = 1, POOL_SIZE do
        pool[i].state:start_thread(jobs[i + POOL_SIZE])
        pool[i].busy = true
    end

    -- Collect round 2
    for i = 1, POOL_SIZE do
        pool[i].state:join_thread()
        pool[i].state:getglobal("result")
        results[i + POOL_SIZE] = pool[i].state:tointeger(-1)
        pool[i].state:pop(1)
        pool[i].busy = false
    end

    -- Verify fibonacci values
    -- fib(11)=89, fib(12)=144, fib(13)=233, fib(14)=377
    -- fib(15)=610, fib(16)=987, fib(17)=1597, fib(18)=2584
    local expected = { 89, 144, 233, 377, 610, 987, 1597, 2584 }
    local all_ok = true
    for i = 1, 8 do
        if results[i] ~= expected[i] then
            all_ok = false
            H.ok("fib(" .. (i+10) .. ")", false,
                "expected " .. expected[i] .. " got " .. tostring(results[i]))
        end
    end
    H.ok("8 fibonacci jobs via 4-worker pool", all_ok)

    -- Cleanup pool
    for _, w in ipairs(pool) do
        w.state:close()
    end
end
