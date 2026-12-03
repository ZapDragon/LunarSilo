-- run.lua - luaFactory test runner
--
-- Usage:
--   cd build/bin/548
--   ./lua.exe ../../../tests/run.lua
--
-- Or from repo root:
--   build/bin/548/lua.exe tests/run.lua

-- Resolve paths relative to this script
local script_dir = arg[0]:match("(.+)[/\\]") or "."
package.path = script_dir .. "/?.lua;" .. package.path
package.cpath = "./?.dll;./?.so;" .. package.cpath

-- Load framework
local H = require('harness')

-- Verify factory loads before running anything
local ok, factory = pcall(require, 'factory')
if not ok then
    print("")
    print("ERROR: Could not load factory module.")
    print("       " .. tostring(factory))
    print("")
    print("Make sure you run this from the build output directory:")
    print("  cd build/bin/548")
    print("  ./lua.exe ../../../tests/run.lua")
    print("")
    os.exit(1)
end

-- Header
H.header("luaFactory Test Suite")
print(string.format("  Lua:     %s (%s)",
    factory.const.VERSION, factory.const.RELEASE))
print(string.format("  Factory: %s", tostring(factory)))
print(string.format("  Platform: %s", jit and jit.os or (package.config:sub(1,1) == '\\' and 'Windows' or 'Unix')))

-- Test suites in execution order
local suites = {
    "test_core",
    "test_transfer",
    "test_threading",
    "test_io",
    "test_isolation",
    "test_showcase",
}

-- Run each suite
local t0 = os.clock()

for _, name in ipairs(suites) do
    local path = script_dir .. "/" .. name .. ".lua"
    local chunk, err = loadfile(path)
    if not chunk then
        H.section(name)
        H.ok("load " .. name, false, err)
    else
        local run_ok, run_err = pcall(chunk)
        if not run_ok then
            H.ok(name .. " completed without crash", false, tostring(run_err))
        end
    end

    -- Clean up any states left open between suites
    factory.closeall()
end

local elapsed = os.clock() - t0

-- Summary
print(string.format("\n  Completed in %.2fs", elapsed))
local passed = H.summary()
os.exit(passed and 0 or 1)
