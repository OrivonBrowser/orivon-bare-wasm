# far.py <command>...: runs program.c, started by the command, in every mode, plays the other end of its connections and prints what each end saw.
import socket, subprocess, sys, threading, time

def listener():
    l = socket.socket(); l.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); l.bind(('127.0.0.1', 0)); l.listen(); l.settimeout(60)
    return l, l.getsockname()[1]

def rest(s):
    parts = []; s.settimeout(60)
    try:
        while d := s.recv(65536): parts.append(d)
    except OSError as e: return b''.join(parts), type(e).__name__
    return b''.join(parts), 'end'

def runs(data):   # the bytes as runs of one letter, a run beside its like added to it
    out = []
    for c in data:
        if out and out[-1][0] == c: out[-1][1] += 1
        else: out.append([c, 1])
    return ' '.join(f'{chr(c)}*{n}' for c, n in out)

def program(mode, port): return subprocess.Popen(sys.argv[1:] + [mode, str(port)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

def done(p, mode):
    try: out, _ = p.communicate(timeout=90)
    except subprocess.TimeoutExpired: p.kill(); out = p.communicate()[0] + 'HANGS\n'
    print(f'--- {mode}: exit {p.returncode}'); print(out, end='', flush=True)

l, port = listener(); p = program('answer', port); s, _ = l.accept(); s.sendall(b'h' * 100000); s.shutdown(socket.SHUT_WR); got, how = rest(s); s.close(); done(p, 'answer'); print('far end:', runs(got), how)
l, port = listener(); p = program('gone', port); s, _ = l.accept(); s.sendall(b'hello'); s.close(); done(p, 'gone')
l, port = listener(); p = program('never', port); s, _ = l.accept(); got, how = rest(s); print('far end of never:', runs(got), how)
after = 'still taken'
for _ in range(300):   # what is sent to a closed socket ends the connection
    try: s.sendall(b'x')
    except OSError: after = 'gone'; break
    time.sleep(0.1)
print('its end after that:', after); done(p, 'never'); s.close()
l, port = listener(); p = program('first', port); s, _ = l.accept(); got, how = rest(s); time.sleep(0.3); s.sendall(b'a' * 500000); s.close(); done(p, 'first'); print('far end:', runs(got), how)
l, port = listener(); l.close(); p = program('refused', port); done(p, 'refused')

port = 24240; p = program('serve', port); answers = [None] * 3
while 'listening' not in p.stderr.readline(): pass
def client(i):
    c = socket.create_connection(('127.0.0.1', port)); c.sendall(b'q' * (1000 * (i + 1))); time.sleep(0.1); c.shutdown(socket.SHUT_WR); got, how = rest(c); line, _, body = got.partition(b'\n'); answers[i] = f'{line.decode()}, {len(body)} more, {how}'; c.close()
ts = [threading.Thread(target=client, args=(i,)) for i in range(3)]
for t in ts: t.start()
for t in ts: t.join()
done(p, 'serve'); print('\n'.join(answers))
