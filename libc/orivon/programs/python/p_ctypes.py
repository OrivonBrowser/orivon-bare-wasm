import ctypes, ctypes.util, os, threading, sys, struct, array, mmap, fcntl, select, signal
libc = ctypes.CDLL(None, use_errno=True)
libc.printf.argtypes = [ctypes.c_char_p]; libc.printf(b'printf %d %s %.2f\n', 7, b'x', ctypes.c_double(2.5)); libc.fflush(None)
libc.strlen.restype = ctypes.c_size_t; print(libc.strlen(b'abcdef'))
libc.open.restype = ctypes.c_int; print(libc.open(b'/nonexistent', 0), ctypes.get_errno() == 2)
libc.getpid.restype = ctypes.c_int; print(libc.getpid() == os.getpid())
CMP = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int))
a = (ctypes.c_int * 6)(5, 2, 9, 1, 5, 6)
libc.qsort(a, len(a), 4, CMP(lambda x, y: x[0] - y[0])); print(list(a))
libc.snprintf.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p]
b = ctypes.create_string_buffer(32); libc.snprintf(b, 32, b'%lld|%s', ctypes.c_longlong(1 << 40), b'z'); print(b.value)
libc.abs.restype = ctypes.c_int; libc.atof.restype = ctypes.c_double; libc.atoll.restype = ctypes.c_longlong
print(libc.abs(-4), libc.atof(b'1.5e3'), libc.atoll(b'-9000000000'))
TH = ctypes.CFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)
seen = []
cb = TH(lambda arg: seen.append(1) or None)
t = ctypes.c_ulong(); libc.pthread_create(ctypes.byref(t), None, cb, None); libc.pthread_join(t, None); print('pthread', len(seen))
ATEXIT = ctypes.CFUNCTYPE(None)
class P(ctypes.Structure): _fields_ = [('a', ctypes.c_char), ('b', ctypes.c_double), ('c', ctypes.c_int)]
print(ctypes.sizeof(P), ctypes.sizeof(ctypes.c_long), ctypes.sizeof(ctypes.c_void_p), ctypes.sizeof(ctypes.c_longdouble))
x = ctypes.create_string_buffer(b'hello'); libc.memmove(ctypes.byref(x, 1), x, 4); print(x.raw)
m = mmap.mmap(-1, 4096); v = ctypes.c_int.from_buffer(m, 8); v.value = 77; print(struct.unpack_from('i', m, 8)[0])
del v
f = open('f.bin', 'w+b'); f.truncate(8192); mm = mmap.mmap(f.fileno(), 0); mm[4096:4101] = b'mmapd'; mm.flush(); mm.close(); f.seek(4096); print(f.read(5))
fcntl.flock(f, fcntl.LOCK_EX); print(fcntl.fcntl(f, fcntl.F_GETFL) & os.O_ACCMODE == os.O_RDWR); fcntl.flock(f, fcntl.LOCK_UN)
p = select.poll(); r, w = os.pipe(); p.register(r, select.POLLIN); print(p.poll(10)); os.write(w, b'x'); print(p.poll(1000)[0][1] == select.POLLIN)
ep = select.epoll(); ep.register(r, select.EPOLLIN | select.EPOLLET); print(len(ep.poll(1)), len(ep.poll(0.05)))
signal.signal(signal.SIGALRM, lambda *a: print('alarm')); signal.setitimer(signal.ITIMER_REAL, 0.05); signal.pause()
