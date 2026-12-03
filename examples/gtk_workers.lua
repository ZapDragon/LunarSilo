-- A GTK window in one satellite, workers in others, and the main state in between.
-- The window stays responsive while the workers are busy.
--
--   lua examples/gtk_workers.lua            press Start, close the window to quit
--   lua examples/gtk_workers.lua auto       presses Start and closes itself

local silo = require("lunarsilo")

local WORKERS, JOBS = 4, 200

-- The window. Only this satellite may use LGI, and it is launched only once.
local gui = silo.new("gui")
gui:openlibs()
gui:set("AUTO", arg and arg[1] == "auto")
gui:launch([[
    local lgi = require("lgi")
    local Gtk, GLib = lgi.require("Gtk", "3.0"), lgi.GLib

    local bar = Gtk.ProgressBar { show_text = true, text = "Ready" }
    local button = Gtk.Button { label = "Start" }
    local window = Gtk.Window {
        title = "Satellites at work", default_width = 380, window_position = "CENTER",
        Gtk.Box { orientation = "VERTICAL", spacing = 10, margin = 16, bar, button }
    }

    button.on_clicked = function() button.sensitive = false satcom.send("start") end
    window.on_destroy = function() satcom.send("quit") Gtk.main_quit() end

    -- Messages from the main state, about 30 times a second
    GLib.timeout_add(GLib.PRIORITY_DEFAULT, 33, function()
        local msg = satcom.receive(0)
        while msg do
            bar.fraction = msg.done / msg.total
            bar.text = ("%d of %d jobs"):format(msg.done, msg.total)
            if msg.done == msg.total then
                button.sensitive = true
                if AUTO then GLib.timeout_add(GLib.PRIORITY_DEFAULT, 600, function() window:destroy() return false end) end
            end
            msg = satcom.receive(0)
        end
        return true
    end)

    window:show_all()
    if AUTO then button:clicked() end
    Gtk.main()
]])

-- The workers
local jobs, results = silo.channel("jobs"), silo.channel("results")
local workers = {}
for i = 1, WORKERS do
    workers[i] = silo.new("worker" .. i)
    workers[i]:openlibs()
    workers[i]:launch([[
        local jobs, results = satcom.channel("jobs"), satcom.channel("results")
        for n in function() return jobs:receive() end do
            if n == "stop" then break end
            local x = 0
            for i = 1, 3000000 do x = x + i % n end         -- pretend to be busy
            results:send(x)
        end
    ]])
end

-- The main state only passes messages around
local done = 0
while true do
    local event = gui:receive(0.02)
    if event == "start" then
        done = 0
        for i = 1, JOBS do jobs:send(i) end
    elseif event == "quit" or gui:status() ~= "running" then
        break
    end

    local before = done
    while results:receive(0) do done = done + 1 end
    if done ~= before then gui:send({done = done, total = JOBS}) end
end

while jobs:receive(0) do end                                -- drop what hasn't started
for _ = 1, WORKERS do jobs:send("stop") end
for _, w in ipairs(workers) do w:join() w:retire() end

gui:join()
local problem = gui:errors()[1]
gui:retire()
print(problem or ("done: %d of %d jobs"):format(done, JOBS))
