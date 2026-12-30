import multiprocessing as mp, os, sys, time, concurrent.futures as cf, threading

def sq(x): return x * x
def who(_): return os.getpid()
def put(q, i): q.put((i, os.getppid() == parent[0]))
def work(lock, v, arr):
    for i in range(200):
        with lock:
            v.value += 1
    arr[os.getpid() % 4] = 1
def pipe_end(c):
    while (m := c.recv()) is not None: c.send(m[::-1])
    c.close()
def raiser(x): raise ValueError('bad %d' % x)
parent = [0]
def dies(x):
    os._exit(7)

def main():
    for m in ('fork', 'spawn', 'forkserver'):
        ctx = mp.get_context(m)
        with ctx.Pool(4) as p:
            print(m, 'map', sum(p.map(sq, range(1000), chunksize=7)))
            print(m, 'imap', list(p.imap_unordered(sq, range(5))) != None)
            print(m, 'procs', len(set(p.map(who, range(100), chunksize=1))) >= 1)
            try: p.apply(raiser, (3,))
            except ValueError as e: print(m, 'raised', e)
        lock = ctx.Lock(); v = ctx.Value('i', 0); arr = ctx.Array('i', 4)
        ps = [ctx.Process(target=work, args=(lock, v, arr)) for _ in range(4)]
        [p.start() for p in ps]; [p.join() for p in ps]
        print(m, 'value', v.value, [p.exitcode for p in ps])
        q = ctx.Queue(); ps = [ctx.Process(target=put, args=(q, i)) for i in range(3)]
        [p.start() for p in ps]; print(m, 'queue', sorted(q.get(timeout=30)[0] for _ in ps)); [p.join() for p in ps]
        a, b = ctx.Pipe(); p = ctx.Process(target=pipe_end, args=(b,)); p.start(); b.close()
        a.send('x' * 100000 + 'y'); r = a.recv(); print(m, 'pipe', len(r), r[:2]); a.send(None); p.join(); print(m, 'code', p.exitcode)
        ev = ctx.Event(); p = ctx.Process(target=ev.wait); p.start(); time.sleep(0.2); print(m, 'alive', p.is_alive()); p.terminate(); p.join(); print(m, 'terminated', p.exitcode)
        p = ctx.Process(target=time.sleep, args=(100,)); p.start(); p.kill(); p.join(); print(m, 'killed', p.exitcode)
        with cf.ProcessPoolExecutor(3, mp_context=ctx) as ex:
            print(m, 'ppe', list(ex.map(sq, range(10))))
            fs = [ex.submit(sq, i) for i in range(20)]
            print(m, 'ascompleted', sum(f.result() for f in cf.as_completed(fs)))
        with cf.ProcessPoolExecutor(2, mp_context=ctx) as ex:
            try: ex.submit(dies, 1).result(timeout=60)
            except cf.process.BrokenProcessPool: print(m, 'broken pool')
        mgr = ctx.Manager()
        d = mgr.dict(); l = mgr.list()
        ps = [ctx.Process(target=mgrw, args=(d, l, i)) for i in range(3)]
        [p.start() for p in ps]; [p.join() for p in ps]
        print(m, 'manager', sorted(d.items()), sorted(l)); mgr.shutdown()
        from multiprocessing import shared_memory
        s = shared_memory.SharedMemory(create=True, size=64)
        p = ctx.Process(target=shm, args=(s.name,)); p.start(); p.join(); print(m, 'shm', bytes(s.buf[:5]), p.exitcode); s.close(); s.unlink()
    with cf.ThreadPoolExecutor(16) as ex: print('tpe', sum(ex.map(sq, range(1000))))

def mgrw(d, l, i): d[i] = i * 10; l.append(i)
def shm(n):
    from multiprocessing import shared_memory
    s = shared_memory.SharedMemory(name=n); s.buf[:5] = b'hello'; s.close()

if __name__ == '__main__':
    parent[0] = os.getpid()
    main()
