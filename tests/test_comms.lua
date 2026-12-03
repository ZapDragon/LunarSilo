-- test_comms.lua - Messages between running satellites and the main state

local H = require('harness')
local lunarsilo = require('lunarsilo')

local function sat(name)
    local s = lunarsilo.new(name)
    s:openlibs()
    return s
end

H.section("Messages: main <-> running satellite")

do
    local s = sat()
    s:launch([[
        while true do
            local cmd, a = satcom.receive()
            if cmd == "quit" then break end
            satcom.send("echo", cmd, a)
        end
        satcom.send("bye")
    ]])

    s:send("hello", 5)
    local tag, cmd, a = s:receive(5)
    H.ok("round trip while running", s:status() == "running" and tag == "echo" and cmd == "hello" and a == 5)

    local t = {n = 1, list = {1, 2, 3}, text = "nul\0byte", deep = {{{"x"}}}, [true] = false, f = 1.5}
    t.me = t
    t.again = t.list
    s:send(t)
    local _, r = s:receive(5)
    H.ok("tables arrive as copies", r ~= t and r.list[3] == 3 and r.text == "nul\0byte" and r.deep[1][1][1] == "x" and r[true] == false and r.f == 1.5)
    H.ok("loops and shared tables are kept", r.me == r and r.again == r.list)

    local big = ("x"):rep(5 * 1024 * 1024)
    s:send(big)
    H.ok("5 MB string", select(2, s:receive(10)) == big)

    H.ok("functions are refused", not pcall(s.send, s, print) and not pcall(s.send, s, {f = print}))
    H.ok("a nil message is refused", not pcall(s.send, s, nil) and not pcall(s.send, s))

    for i = 1, 5000 do s:send("n", i) end
    local ordered = true
    for i = 1, 5000 do local _, _, n = s:receive(10) if n ~= i then ordered = false break end end
    H.ok("5000 messages arrive in order", ordered)

    H.ok("receive(0) does not wait", s:receive(0) == nil)
    s:send("quit")
    H.ok("messages sent before the end are not lost", s:receive(5) == "bye")
    H.ok("receive() returns nil once the satellite has ended", s:receive() == nil)
    s:join()
    H.ok("ended normally", s:status() == "idle", s:errors()[1])
    s:retire()
end

H.section("Messages: stopping")

do
    local s = sat()
    s:launch("satcom.receive()")
    s:detonate()
    H.ok("detonate ends a satellite that waits for a message", true)

    s = sat()
    s:launch("satcom.channel('nobody sends here'):receive()")
    s:detonate()
    H.ok("detonate ends a satellite that waits on a channel", true)

    s = sat()
    H.ok("dostring cannot wait for itself", s:dostring("got = satcom.receive()") == 0 and s:get("got") == nil)
    s:dostring("satcom.send('from dostring')")
    H.ok("dostring can send", s:receive(0) == "from dostring")
    H.ok("values arrive before launch, too", (function()
        s:send("early")
        s:launch("early = satcom.receive()")
        s:join()
        return s:get("early") == "early"
    end)())
    s:launch("error('boom')")
    H.ok("receive() returns nil when the satellite crashes", s:receive() == nil)
    s:detonate()
end

H.section("Channels: a pool of workers")

do
    local jobs, results = lunarsilo.channel("test.jobs"), lunarsilo.channel("test.results")

    local workers = {}
    for i = 1, 8 do
        workers[i] = sat("worker" .. i)
        workers[i]:set("id", i)
        workers[i]:launch([[
            local jobs, results = satcom.channel("test.jobs"), satcom.channel("test.results")
            while true do
                local job = jobs:receive()
                if job == "stop" then break end
                local sum = 0
                for n = 1, job.n do sum = sum + n end
                results:send({job = job.id, sum = sum, worker = id})
            end
        ]])
    end

    for i = 1, 2000 do jobs:send({id = i, n = 100 + i}) end

    local seen, correct, used = {}, true, {}
    for _ = 1, 2000 do
        local r = results:receive(20)
        if not r or seen[r.job] or r.sum ~= (100 + r.job) * (101 + r.job) / 2 then correct = false break end
        seen[r.job] = true
        used[r.worker] = true
    end
    local n = 0
    for _ in pairs(used) do n = n + 1 end

    H.ok("2000 jobs, each done exactly once", correct)
    H.ok("several workers took part", n > 1, n .. " of 8")

    for _ = 1, 8 do jobs:send("stop") end
    local clean = true
    for _, w in ipairs(workers) do w:join() clean = clean and w:status() == "idle" w:retire() end
    H.ok("all workers stopped cleanly", clean)
    H.ok("queues are empty", jobs:count() == 0 and results:count() == 0)
    H.ok("the same name is the same channel", tostring(jobs) == "Channel 'test.jobs'")
end
