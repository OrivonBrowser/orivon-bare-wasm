# Drives page_tty on this computer's own pseudo-terminal; drive.mjs does the same in a tab. A character of a step's text is one byte.
import fcntl, json, os, pty, select, signal, struct, sys, termios, time
prog, here = sys.argv[1], os.path.dirname(os.path.abspath(__file__))
pid, fd = pty.fork()
if pid == 0: os.execv(prog, [prog] + sys.argv[2:])
fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH', 24, 80, 0, 0))
out = b''
def pump(t):
    global out
    if select.select([fd], [], [], t)[0]:
        try: got = os.read(fd, 65536)
        except OSError: return False
        out += got
        return bool(got)
    return True
def send(data):
    global out
    while data:
        r, w, _ = select.select([fd], [fd], [], 5)
        if r: out += os.read(fd, 65536)
        if w: data = data[os.write(fd, data[:1024]):]
steps = json.load(open(here + '/steps.json')) if len(sys.argv) == 2 else [["ready-default", {"send": ["\u0003"]}]]
seen = 0
for wait, act in steps:
    end = time.time() + 15
    while wait and wait.encode() not in out[seen:] and time.time() < end: pump(0.1)
    if wait:
        if wait.encode() not in out[seen:]: print('MISSING', wait); break
        seen = out.index(wait.encode(), seen) + len(wait); time.sleep(0.15)
    if 'sleep' in act: time.sleep(act['sleep'])
    if 'send' in act: send(''.join(act['send']).encode('latin-1'))
    if 'paste' in act: send(bytes(65 + i % 26 for i in range(act['paste'])))
    if 'lines' in act: send(b''.join(b'line %06d of the paste\r' % i for i in range(act['lines'])))
    if 'resize' in act: fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH', act['resize'][1], act['resize'][0], 0, 0))
end = time.time() + 10
while time.time() < end and pump(0.1): pass
_, st = os.waitpid(pid, os.WNOHANG)
if not _:
    os.kill(pid, 9); _, st = os.waitpid(pid, 0)
# What the terminal echoed of the pastes is left out: only the program's own lines.
keep = ('tty ', 'paste ', 'utf8 ', 'lines ', 'winch ', 'int ', 'tstp ', 'line ', 'eof ', 'ready-', 'read ended', 'MISSING')
for l in out.decode('latin-1').replace('\r', '').split('\n'):
    at = min([l.find(k) for k in keep if k in l] or [-1])
    if at >= 0 and ' of the paste' not in l: print(l[at:])
print('status', 'signal %d' % os.WTERMSIG(st) if os.WIFSIGNALED(st) else 'exit %d' % os.WEXITSTATUS(st))
