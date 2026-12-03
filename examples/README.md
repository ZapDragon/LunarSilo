# Examples

Run them with Lua 5.4: `lua examples/<name>.lua`. Each file says what to change first.

| File | What it shows | Also needs |
|---|---|---|
| `gtk_mandelbrot.lua` | a fractal you can zoom into, drawn by 16 satellites | LGI, liblunar |
| `gtk_workers.lua` | a window with a progress bar and a pool of workers | LGI |
| `watchdog.lua` | replacing satellites that crash or get stuck | liblunar |
| `downloads.lua` | several downloads and checksums at once | jhttp, liblunar |
| `speedup.lua` | how much faster your machine is with more satellites | liblunar |
