import sqlite3, threading, os, multiprocessing as mp
db = 'x.db'
if os.path.exists(db): os.remove(db)
c = sqlite3.connect(db)
print(c.execute('pragma journal_mode=wal').fetchone())
c.execute('create table t(a integer primary key, b text)')
c.executemany('insert into t values(?,?)', [(i, 'v%d' % i) for i in range(5000)]); c.commit()
print(c.execute('select count(*), max(b) from t').fetchone())
def w(n):
    d = sqlite3.connect(db, timeout=60)
    for i in range(50):
        with d: d.execute('insert into t(b) values(?)', ('p%d' % n,))
    d.close()
ts = [threading.Thread(target=w, args=(i,)) for i in range(4)]; [t.start() for t in ts]; [t.join() for t in ts]
print('threads', c.execute('select count(*) from t').fetchone())
ctx = mp.get_context('fork'); ps = [ctx.Process(target=w, args=(i,)) for i in range(4)]; [p.start() for p in ps]; [p.join() for p in ps]
print('procs', [p.exitcode for p in ps], c.execute('select count(*) from t').fetchone())
x = sqlite3.connect(db, timeout=0); c.execute('begin immediate')
try: x.execute('begin immediate')
except sqlite3.OperationalError as e: print('locked', e)
c.rollback(); x.close()
def kid():
    d = sqlite3.connect(db); d.execute('pragma journal_mode=delete'); d.execute('begin'); d.execute('delete from t'); os._exit(0)
c.execute('pragma journal_mode=delete')
p = ctx.Process(target=kid); p.start(); p.join()
print('after killed writer', c.execute('select count(*) from t').fetchone(), c.execute('pragma integrity_check').fetchone())
c.create_function('dbl', 1, lambda v: v * 2); print(c.execute('select dbl(21)').fetchone())
m = sqlite3.connect(':memory:'); c.backup(m); print('backup', m.execute('select count(*) from t').fetchone())
print(c.execute("select sqrt(16), json_extract('{\"a\":[1,2]}', '$.a[1]')").fetchone())
c.execute('vacuum'); print('vacuum ok', os.path.getsize(db) > 1000)
