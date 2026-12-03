-- Mission control: keeps satellites alive, whatever they do.
-- One behaves, one crashes, one gets stuck in an endless loop. Each is replaced when it fails. Needs liblunar.
--
--   lua examples/watchdog.lua
--
-- Things to try: write your own misbehaving satellite and add it to the list.

local silo = require("lunarsilo")
require("liblunar")

local programs = {
    steady = [[
        while true do
            satcom.send("alive")
            satcom.receive(0.3)                 -- sleeps, and would notice a message
        end
    ]],
    crasher = [[
        for i = 1, 4 do satcom.send("alive") satcom.receive(0.3) end
        error("out of fuel")
    ]],
    hanger = [[
        for i = 1, 3 do satcom.send("alive") satcom.receive(0.3) end
        while true do end                       -- stuck forever
    ]],
}

local PATIENCE = 1.5                            -- seconds without a sign of life before we step in

local start = os.get_time()
local fleet = {}

local function log(text, ...) print(("[%5.1fs] " .. text):format(os.get_time() - start, ...)) end

local function launch(name)
    local s = silo.new(name)
    s:openlibs()
    s:launch(programs[name])
    fleet[name] = {sat = s, seen = os.get_time()}
    log("%s launched", name)
end

for name in pairs(programs) do launch(name) end

while os.get_time() - start < 10 do
    for name, f in pairs(fleet) do
        while f.sat:receive(0) do f.seen = os.get_time() end

        if f.sat:status() == "dead" then
            log("%s crashed: %s", name, f.sat:errors()[1])
            f.sat:detonate()
            launch(name)
        elseif os.get_time() - f.seen > PATIENCE then
            log("%s stopped answering, detonating it", name)
            f.sat:detonate()
            launch(name)
        end
    end
    os.sleep(0.05)
end

for _, f in pairs(fleet) do f.sat:detonate() end
log("all satellites down, main state never blinked")
