-- harness.lua - Test framework for luaFactory
--
-- Provides ok/warn/section/summary for structured test output.
-- Shared instance across all test files via require caching.
--
-- Usage:
--   local H = require('harness')
--   H.section("My Tests")
--   H.ok("test name", expression)
--   H.ok("test name", expression, "extra detail")
--   H.warn("test name", "reason for warning")
--   H.summary()

local H = {}

local pass = 0
local fail = 0
local warns = 0
local total = 0
local failed_tests = {}

function H.header(title)
    print("")
    print(title)
    print(string.rep("=", 64))
end

function H.section(name)
    print(string.format("\n  [%s]", name))
end

function H.ok(label, expr, detail)
    total = total + 1
    local suffix = detail and ("  (" .. detail .. ")") or ""
    if expr then
        pass = pass + 1
        print(string.format("    %-52s PASS%s", label, suffix))
    else
        fail = fail + 1
        print(string.format("    %-52s FAIL%s", label, suffix))
        table.insert(failed_tests, label)
    end
end

function H.warn(label, msg)
    warns = warns + 1
    total = total + 1
    print(string.format("    %-52s WARN  (%s)", label, msg))
end

function H.summary()
    print("")
    print(string.rep("=", 64))
    if fail == 0 then
        print(string.format("  ALL PASSED: %d tests, %d warnings", pass, warns))
    else
        print(string.format("  %d passed, %d FAILED, %d warnings (%d total)",
            pass, fail, warns, total))
        print("")
        print("  Failed:")
        for _, name in ipairs(failed_tests) do
            print("    - " .. name)
        end
    end
    print(string.rep("=", 64))
    print("")
    return fail == 0
end

function H.counts()
    return pass, fail, warns, total
end

return H
