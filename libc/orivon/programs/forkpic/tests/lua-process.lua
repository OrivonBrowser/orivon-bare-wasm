-- C modules in a program that starts others: the script is given the interpreter's path.
local lua = ...
local lfs = require "lfs"
local json = require "cjson"
local socket = require "socket"
assert(lfs.mkdir("d"))
assert(lfs.chdir("d"))
local out = assert(io.popen(lua .. [[ -e 'print(require("cjson").encode({1, 2}))']]))
print("popen read", out:read("a"))
out:close()
local into = assert(io.popen(lua .. [[ -e 'io.write("got ", require("lfs").currentdir():match("[^/]+$"), " ", io.read("a"))' > f]], "w"))
into:write("data\n")
print("popen write", into:close())
print(io.open("f"):read("a"))
print("execute", os.execute(lua .. " -e 'require(\"socket\") os.exit(3)'"))
print("system shell", os.execute("echo from the shell > g; exit 0"))
for line in io.lines("g") do print(line) end
local before = socket.gettime()
socket.sleep(0.2)
print("slept", socket.gettime() - before >= 0.19)
print(json.decode(json.encode({a = "b"})).a)
assert(os.remove("f")) assert(os.remove("g"))
assert(lfs.chdir("..")) assert(lfs.rmdir("d"))
print("done")
