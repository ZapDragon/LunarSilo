-- Explore the Mandelbrot set, drawn by a swarm of satellites.
-- Left click zooms in, right click zooms out. Needs LGI and liblunar.
--
--   lua examples/gtk_mandelbrot.lua
--
-- Things to try: change WORKERS to 1 and watch the difference, raise DETAIL, or change the colors.

local silo = require("lunarsilo")

local WORKERS, WIDTH, HEIGHT, DETAIL = 16, 640, 400, 300

local AUTO = arg and arg[1] == "auto"

-- The window: collects finished rows and shows them as they arrive
local gui = silo.new("gui")
gui:openlibs()
gui:set("cfg", {w = WIDTH, h = HEIGHT, auto = AUTO})
gui:launch([[
    local lgi = require("lgi")
    local Gtk, GLib, GdkPixbuf = lgi.require("Gtk", "3.0"), lgi.GLib, lgi.GdkPixbuf
    local pixels = satcom.channel("mandelbrot.pixels")

    local image = Gtk.Image()
    local area = Gtk.EventBox { image }
    local window = Gtk.Window { title = "Mandelbrot", resizable = false, window_position = "CENTER", area }

    function area:on_button_press_event(event)
        local click = type(event.button) == "number" and event or event.button
        satcom.send({x = click.x, y = click.y, zoom = click.button == 1 and 0.4 or 2.5})
        return true
    end
    window.on_destroy = function() satcom.send("quit") Gtk.main_quit() end

    local black = ("\0"):rep(cfg.w * 3)
    local rows, frame = {}, 0
    for y = 1, cfg.h do rows[y] = black end

    GLib.timeout_add(GLib.PRIORITY_DEFAULT, 33, function()
        frame = satcom.receive(0) or frame

        local changed, row = false, pixels:receive(0)
        while row do
            if row.frame == frame then rows[row.y] = row.data changed = true end
            row = pixels:receive(0)
        end

        if changed or not image.pixbuf then
            local bytes = GLib.Bytes.new(table.concat(rows))
            image.pixbuf = GdkPixbuf.Pixbuf.new_from_bytes(bytes, "RGB", false, 8, cfg.w, cfg.h, cfg.w * 3)
        end
        return true
    end)

    if cfg.auto then GLib.timeout_add(GLib.PRIORITY_DEFAULT, 6000, function() window:destroy() return false end) end
    window:show_all()
    Gtk.main()
]])

-- The workers: each takes a row, calculates it, and sends the pixels straight to the window
local jobs = silo.channel("mandelbrot.jobs")
local workers = {}
for i = 1, WORKERS do
    workers[i] = silo.new("worker" .. i)
    workers[i]:openlibs()
    workers[i]:launch([[
        require("liblunar")
        local jobs, pixels = satcom.channel("mandelbrot.jobs"), satcom.channel("mandelbrot.pixels")

        local colors = {}
        for n = 0, 255 do
            local a = n / 255 * 6.28318
            colors[n] = string.char(math.floor(127 + 127 * math.sin(a * 3)), math.floor(127 + 127 * math.sin(a * 3 + 2)), math.floor(127 + 127 * math.sin(a * 3 + 4)))
        end

        for job in function() return jobs:receive() end do
            if job == "stop" then break end
            local line = string.newbuilder()
            local ci = job.cy + (job.y - job.h / 2) * job.scale
            for px = 1, job.w do
                local cr = job.cx + (px - job.w / 2) * job.scale
                local x, y, n = 0.0, 0.0, 0
                while n < job.detail do
                    local xx, yy = x * x, y * y
                    if xx + yy > 4 then break end
                    x, y, n = xx - yy + cr, 2 * x * y + ci, n + 1
                end
                line:append(n == job.detail and "\0\0\0" or colors[n * 7 % 256])
            end
            pixels:send({frame = job.frame, y = job.y, data = line:tostring()})
        end
    ]])
end

-- The main state: decides what to draw
local cx, cy, scale, frame = -0.6, 0, 3.2 / WIDTH, 0

local function draw()
    frame = frame + 1
    while jobs:receive(0) do end                            -- forget rows of the previous picture
    gui:send(frame)
    for y = 1, HEIGHT do
        jobs:send({frame = frame, y = y, w = WIDTH, h = HEIGHT, cx = cx, cy = cy, scale = scale, detail = DETAIL})
    end
end

draw()
while true do
    local event = gui:receive()
    if not event or event == "quit" then break end
    cx, cy = cx + (event.x - WIDTH / 2) * scale, cy + (event.y - HEIGHT / 2) * scale
    scale = scale * event.zoom
    draw()
end

while jobs:receive(0) do end
for _ = 1, WORKERS do jobs:send("stop") end
for _, w in ipairs(workers) do w:join() w:retire() end

gui:join()
local problem = gui:errors()[1]
gui:retire()
print(problem or ("drew %d pictures"):format(frame))
