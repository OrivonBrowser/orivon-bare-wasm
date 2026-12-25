-- pair.lua <server.lua> <client.lua>: starts the server as a child with fork() and exec, then runs the client here.
local unistd = require "posix.unistd"
local wait = require "posix.sys.wait"
local signal = require "posix.signal"
local socket = require "socket"
local lua, server, client = arg[-1], arg[1], arg[2]
local pid = assert(unistd.fork())
if pid == 0 then
  unistd.execp(lua, { [0] = lua, server })
  unistd._exit(127)
end
socket.sleep(1)
local ok, err = pcall(dofile, client)
io.stderr:flush()
signal.kill(pid, signal.SIGKILL)
local _, how, code = wait.wait(pid)
print(ok and "client done" or ("client failed: " .. tostring(err)), "server " .. how .. " " .. code)
