-- A preforking server, as such programs are written with luasocket and luaposix: children that accept on one socket, a
-- parent that reaps them, signals them and reads their answers through a pipe.
local unistd = require "posix.unistd"
local wait = require "posix.sys.wait"
local signal = require "posix.signal"
local poll = require "posix.poll"
local stat = require "posix.sys.stat"
local socket = require "socket"

local server = assert(socket.bind("127.0.0.1", 0))
local _, port = server:getsockname()
local rd, wr = unistd.pipe()
local children = {}
for i = 1, 3 do
  local pid = assert(unistd.fork())
  if pid == 0 then
    unistd.close(rd)
    while true do
      local c = server:accept()
      if c then
        local line = c:receive("*l")
        c:send(string.upper(line or "") .. "\n")
        c:close()
        unistd.write(wr, "served\n")
      end
    end
  end
  children[#children + 1] = pid
end
print("children", #children)

local answers = {}
for i = 1, 6 do
  local c = assert(socket.connect("127.0.0.1", port))
  c:settimeout(10)
  c:send("request " .. i .. "\n")
  answers[#answers + 1] = assert(c:receive("*l"))
  c:close()
end
print("answers", table.concat(answers, ", "))

local fds = { [rd] = { events = { IN = true } } }
local got = ""
while select(2, got:gsub("served\n", "")) < 6 and poll.poll(fds, 5000) == 1 do got = got .. unistd.read(rd, 512) end
print("reports", select(2, got:gsub("served\n", "")))

local handled = 0
signal.signal(signal.SIGCHLD, function() handled = handled + 1 end)
for _, pid in ipairs(children) do signal.kill(pid, signal.SIGTERM) end
local ended = 0
for _, pid in ipairs(children) do
  local p, how, code
  repeat p, how, code = wait.wait(pid) until p  -- the SIGCHLD handler may cut a wait short
  if p == pid and how == "killed" and code == signal.SIGTERM then ended = ended + 1 end
end
print("ended by SIGTERM", ended, "handler ran", handled > 0)

local client = socket.udp()
client:settimeout(5)
local u = socket.udp()
assert(u:setsockname("127.0.0.1", 0))
u:settimeout(5)
local _, uport = u:getsockname()
client:sendto("datagram", "127.0.0.1", uport)
print("udp", u:receive())

local ready = socket.select({ server }, nil, 0.05)
print("select idle", #ready)
assert(stat.mkdir("work", 448))
local out = assert(io.popen("echo from a shell; exit 3"))
print("popen", out:read("l"), select(3, out:close()))
