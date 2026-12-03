--
-- xmake.lua - Build configuration for LunarSilo
--
-- Builds lunarsilo as a shared library (.so/.dll) against
-- one or more Lua versions. Lua sources are downloaded
-- and compiled automatically.
--
-- Usage:
--   xmake config --lua_version=5.4.8
--   xmake build
--
-- Build for multiple versions:
--   xmake config --lua_version=all
--   xmake build
--
-- Run 'xmake help' for full project-specific usage information.
--

set_project("LunarSilo")
set_version("0.1.0")
set_xmakever("2.7.0")

-- On Windows, prefer MinGW over MSVC
if is_host("windows") then
    set_toolchains("mingw")
end

-- Supported Lua versions
local LUA_VERSIONS = {
    "5.1.1", "5.1.2", "5.1.3", "5.1.4", "5.1.5",
    "5.2.0", "5.2.1", "5.2.2", "5.2.3", "5.2.4",
    "5.3.0", "5.3.1", "5.3.2", "5.3.3", "5.3.4", "5.3.5", "5.3.6",
    "5.4.0", "5.4.1", "5.4.2", "5.4.3", "5.4.4", "5.4.5", "5.4.6", "5.4.7", "5.4.8",
    "5.5.0",
}

-- =================================================================
-- User options
-- =================================================================

option("lua_version")
    set_default("5.4.8")
    set_showmenu(true)
    set_description("Lua version(s) to build against (e.g. 5.4.8, all, latest, 5.1.5,5.4.8)")
option_end()

option("lua_link")
    set_default("dynamic")
    set_showmenu(true)
    set_description("Link mode: 'dynamic' (needs lua shared lib) or 'static' (self-contained)")
option_end()

option("build_lua")
    set_default(false)
    set_showmenu(true)
    set_description("Also build the Lua interpreter and shared library")
option_end()

-- LunarSilo source files
local SILO_SOURCES = {
    "src/silo_core.c",
    "src/silo_stack.c",
    "src/silo_access.c",
    "src/silo_push.c",
    "src/silo_table.c",
    "src/silo_call.c",
    "src/silo_debug.c",
    "src/silo_xfer.c",
    "src/silo_thread.c",
    "src/silo_io.c",
    "src/silo_openlib.c",
    "src/silo_repl.c",
    "src/silo_api.c",
    "src/silo_comms.c",
}

-- =================================================================
-- Platform helpers
-- =================================================================

local function get_shared_ext()
    if is_host("windows") then return "dll" end
    return "so"
end

local function get_exe_ext()
    if is_host("windows") then return ".exe" end
    return ""
end

local function get_link_mode()
    return get_config("lua_link") or "dynamic"
end

-- "5.4.8" -> "548" (version directory name)
local function version_dir(version)
    return (version:gsub("%.", ""))
end

-- "5.4.8" -> "54" (standard lua library suffix)
local function version_suffix(version)
    local maj, min = version:match("(%d+)%.(%d+)")
    return maj .. min
end

-- =================================================================
-- Download Lua source and compile liblua.a
--
-- Returns a before_build handler. The returned function is called
-- directly by xmake, so it receives the sandbox environment where
-- os.mkdir, os.rm, os.isdir, os.runv, import() etc. are available.
-- =================================================================

local function make_lua_builder(version)
    return function(target)
        import("net.http")
        import("utils.archive")

        local srcdir = path.join("luaSrc", "lua-" .. version)
        local luasrc = path.join(srcdir, "src")
        local liblua = path.join(luasrc, "liblua.a")

        -- Download if missing (guards against parallel targets racing)
        if not os.isdir(srcdir) then
            local tarball = "lua-" .. version .. ".tar.gz"
            local url = "https://www.lua.org/ftp/" .. tarball
            local dlpath = path.join("luaSrc", tarball)

            os.mkdir("luaSrc")

            if not os.isfile(dlpath) and not os.isdir(srcdir) then
                print("downloading lua-%s ...", version)
                http.download(url, dlpath)
            end

            if os.isfile(dlpath) and not os.isdir(srcdir) then
                print("extracting lua-%s ...", version)
                archive.extract(dlpath, "luaSrc")
            end

            if os.isfile(dlpath) then
                os.rm(dlpath)
            end
        end

        -- Build liblua.a if missing
        if not os.isfile(liblua) then
            print("building liblua.a for %s ...", version)

            -- Collect .c files (skip lua.c and luac.c)
            local cfiles = {}
            for _, f in ipairs(os.files(path.join(luasrc, "*.c"))) do
                local base = path.filename(f)
                if base ~= "lua.c" and base ~= "luac.c" then
                    table.insert(cfiles, f)
                end
            end

            -- Use the same compiler xmake selected
            local cc = target:tool("cc") or "gcc"
            local ar = target:tool("ar") or "ar"

            -- Compile each file
            local objfiles = {}
            for _, f in ipairs(cfiles) do
                local obj = path.join(luasrc, path.basename(f) .. ".o")
                os.runv(cc, {"-O2", "-fPIC", "-c", "-o", obj, f, "-I" .. luasrc})
                table.insert(objfiles, obj)
            end

            -- Create static library
            local arargs = {"rcs", liblua}
            for _, obj in ipairs(objfiles) do
                table.insert(arargs, obj)
            end
            os.runv(ar, arargs)

            -- Clean up object files
            for _, obj in ipairs(objfiles) do
                os.rm(obj)
            end

            print("liblua.a ready for %s", version)
        end
    end
