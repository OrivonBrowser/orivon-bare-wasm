# Extension modules from disk, ctypes on a library given by path, multiprocessing by fork and subprocess with preexec_fn.
import ctypes, math, multiprocessing, os, subprocess, sys, threading

path = sys.argv[1]
lib = ctypes.CDLL(path)
lib.pair_sum.restype = ctypes.c_double

class Pair(ctypes.Structure):
    _fields_ = [('a', ctypes.c_int), ('b', ctypes.c_double)]

lib.pair_sum.argtypes = [Pair]
CALL = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_int)
triple = CALL(lambda x: x * 3)

print('add', lib.add(2, 3))
p = Pair()
lib.pair_fill(ctypes.byref(p))
print('pair', p.a, p.b, lib.pair_sum(p))
print('callback', lib.apply(triple, 4))
print('data', ctypes.c_int.in_dll(lib, 'counter').value, lib.bump(), ctypes.c_int.in_dll(lib, 'counter').value)
out = ctypes.create_string_buffer(16)
lib.shout(b'hello', out)
print('string', out.value)
print('fork in library', lib.fork_and_call(triple, 4))
libc = ctypes.CDLL(None)
print('libc getpid', libc.getpid() == os.getpid(), libc.strlen(b'abcd'))

def work(x):
    import array, _json
    return (x * x, lib.bump(), lib.apply(triple, x), array.array('i', [x]).tolist(), os.getpid() != parent)

parent = os.getpid()
context = multiprocessing.get_context('fork')
with context.Pool(3) as pool:
    got = pool.map(work, range(6))
    print('pool', [g[0] for g in got], [g[3] for g in got], all(g[4] for g in got))
queue = context.Queue()
def child(q):
    import decimal, fcntl
    q.put((str(decimal.Decimal('1.5') * 3), ctypes.CDLL(path).add(7, 8), math.sqrt(16)))
process = context.Process(target=child, args=(queue,))
process.start()
print('process', queue.get(timeout=30))
process.join()
print('exit', process.exitcode, 'counter here', lib.bump())

mark = []
def before():
    os.environ['MARK'] = str(lib.add(20, 22))
    os.umask(0o27)
ran = subprocess.run(['sh', '-c', 'umask; exit 7'], preexec_fn=before, capture_output=True, text=True)
print('preexec', ran.returncode, ran.stdout.strip(), mark)
ran = subprocess.run([sys.executable, '-c', 'import _ctypes, math; print(math.gcd(12, 18))'], capture_output=True, text=True)
print('again', ran.returncode, ran.stdout.strip(), ran.stderr.strip()[-200:])

def in_thread():
    pid = os.fork()
    if pid == 0:
        os._exit(lib.add(1, 2))
    print('fork from a thread', os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]))
thread = threading.Thread(target=in_thread)
thread.start()
thread.join()
print('done')
