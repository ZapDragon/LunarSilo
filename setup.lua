#!/usr/bin/env lua
--
-- setup.lua - Bootstrap script for luaFactory
--
-- Detects OS/platform, checks for xmake (offers to install if missing),
-- then hands off to xmake for the actual build.
--
-- No external Lua libraries required.
--

local LUA_VERSIONS = {}
-- =================================================================
-- String helpers
-- =================================================================

function string:trim()
    return (self:match("^%s*(.-)%s*$"))
end

function string:split(delim)
    local delim,lines = delim or "\n",{}
    local pattern = "([^"..delim.."]+)"
    self:gsub(pattern, function(c) lines[#lines+1] = c end)
    return lines
end

-- =================================================================
-- Path helpers
-- =================================================================

local SEP = package.config:sub(1, 1)

local function pathNative(p)
    if SEP == "\\" then return p:gsub("/", "\\") end
    return p:gsub("\\", "/")
end

-- =================================================================
-- Shell helpers
-- =================================================================

local function exec(cmd)
    local h = io.popen(cmd .. " 2>&1")
    if not h then return nil end
    local out = h:read("*a")
    h:close()
    return out and out:trim() or nil
end

local function execSilent(cmd)
    local redirect = (SEP == "\\") and " > NUL 2>&1" or " > /dev/null 2>&1"
    local ok = os.execute(cmd .. redirect)
    if type(ok) == "number" then return ok == 0 end
    return ok == true
end

local function execLive(cmd)
    -- Run command with output visible to user
    local ok = os.execute(cmd)
    if type(ok) == "number" then return ok == 0 end
    return ok == true
end

-- =================================================================
-- Globals
-- =================================================================

local OS   = ""
local ARCH = ""

-- =================================================================
-- Phase 1: Detect OS and Architecture
-- =================================================================

local function detectOS()
    if SEP == "\\" then
        OS = "windows"
        ARCH = (os.getenv("PROCESSOR_ARCHITEW6432") or os.getenv("PROCESSOR_ARCHITECTURE") or "unknown"):lower()
        if ARCH == "amd64" then ARCH = "x86_64" end
        return
    end

    local uname = exec("uname -s")
    if not uname then
        OS = "unknown"
        ARCH = "unknown"
        return
    end

    uname = uname:lower()

    if uname:find("linux") then OS = "linux"
    elseif uname:find("freebsd") then OS = "freebsd"
    elseif uname:find("darwin") then OS = "macos"
    elseif uname:find("openbsd") then OS = "openbsd"
    elseif uname:find("netbsd") then OS = "netbsd"
    else OS = uname end

    ARCH = (exec("uname -m") or "unknown"):lower()
end

-- =================================================================
-- Phase 2: Check for xmake
-- =================================================================

local function findXmake()
    if SEP == "\\" then
        local path = exec("where xmake 2>nul")
        if path and not path:find("Could not find") and #path > 0 then
            return path:match("[^\r\n]+")
        end
        
        -- If 'where' fails to match 'xmake', lets look for the folder directly. (Screw the 'where' command) - And pulling the collective $PATH var from the registry means it'll be updated after a potential clean install of xmake.
        local VARPATH_ARRAY = io.popen([[powershell -Command "[System.Environment]::GetEnvironmentVariable('Path','Machine') + ';' + [System.Environment]::GetEnvironmentVariable('Path','User');"]]):read('*a'):trim():split(';')
        
        -- Combs the fresh path variable for the xmake install directory and returns it so it can be called directly, without relying on PATH resolution.
        for i=1,#VARPATH_ARRAY do
            if VARPATH_ARRAY[i]:find('xmake', 1, true) then
                return VARPATH_ARRAY[i]
            end
        end
        
        return nil
    else
        local path = exec("which xmake 2>/dev/null")
        if path and #path > 0 then return path end
        return nil
    end
end

-- =================================================================
-- Phase 3: Offer to install xmake
-- =================================================================

local function getInstallCommand()
    if OS == "windows" then
        return {
            {"PowerShell (official installer)", 'powershell -NoProfile -Command "Invoke-Expression (Invoke-Webrequest \'https://xmake.io/psget.text\' -UseBasicParsing).Content"'},
            {"Chocolatey", "choco install xmake"},
            {"Scoop", "scoop install xmake"},
            {"Winget", "winget install xmake"},
        }
    elseif OS == "linux" then
        -- Detect package manager
        local options = {}

        if execSilent("which apt-get") then
            table.insert(options, {"apt (Debian/Ubuntu)", "sudo add-apt-repository ppa:xmake-io/xmake && sudo apt-get update && sudo apt-get install -y xmake"})
        end
        if execSilent("which pacman") then
            table.insert(options, {"pacman (Arch)", "sudo pacman -S --noconfirm xmake"})
        end
        if execSilent("which dnf") then
            table.insert(options, {"dnf (Fedora/RHEL)", "sudo dnf install -y xmake"})
        end
        if execSilent("which zypper") then
            table.insert(options, {"zypper (openSUSE)", "sudo zypper install -y xmake"})
        end
        if execSilent("which snap") then
            table.insert(options, {"snap", "sudo snap install xmake"})
        end

        -- Always offer the universal installer
        table.insert(options, {"Official installer (curl)", 'bash <(curl -fsSL https://xmake.io/shget.text)'})
        table.insert(options, {"pip", "pip install xmake"})

        return options
        
    elseif OS == "macos" then
        return {
            {"Homebrew", "brew install xmake"},
            {"MacPorts", "sudo port install xmake"},
            {"Official installer (curl)", 'bash <(curl -fsSL https://xmake.io/shget.text)'},
            {"pip", "pip install xmake"},
        }
    elseif OS == "freebsd" then
        return {
            {"pkg", "sudo pkg install -y xmake"},
            {"Official installer (curl)", 'bash <(curl -fsSL https://xmake.io/shget.text)'},
        }
    else
        return {
            {"Official installer (curl)", 'bash <(curl -fsSL https://xmake.io/shget.text)'},
            {"pip", "pip install xmake"},
        }
    end
end

local function offerInstall()
    print("xmake is required to build luaFactory but was not found.")
    print("")

    local options = getInstallCommand()

    print("Available install methods:")
    print("")

    for i, opt in ipairs(options) do
        print(string.format("  %d. %s", i, opt[1]))
        print(string.format("     $ %s", opt[2]))
        print("")
    end

    print("  0. Skip (I'll install it myself)")
    print("")

    io.write("Selection [1]: ")
    io.flush()

    local input = io.read("*l")
    if not input then return false end
    input = input:trim()

    -- Default to 1 if empty
    if input == "" then input = "1" end

    local choice = tonumber(input)
    if not choice or choice == 0 then
        print("")
        print("Please install xmake and run setup.lua again.")
        return false
    end

    if choice < 1 or choice > #options then
        print("Invalid selection.")
        return false
    end

    local cmd = options[choice][2]
    print("")
    print("Running: " .. cmd)
    print("")

    if not execLive(cmd) then
        print("")
        print("Installation may have failed. Check the output above.")
        print("If xmake was installed to a new path, restart your terminal and try again.")

        io.write("Continue anyway? [y/N]: ")
        local answer = io.read("*l")
        if not answer or not answer:lower():find("^y") then
            return false
        end
    end

    -- Verify it worked
    local xmakePath = findXmake()
    if not xmakePath then
        print("")
        print("xmake still not found in PATH.")
        print("You may need to restart your terminal or add it to PATH.")
        print("Then run setup.lua again.")
        return false
    end

    print("")
    print("xmake installed successfully: " .. xmakePath)
    return true
end

-- =================================================================
-- Phase 4: Run xmake
-- =================================================================

local function promptVersions()
    print("")
    print("Which Lua versions do you want to build for?")
    print("")
    print("  1. Latest of each minor version (5.1.5, 5.2.4, 5.3.6, 5.4.8, 5.5.0)")
    print("  2. All versions (5.1.1 through 5.5.0)")
    print("  3. Just Lua 5.4.8 (default)")
    print("  4. Custom (Version menu)")
    print("")

    io.write("Selection [3]: ")
    io.flush()

    local input = io.read("*l")
    if not input then return "5.4.8" end
    input = input:trim()

    if input == "" or input == "3" then return "5.4.8" end
    if input == "1" then return "latest" end
    if input == "2" then return "all" end
    if input == "4" then
    
        local versions = versionSelectMenu()
        if versions then
            return versions:trim()
        end
        return "5.4.8"
    end

    return "5.4.8"
end


local function renderSelection()
    clearScreen()





    
    print("")
    print("   OS: ".. OS.." | Arch: ".. ARCH)
    print("└───────────────────┴────────────────────┴────────────────────────────────────────────────┘")
    print("Select Lua versions to build for:")
    print("(Type number to toggle, 'a' for all, 'n' for none, 'b' to build, 'q' to quit)")
    print("")

    local cols = 3
    local rows = math.ceil(#LUA_VERSIONS / cols)

    for row = 1, rows do
        local line = ""
        for col = 1, cols do
            local idx = (col - 1) * rows + row
            if idx <= #LUA_VERSIONS then
                local v = LUA_VERSIONS[idx]
                local check = SELECTED[v.version] and "[X]" or "[ ]"
                local entry = string.format("%2d. %s %-8s", idx, check, v.version)
                line = line .. entry .. "    "
            end
        end
        print(line)
    end

    print("")
end

local function versionSelectMenu()
    -- Pre-select the latest patch of each minor version
    for _, v in ipairs(LUA_VERSIONS) do
        local key = v.major .. "." .. v.minor
        -- Only pre-select the latest patch (last one we see after sort)
        SELECTED[v.version] = false
    end

    -- Select latest of each minor
    local latest = {}
    for _, v in ipairs(LUA_VERSIONS) do
        local key = v.major .. "." .. v.minor
        latest[key] = v.version
    end
    for _, ver in pairs(latest) do
        SELECTED[ver] = true
    end

    while true do
        renderSelection()

        io.write("Selection: ")
        local input = io.read("*l")
        if not input then break end
        input = input:trim()

        if input == "q" or input == "Q" then
            return false
        elseif input == "b" or input == "B" then
            -- Count selected
            local count = 0
            for _, v in ipairs(LUA_VERSIONS) do
                if SELECTED[v.version] then count = count + 1 end
            end
            if count == 0 then
                print("No versions selected!")
                io.read("*l")
            else
                return true
            end
        elseif input == "a" or input == "A" then
            for _, v in ipairs(LUA_VERSIONS) do
                SELECTED[v.version] = true
            end
        elseif input == "n" or input == "N" then
            for _, v in ipairs(LUA_VERSIONS) do
                SELECTED[v.version] = false
            end
        else
            -- Try to parse as number(s) - support "1 2 3" or "1,2,3"
            for num in input:gmatch("%d+") do
                local idx = tonumber(num)
                if idx and idx >= 1 and idx <= #LUA_VERSIONS then
                    local v = LUA_VERSIONS[idx]
                    SELECTED[v.version] = not SELECTED[v.version]
                end
            end
        end
    end

    return false
end

local function downloadToString(url)
    local cmd
    if execSilent("which curl") then
        cmd = 'curl -sL "' .. url .. '"'
    elseif execSilent("which wget") then
        cmd = 'wget -qO- "' .. url .. '"'
    elseif execSilent("powershell -?") then
        cmd = 'powershell -NoProfile -NonInteractive -Command "(Invoke-WebRequest -Uri \'' .. url .. '\' -UseBasicParsing).Content"'
    elseif execSilent("pwsh -?") then
        cmd = 'pwsh -NoProfile -NonInteractive -Command "(Invoke-WebRequest -Uri \'' .. url .. '\').Content"'
    else
        return nil
    end

    local h = io.popen(cmd)
    if not h then return nil end
    local data = h:read("*a")
    h:close()
    return data
end



local function fetchVersionList()
    print("Fetching Lua version list from lua.org/ftp/ ...")
    print("")

    local html = downloadToString("https://www.lua.org/ftp/")
    if not html then
        print("ERROR: Failed to fetch version list from lua.org")
        return false
    end

    -- Parse out lua-X.Y.Z.tar.gz links
    local versions = {}
    local seen = {}

    for ver in html:gmatch('lua%-(%d+%.%d+%.%d+)%.tar%.gz') do
        if not seen[ver] then
            seen[ver] = true

            -- Filter: only 5.1.1 and above
            local major, minor, patch = ver:match("(%d+)%.(%d+)%.(%d+)")
            major = tonumber(major)
            minor = tonumber(minor)
            patch = tonumber(patch)

            if major == 5 then
                if minor > 1 or (minor == 1 and patch >= 1) then
                    versions[#versions + 1] = {
                        version = ver,
                        major = major,
                        minor = minor,
                        patch = patch,
                    }
                end
            end
        end
    end

    -- Sort by version
    table.sort(versions, function(a, b)
        if a.major ~= b.major then return a.major < b.major end
        if a.minor ~= b.minor then return a.minor < b.minor end
        return a.patch < b.patch
    end)

    LUA_VERSIONS = versions

    print("Found " .. #versions .. " Lua versions (5.1.1+)")
    print("")

    return #versions > 0
end


































local function runXmake(versions)
    print("")
    print("Configuring xmake...")
    print("")

    -- Configure
    local configCmd = 'xmake config --lua_version="' .. versions .. '" -y'
    if not execLive(configCmd) then
        print("xmake configuration failed.")
        return false
    end

    print("")
    print("Building...")
    print("")

    -- Build
    if not execLive("xmake build --mingw=MINGW -y") then
        print("Build failed.")
        return false
    end

    print("")
    print("=== Build complete! ===")
    print("")
    print("Built libraries are in: build/lib/")

    -- Show results
    if SEP == "\\" then
        execLive('dir /b "' .. pathNative("build/lib") .. '"')
    else
        execLive('ls -la build/lib/')
    end

    return true
end

-- =================================================================
-- Main
-- =================================================================

local function main()
    print("")
    print("=========================================")
    print("  luaFactory Build Setup")
    print("=========================================")
    print("")

    -- Phase 1: Detect OS
    detectOS()
    print("  OS:   " .. OS)
    print("  Arch: " .. ARCH)
    print("")

    -- Phase 2: Check for xmake
    local xmakePath = findXmake()

    if xmakePath then
        print("  xmake: " .. xmakePath)
        print("  version: " .. (exec("xmake --version") or "unknown"))
        print("")
    else
        print("  xmake: not found")
        print("")

        -- Phase 3: Offer to install
        if not offerInstall() then
            return 1
        end
    end

    -- Phase 4: Select versions and build
    local versions = promptVersions()

    if not runXmake(versions) then
        return 1
    end

    return 0
end

local exitCode = main()
print("")

io.write("Press Enter to exit...")
io.flush()
io.read("*l")

os.exit(exitCode)
















