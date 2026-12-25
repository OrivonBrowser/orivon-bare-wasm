-- What luaposix gives a program, used as programs use it, each line a fact that is the same on every run.
local P = {}
for _, n in ipairs{ "unistd", "fcntl", "sys.stat", "sys.wait", "dirent", "glob", "fnmatch", "pwd", "grp", "signal", "time", "sys.time",
  "sys.statvfs", "sys.utsname", "syslog", "sys.msg", "sys.resource", "sys.times", "sys.socket", "stdlib", "libgen", "poll", "stdio",
  "utime", "sched", "termio", "errno", "ctype" } do
  local ok, m = pcall(require, "posix." .. n)
  P[n:gsub("^sys%.", "")] = ok and m or nil
  if not ok then print("no module", n) end
end
local u, f, st, sig = P.unistd, P.fcntl, P.stat, P.signal
local function t(name, fn)
  local r = { pcall(fn) }
  if not r[1] then print(name, "raised", (tostring(r[2]):gsub("^.-:%d+: ", ""))) return end
  local out = {}
  for i = 2, 8 do if r[i] ~= nil or r[i + 1] ~= nil then out[#out + 1] = tostring(r[i]) end end
  print(name, table.concat(out, " "))
end
assert(st.mkdir("px", 448) or true)
assert(u.chdir("px"))
t("write", function() local fd = assert(f.open("a", f.O_CREAT + f.O_RDWR + f.O_TRUNC, 420)); u.write(fd, "hello world\n"); u.lseek(fd, 6, u.SEEK_SET); local s = u.read(fd, 5); u.close(fd); return s end)
t("stat", function() local s = st.stat("a"); return s.st_size, st.S_ISREG(s.st_mode), s.st_nlink, s.st_mode % 512, s.st_uid == u.getuid() end)
t("link", function() assert(u.link("a", "b")); return st.stat("a").st_nlink end)
t("symlink", function() assert(u.link("a", "s", true)); return u.readlink("s"), st.S_ISLNK(st.lstat("s").st_mode) end)
t("access", function() return u.access("a", "rw"), u.access("a", "x") end)
t("chmod", function() assert(st.chmod("a", "u=r,go=")); return st.stat("a").st_mode % 512, u.access("a", "w") end)
t("open refused", function() return f.open("a", f.O_WRONLY) end)
t("missing", function() return st.stat("nothing") end)
t("dir", function() local d = P.dirent.dir("."); table.sort(d); return table.concat(d, ",") end)
t("glob", function() local g = P.glob.glob("*", 0); return table.concat(g, ",") end)
t("fnmatch", function() return P.fnmatch.fnmatch("a*c", "abc", 0), P.fnmatch.fnmatch("a*c", "abd", 0) end)
t("utime", function() assert(P.utime.utime("b", 1000, 2000)); local s = st.stat("b"); return s.st_mtime, s.st_atime end)
t("fifo", function() assert(st.mkfifo("fifo", 384)); local pid = u.fork(); if pid == 0 then local w = f.open("fifo", f.O_WRONLY); u.write(w, "through a fifo"); u._exit(0) end
  local r = f.open("fifo", f.O_RDONLY); local s = u.read(r, 100); u.close(r); P.wait.wait(pid); return s, st.S_ISFIFO(st.stat("fifo").st_mode) end)
t("lock", function() local fd = f.open("a", f.O_RDONLY); local r, m, e = f.fcntl(fd, f.F_SETLK, { l_type = f.F_RDLCK, l_whence = u.SEEK_SET, l_start = 0, l_len = 0 }); u.close(fd); return r, m, e end)
t("flags", function() local r, w = u.pipe(); f.fcntl(r, f.F_SETFL, f.O_NONBLOCK); local a, _, e = u.read(r, 1); return a, e == P.errno.EAGAIN end)
t("dup2 exec", function() local r, w = u.pipe(); local pid = u.fork(); if pid == 0 then u.dup2(w, 1); u.close(r); u.close(w); u.execp("echo", { "from", "echo" }); u._exit(127) end
  u.close(w); local s = u.read(r, 100); local _, how, code = P.wait.wait(pid); return (s or ""):gsub("\n", ""), how, code end)
t("alarm", function() local got = false; sig.signal(sig.SIGALRM, function() got = true end); u.alarm(1); P.poll.rpoll(0, 1500); u.sleep(1); return got end)
t("sigaction old", function() sig.signal(sig.SIGUSR1, sig.SIG_IGN); return sig.kill(u.getpid(), sig.SIGUSR1) end)
t("WNOHANG", function() local pid = u.fork(); if pid == 0 then u.sleep(1); u._exit(7) end; local a = P.wait.wait(pid, P.wait.WNOHANG); local _, how, code = P.wait.wait(pid); return a == 0, how, code end)
t("pgrp", function() local pid = u.fork(); if pid == 0 then u.setpid("p", 0, 0); u._exit(u.getpgrp() == u.getpid() and 0 or 1) end; local _, _, code = P.wait.wait(pid); return code end)
t("pwd", function() local p = P.pwd.getpwuid(u.getuid()); return p ~= nil, p.pw_name == P.pwd.getpwnam(p.pw_name).pw_name end)
t("grp", function() return P.grp.getgrgid(u.getgid()) ~= nil, P.pwd.getpwnam("root").pw_uid end)
t("ids", function() return u.getuid() ~= 0, u.geteuid() == u.getuid(), u.setuid(0) end)
t("strftime", function() return P.time.strftime("%Y-%m-%d %a %j", P.time.gmtime(86400)) end)
t("strptime", function() local tm = P.time.strptime("2020-03-04", "%Y-%m-%d"); return tm.tm_year, tm.tm_mon, tm.tm_mday end)
t("clock", function() local a = P.time.clock_gettime(P.time.CLOCK_MONOTONIC); P.time.nanosleep{ tv_sec = 0, tv_nsec = 30000000 }; local b = P.time.clock_gettime(P.time.CLOCK_MONOTONIC); return (b.tv_sec - a.tv_sec) * 1e9 + b.tv_nsec - a.tv_nsec >= 29000000 end)
t("statvfs", function() local s = P.statvfs.statvfs("."); return s.f_bsize > 0, s.f_namemax end)
t("uname", function() local n = P.utsname.uname(); return n.sysname end)
t("syslog", function() P.syslog.openlog("t"); P.syslog.syslog(P.syslog.LOG_INFO, "hello"); P.syslog.closelog(); return "ok" end)
t("msg", function() local q = P.msg.msgget(P.msg.IPC_PRIVATE, P.msg.IPC_CREAT + 384); local pid = u.fork(); if pid == 0 then P.msg.msgsnd(q, 3, "queued"); u._exit(0) end; local mt, m = P.msg.msgrcv(q, 100); P.wait.wait(pid); return mt, m end)
t("rlimit", function() local l = P.resource.getrlimit(P.resource.RLIMIT_NOFILE); return l.rlim_cur > 16, P.resource.getrusage(P.resource.RUSAGE_SELF).ru_maxrss > 0 end)
t("times", function() return P.times.times().elapsed > 0 end)
t("socketpair", function() local S = P.socket; local a, b = S.socketpair(S.AF_UNIX, S.SOCK_STREAM, 0); S.send(a, "pair"); return S.recv(b, 10) end)
t("getaddrinfo", function() local S = P.socket; local r = S.getaddrinfo("127.0.0.1", "80", { family = S.AF_INET, socktype = S.SOCK_STREAM }); return r[1].addr, r[1].port end)
t("tcp options", function() local S = P.socket; local s = S.socket(S.AF_INET, S.SOCK_STREAM, 0); S.setsockopt(s, S.SOL_SOCKET, S.SO_REUSEADDR, 1); S.setsockopt(s, S.SOL_SOCKET, S.SO_RCVTIMEO, 0, 1000); S.bind(s, { family = S.AF_INET, addr = "127.0.0.1", port = 0 }); S.listen(s, 1); return S.getsockname(s).addr, S.getsockopt(s, S.SOL_SOCKET, S.SO_TYPE) == S.SOCK_STREAM end)
t("mkstemp", function() local fd, path = P.stdlib.mkstemp("tmp.XXXXXX"); u.close(fd); return #path, u.unlink(path) end)
t("mkdtemp", function() local d = P.stdlib.mkdtemp("dir.XXXXXX"); return #d, u.rmdir(d) end)
t("realpath", function() return (P.stdlib.realpath("s"):gsub(".*/", "")) end)
t("setenv", function() P.stdlib.setenv("V", "1"); return os.getenv("V"), P.stdlib.getenv("V") end)
t("basename", function() return P.libgen.basename("/x/y.z"), P.libgen.dirname("/x/y.z") end)
t("isatty", function() return u.isatty(0), u.ttyname(0) end)
t("termio", function() return P.termio.tcgetattr(0) end)
t("sysconf", function() return u.sysconf(u._SC_OPEN_MAX) > 16, u.sysconf(u._SC_PAGESIZE) > 0 end)
t("cleanup", function() for _, n in ipairs{ "a", "b", "s", "fifo" } do u.unlink(n) end; u.chdir(".."); return u.rmdir("px") end)
