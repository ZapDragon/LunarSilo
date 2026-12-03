-- Downloads several files at once and checks them while the others are still loading.
-- Each satellite uses jhttp for the download and liblunar for the checksum.
--
--   lua examples/downloads.lua
--
-- Things to try: add your own URLs, or change the number of satellites.

local silo = require("lunarsilo")

local SATELLITES = 4

local urls = {
    "https://www.lua.org/ftp/lua-5.1.5.tar.gz",
    "https://www.lua.org/ftp/lua-5.2.4.tar.gz",
    "https://www.lua.org/ftp/lua-5.3.6.tar.gz",
    "https://www.lua.org/ftp/lua-5.4.8.tar.gz",
    "https://www.lua.org/this-page-does-not-exist",
}

local jobs, results = silo.channel("downloads.jobs"), silo.channel("downloads.results")
for _, url in ipairs(urls) do jobs:send(url) end

local fleet = {}
for i = 1, SATELLITES do
    fleet[i] = silo.new("downloader" .. i)
    fleet[i]:openlibs()
    fleet[i]:set("id", i)
    fleet[i]:launch([[
        require("liblunar")
        local jhttp = require("jhttp")
        local jobs, results = satcom.channel("downloads.jobs"), satcom.channel("downloads.results")

        for url in function() return jobs:receive(0) end do
            local r = jhttp.newClient():setUrl(url):setRequestTimeout(30000):execute()
            results:send({
                by = id, name = url:match("[^/]+$"), status = r.status, size = #r.body,
                sha256 = r.status == 200 and crypto.hash.sha256(r.body) or r.status_text,
            })
        end
    ]])
end

for _ = 1, #urls do
    local r = results:receive(60)
    if not r then print("timed out") break end
    print(("satellite %d  %3d  %7d bytes  %-26s %s"):format(r.by, r.status, r.size, r.name, r.sha256))
end

for _, s in ipairs(fleet) do
    s:join()
    if s:errors()[1] then print(s:errors()[1]) end
    s:detonate()
end
