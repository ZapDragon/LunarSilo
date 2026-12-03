-- How much faster is your machine with more satellites? Same work, more and more of them. Needs liblunar.
--
--   lua examples/speedup.lua
--
-- Things to try: replace the work with something of your own.

local silo = require("lunarsilo")
require("liblunar")

local JOBS = 256

local jobs, results = silo.channel("speedup.jobs"), silo.channel("speedup.results")

local function run(count)
    local fleet = {}
    for i = 1, count do
        fleet[i] = silo.new()
        fleet[i]:openlibs()
        fleet[i]:launch([[
            require("liblunar")
            local jobs, results = satcom.channel("speedup.jobs"), satcom.channel("speedup.results")
            for job in function() return jobs:receive() end do
                if job == "stop" then break end
                local text = "satellite " .. job
                for _ = 1, 16000 do text = crypto.hash.sha256(text) end
                results:send(text)
            end
        ]])
    end

    local start = os.get_time()
    for i = 1, JOBS do jobs:send(i) end
    for _ = 1, JOBS do results:receive() end
    local time = os.get_time() - start

    for _ = 1, count do jobs:send("stop") end
    for _, s in ipairs(fleet) do s:join() s:retire() end
    return time
end

local one
for _, count in ipairs {1, 2, 4, 8, 16, 32} do
    local time = run(count)
    one = one or time
    print(("%2d satellites  %6.2f s  %5.1fx  %s"):format(count, time, one / time, ("#"):rep(math.floor(one / time + 0.5))))
end