end

-- =================================================================
-- Lua shared library target (lua54.dll / liblua54.so)
-- =================================================================

function add_lua_shared_target(version)
    local safename = "lua_" .. version:gsub("%.", "_")
    local luasrcdir = path.join("luaSrc", "lua-" .. version, "src")
    local ext = get_shared_ext()
    local suffix = version_suffix(version)
    local outdir = path.join("build", "bin", version_dir(version))

    target(safename)
        set_kind("shared")
        set_targetdir(outdir)
        set_objectdir(path.join("build", "obj", "lua" .. version_dir(version) .. "_shared"))

        if is_host("windows") then
            set_filename("lua" .. suffix .. "." .. ext)
        else
            set_filename("liblua" .. suffix .. "." .. ext)
        end

        -- All Lua .c files except lua.c and luac.c
        add_files(path.join(luasrcdir, "*.c"))
        remove_files(path.join(luasrcdir, "lua.c"))
        remove_files(path.join(luasrcdir, "luac.c"))

        add_includedirs(luasrcdir)
        add_cflags("-O2", {force = true})

        if is_plat("linux") then
            add_syslinks("m", "dl")
            add_cflags("-fPIC", {force = true})
            add_defines("LUA_USE_LINUX")
        elseif is_plat("macosx") then
            add_defines("LUA_USE_MACOSX")
            add_cflags("-fPIC", {force = true})
        elseif is_plat("bsd") then
            add_syslinks("m")
            add_cflags("-fPIC", {force = true})
        elseif is_plat("windows", "mingw") then
            add_defines("LUA_BUILD_AS_DLL")
        end

        before_build(make_lua_builder(version))

    target_end()
end

-- =================================================================
-- Lua interpreter target (lua.exe / lua)
-- =================================================================

function add_lua_exe_target(version)
    local exename = "lua_exe_" .. version:gsub("%.", "_")
    local luasrcdir = path.join("luaSrc", "lua-" .. version, "src")
    local lua_shared_name = "lua_" .. version:gsub("%.", "_")
    local outdir = path.join("build", "bin", version_dir(version))

    target(exename)
        set_kind("binary")
        set_targetdir(outdir)
        set_objectdir(path.join("build", "obj", "lua" .. version_dir(version) .. "_exe"))
        set_filename("lua" .. get_exe_ext())

        -- Only compile lua.c (the interpreter main)
        add_files(path.join(luasrcdir, "lua.c"))
        add_includedirs(luasrcdir)
        add_cflags("-O2", {force = true})

        -- Link against the shared Lua library we built
        add_deps(lua_shared_name)

        if is_plat("linux") then
            add_syslinks("m", "dl", "readline")
            add_defines("LUA_USE_LINUX")
            add_cflags("-fPIC", {force = true})
        elseif is_plat("macosx") then
            add_syslinks("readline")
            add_defines("LUA_USE_MACOSX")
        elseif is_plat("bsd") then
            add_syslinks("m", "readline")
        elseif is_plat("windows", "mingw") then
            -- Link against the lua dll explicitly
            add_linkdirs(outdir)
            add_links("lua" .. version_suffix(version))
        end

        before_build(make_lua_builder(version))

    target_end()
end

-- =================================================================
-- LunarSilo shared library target
-- =================================================================

function add_silo_target(version)
    local safename = "lunarsilo_" .. version:gsub("%.", "_")
    local luasrcdir = path.join("luaSrc", "lua-" .. version, "src")
    local ext = get_shared_ext()
    local link_mode = get_link_mode()
    local lua_shared_name = "lua_" .. version:gsub("%.", "_")
    local outdir = path.join("build", "bin", version_dir(version))

    target(safename)
        set_kind("shared")
        set_targetdir(outdir)
        set_objectdir(path.join("build", "obj", "lunarsilo_" .. version_dir(version)))

        set_filename("lunarsilo." .. ext)

        -- Add all lunarsilo sources
        for _, src in ipairs(SILO_SOURCES) do
            add_files(src)
        end

        -- Include paths
        add_includedirs(luasrcdir)
        add_includedirs("src")

        -- Compiler flags
        add_cflags("-O2", "-Wall", "-Wextra", {force = true})

        -- Platform-specific settings
        if is_plat("linux") then
            add_syslinks("m", "dl", "pthread")
            add_cflags("-fPIC", {force = true})
        elseif is_plat("macosx") then
            add_syslinks("pthread")
            add_ldflags("-bundle", "-undefined dynamic_lookup", {force = true})
        elseif is_plat("bsd") then
            add_syslinks("m", "pthread")
            add_cflags("-fPIC", {force = true})
        elseif is_plat("windows", "mingw") then
            if link_mode == "static" then
                -- Static: link against liblua.a
                add_linkdirs(luasrcdir)
                add_links("lua")
            else
                -- Dynamic: build lua shared lib first, then link against it
                add_deps(lua_shared_name)
                add_linkdirs(outdir)
                add_links("lua" .. version_suffix(version))
            end
        end

        before_build(make_lua_builder(version))

    target_end()
