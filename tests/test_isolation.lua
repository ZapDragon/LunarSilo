-- test_isolation.lua - Prove that lunarsilo states are truly isolated

local H = require('harness')
local lunarsilo = require('lunarsilo')


-- ===================================================================
H.section("Isolation: Global Namespace")
-- ===================================================================

do
    local a = lunarsilo.new()
    local b = lunarsilo.new()
    a:openlibs()
    b:openlibs()

    -- Set a global in A
    a:dostring("shared_name = 'only in A'")

    -- B should not see it
    b:getglobal("shared_name")
    H.ok("global from A not visible in B", b:isnil(-1))
    b:pop(1)

    -- Set same-named global in B with different value
    b:dostring("shared_name = 'only in B'")

    -- A should still have its own value
    a:getglobal("shared_name")
    H.ok("A retains its own value", a:tostring(-1) == "only in A")
    a:pop(1)

    a:close()
    b:close()
end


-- ===================================================================
H.section("Isolation: Stack Independence")
-- ===================================================================

do
    local a = lunarsilo.new()
    local b = lunarsilo.new()

    -- Push different amounts onto each stack
    a:pushinteger(1)
    a:pushinteger(2)
    a:pushinteger(3)

    b:pushstring("x")

    H.ok("A has 3 items", a:gettop() == 3)
    H.ok("B has 1 item", b:gettop() == 1)

    -- Modifying A's stack doesn't touch B
    a:pop(2)
    H.ok("A popped to 1", a:gettop() == 1)
    H.ok("B still has 1", b:gettop() == 1)

    a:close()
    b:close()
end


-- ===================================================================
H.section("Isolation: Library Loading")
-- ===================================================================

do
    local with_libs = lunarsilo.new()
    local without_libs = lunarsilo.new()

    with_libs:openlibs()

    -- State with libs can use standard library
    local status1 = with_libs:dostring("x = math.pi")
    H.ok("openlibs state has math", status1 == 0)

    -- State without libs cannot
    local status2 = without_libs:dostring("x = math.pi")
    H.ok("no-libs state lacks math", status2 ~= 0)

    -- Bare state doesn't even have print
    local status3 = without_libs:dostring("print('hi')")
    H.ok("no-libs state lacks print", status3 ~= 0)

    with_libs:close()
    without_libs:close()
end


-- ===================================================================
H.section("Isolation: Error Containment")
-- ===================================================================

do
    local crasher = lunarsilo.new()
    local bystander = lunarsilo.new()
    crasher:openlibs()
    bystander:openlibs()

    bystander:dostring("health = 'ok'")

    -- Crash one state's thread
    crasher:start_thread("error('catastrophic failure')")
    crasher:join_thread()

    H.ok("crasher is dead", crasher:thread_status() == "dead")

    -- Bystander is unaffected
    H.ok("bystander status idle", bystander:thread_status() == "idle")
    bystander:getglobal("health")
    H.ok("bystander data intact", bystander:tostring(-1) == "ok")
    bystander:pop(1)

    -- Bystander can still run threads
    bystander:start_thread("survivor = true")
    bystander:join_thread()
    bystander:getglobal("survivor")
    H.ok("bystander threads still work", bystander:toboolean(-1) == true)

    crasher:reset_thread()
    crasher:close()
    bystander:close()
end


-- ===================================================================
H.section("Isolation: Memory Independence")
-- ===================================================================

do
    -- Create many states, each with its own data, verify no cross-talk
    local NUM = 8
    local states = {}

    for i = 1, NUM do
        local s = lunarsilo.new()
        s:openlibs()
        s:dostring(string.format("my_id = %d", i))
        s:dostring(string.format("my_data = string.rep('x', %d)", i * 100))
        states[i] = s
    end

    -- Verify each state has its own data
    local all_correct = true
    for i = 1, NUM do
        states[i]:getglobal("my_id")
        local id = states[i]:tointeger(-1)
        states[i]:pop(1)

        states[i]:getglobal("my_data")
        local len = states[i]:rawlen(-1)
        states[i]:pop(1)

        if id ~= i or len ~= i * 100 then
            all_correct = false
        end
    end
    H.ok(NUM .. " states each have correct data", all_correct)

    -- Close half, verify the rest
    for i = 1, NUM / 2 do
        states[i]:close()
    end

    local survivors_ok = true
    for i = NUM / 2 + 1, NUM do
        states[i]:getglobal("my_id")
        if states[i]:tointeger(-1) ~= i then survivors_ok = false end
        states[i]:pop(1)
    end
    H.ok("surviving states unaffected by closes", survivors_ok)

    for i = NUM / 2 + 1, NUM do
        states[i]:close()
    end
end


-- ===================================================================
H.section("Isolation: Concurrent Mutation")
-- ===================================================================

do
    -- 4 states all modify a same-named global concurrently
    -- Each should end up with its own value, not corrupted by others
    local NUM = 4
    local states = {}

    for i = 1, NUM do
        local s = lunarsilo.new()
        s:openlibs()
        states[i] = s

        s:start_thread(string.format([[
            counter = 0
            for j = 1, 10000 do
                counter = counter + %d
            end
        ]], i))
    end

    -- Join all
    local all_correct = true
    for i = 1, NUM do
        states[i]:join_thread()
        states[i]:getglobal("counter")
        local val = states[i]:tointeger(-1)
        states[i]:pop(1)

        if val ~= i * 10000 then
            all_correct = false
            H.ok("concurrent state " .. i, false,
                "expected " .. tostring(i * 10000) .. " got " .. tostring(val))
        end
    end
    if all_correct then
        H.ok("4 concurrent states, no cross-talk", true)
    end

    for _, s in ipairs(states) do s:close() end
end
