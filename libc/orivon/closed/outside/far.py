# far.py <command>...: runs program.c, started by the command, in every mode, plays the other end of its connections and prints what each end saw.
# far.expected is what Linux prints. The program is built with fork.
import os, socket, subprocess, sys, time

def program(mode, port): return subprocess.Popen(sys.argv[1:] + [mode, str(port)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
def done(p, mode, *far):
    try: out, _ = p.communicate(timeout=60)
    except subprocess.TimeoutExpired: p.kill(); out = p.communicate()[0] + 'HANGS\n'
    print(f'--- {mode}: exit {p.returncode}'); print(out, end=''); print('far end:', *far, flush=True)
def rest(s, pause=0):
    n = 0; s.settimeout(60)
    try:
        while d := s.recv(65536): n += len(d); time.sleep(pause)
    except OSError as e: return f'read {n}, then {type(e).__name__}'
    return f'read {n}, then the end'
def goes_on(s, quiet=0):   # sends until it is told that nobody reads
    from_ = time.monotonic()
    while time.monotonic() - from_ < 30:
        try: s.send(b'm' * 100)
        except (BrokenPipeError, ConnectionResetError):
            took = time.monotonic() - from_
            if os.environ.get('TIMES'): print(f'({took:.2f} s)', file=sys.stderr)
            return 'gone at once' if took < 1.5 else 'gone late'
        time.sleep(0.02)
    return 'still taken'

def dialled(mode):
    l = socket.socket(); l.bind(('127.0.0.1', 0)); l.listen(); l.settimeout(60)
    p = program(mode, l.getsockname()[1]); s, _ = l.accept(); l.close(); return p, s

for mode in ('answers', 'says-nothing', 'exits'):
    p, s = dialled(mode); s.sendall(b'question'); got = rest(s); time.sleep(0.05); done_ = goes_on(s); done(p, mode, got, '|', done_)
port = 24241; p = program('accepted', port)
while 'listening' not in p.stderr.readline(): pass
s = socket.create_connection(('127.0.0.1', port)); s.sendall(b'question'); got = rest(s); done(p, 'accepted', got, '|', goes_on(s))
for mode in ('unread', 'unread-silent'):
    p, s = dialled(mode); s.sendall(b'q' * 5000); done(p, mode, rest(s))
p, s = dialled('large'); time.sleep(3); done(p, 'large', rest(s, 0.05))
p, s = dialled('half'); got = rest(s); time.sleep(0.5); s.sendall(b'q' * 500000); done(p, 'half', got, '|', goes_on(s))
p, s = dialled('shared'); s.sendall(b'question'); time.sleep(1); s.sendall(b'12345'); got = rest(s); done(p, 'shared', got, '|', goes_on(s))
p, s = dialled('lingers'); s.sendall(b'question'); done(p, 'lingers', rest(s))

p = program('udp', port)
while 'listening' not in p.stderr.readline(): pass
got = []
for i in range(6):   # every other client is gone when its answer comes
    c = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); c.settimeout(10); c.sendto(b'client %d' % i, ('127.0.0.1', port))
    if i % 2: got.append(c.recv(64).decode())
    c.close(); time.sleep(0.4)
done(p, 'udp', got)
