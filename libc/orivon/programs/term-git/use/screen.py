#!/usr/bin/env python3
# tui.py <steps.json> -- <command...>: runs a command on a pseudo terminal of 80x24, types the steps and prints the screen after each.
# A step is [keys, label]; the screen is taken once the output was quiet for QUIET seconds (and changed, or after MAXW).
import sys, os, pty, select, time, json, pyte, fcntl, termios, struct, signal
QUIET=float(os.environ.get('QUIET','1.5')); MAXW=float(os.environ.get('MAXW','60'))
steps=json.load(open(sys.argv[1])); cmd=sys.argv[sys.argv.index('--')+1:]
pid,fd=pty.fork()
if pid==0:
    os.execvp(cmd[0],cmd)
fcntl.ioctl(fd,termios.TIOCSWINSZ,struct.pack('HHHH',24,80,0,0))
_sgr=pyte.Screen.select_graphic_rendition
pyte.Screen.select_graphic_rendition=lambda self,*a,**k: None if k.get("private") else _sgr(self,*a)
screen=pyte.Screen(80,24)
class S(pyte.ByteStream): pass
stream=pyte.ByteStream(screen)
dead=False
def settle(first=False):
    global dead
    t0=time.time(); last=time.time(); got=False
    while True:
        r,_,_=select.select([fd],[],[],0.05)
        if r:
            try: b=os.read(fd,65536)
            except OSError: dead=True; return
            if not b: dead=True; return
            stream.feed(b); last=time.time(); got=True
        now=time.time()
        if got and now-last>QUIET: return
        if now-t0>MAXW: return
        if not got and now-t0>(MAXW if first else 8): return
def dump(label):
    print('--- '+label)
    for y in range(screen.lines):
        line=screen.buffer[y]; text=''; attr=''
        for x in range(screen.columns):
            c=line[x]; text+=c.data or ''
            a=(c.fg,c.bg,c.bold,c.reverse,c.underscore)
            attr+='.' if a==('default','default',False,False,False) else ('R' if c.reverse else 'B' if c.bold else 'U' if c.underscore else 'C')
        print('%02d|%s|'%(y,text.rstrip()))
        if attr.strip('.'): print('  a%s'%attr.rstrip('.'))
    print('cursor',screen.cursor.y,screen.cursor.x, 'hidden' if screen.cursor.hidden else '')
settle(True); dump('start')
for keys,label in steps:
    if dead: print('--- ENDED before '+label); break
    os.write(fd,keys.encode('utf-8','surrogateescape')); settle(); dump(label)
t0=time.time()
st=None
while time.time()-t0<15:
    p,st2=os.waitpid(pid,os.WNOHANG)
    if p: st=st2; break
    if not dead:
        settle()
    else: time.sleep(0.1)
print('status', 'running' if st is None else os.waitstatus_to_exitcode(st))
if st is None: os.kill(pid,signal.SIGKILL)