end

-- =================================================================
-- Add targets for a given version
-- =================================================================

local function add_targets(version)
    local build_lua = get_config("build_lua")
    local link_mode = get_link_mode()

    -- On Windows dynamic mode, lunarsilo needs the lua shared lib to link against.
    -- The shared lib is always output to the version folder since lunarsilo needs it at runtime too.
    local need_lua_shared = (is_host("windows") and link_mode == "dynamic")

    if build_lua or need_lua_shared then
        add_lua_shared_target(version)
    end

    if build_lua then
        add_lua_exe_target(version)
    end

    add_silo_target(version)
end

-- =================================================================
-- Determine which versions to build
-- =================================================================

local selected = get_config("lua_version") or "5.4.8"

if selected == "all" then
    for _, ver in ipairs(LUA_VERSIONS) do
        add_targets(ver)
    end
elseif selected == "latest" then
    local latest = {}
    for _, ver in ipairs(LUA_VERSIONS) do
        local minor = ver:match("(%d+%.%d+)%.")
        latest[minor] = ver
    end
    for _, ver in pairs(latest) do
        add_targets(ver)
    end
else
    for ver in selected:gmatch("[^,]+") do
        ver = ver:match("^%s*(.-)%s*$")
        local found = false
        for _, v in ipairs(LUA_VERSIONS) do
            if v == ver then
                found = true
                break
            end
        end
        if found then
            add_targets(ver)
        else
            print("WARNING: Unknown Lua version '%s', skipping", ver)
        end
    end
end

-- =================================================================
-- Help task: xmake help
-- =================================================================

task("help")
    set_category("plugin")
    set_menu {
        usage = "xmake help",
        description = "Show LunarSilo build options and usage",
    }
    on_run(function ()
        local versions_by_minor = {}
        for _, ver in ipairs(LUA_VERSIONS) do
            local minor = ver:match("(%d+%.%d+)")
            if not versions_by_minor[minor] then
                versions_by_minor[minor] = {}
            end
            table.insert(versions_by_minor[minor], ver)
        end

        print("")
        print("LunarSilo Build System")
        print("=======================")
        print("")
        print("Usage:")
        print("  xmake config [options]")
        print("  xmake build")
        print("")
        print("Options:")
        print("  --lua_version=VERSION   Lua version(s) to build against (default: 5.4.8)")
        print("                          Single:   --lua_version=5.4.8")
        print("                          Multiple: --lua_version=5.1.5,5.4.8")
        print("                          All:      --lua_version=all")
        print("                          Latest:   --lua_version=latest (latest patch per minor)")
        print("")
        print("  --lua_link=MODE         Link mode for lunarsilo (default: dynamic)")
        print("                          dynamic — smaller binary, needs lua shared lib at runtime")
        print("                          static  — self-contained, lua baked into lunarsilo")
        print("")
        print("  --build_lua=y           Also build the Lua interpreter and shared library")
        print("                          Off by default. Only lunarsilo is built unless this is set.")
        print("                          On Windows dynamic mode, the lua shared lib is always built")
        print("                          since lunarsilo needs it to link against.")
        print("")
        print("Output layout:")
        print("  build/bin/<VER>/        One folder per version (3-digit, e.g. 548)")
        print("    lunarsilo.dll (.so)     The lunarsilo C module")
        print("    lua.exe               Lua interpreter       (--build_lua only)")
        print("    lua54.dll (.so)       Lua shared library     (--build_lua or Windows dynamic)")
        print("")
        print("Supported Lua versions:")
        for _, minor in ipairs({"5.1", "5.2", "5.3", "5.4", "5.5"}) do
            local vers = versions_by_minor[minor]
            if vers then
                local first = vers[1]
                local last = vers[#vers]
                if first == last then
                    print(string.format("  %s: %s", minor, first))
                else
                    print(string.format("  %s: %s — %s  (%d versions)", minor, first, last, #vers))
                end
            end
        end
        print("")
    end)
task_end()
