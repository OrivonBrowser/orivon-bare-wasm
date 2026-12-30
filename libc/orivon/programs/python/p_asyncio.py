import asyncio, sys, os, signal, socket, tempfile

async def echo(r, w):
    while data := await r.read(4096):
        w.write(data); await w.drain()
    w.close()

async def main():
    srv = await asyncio.start_server(echo, '127.0.0.1', 0)
    port = srv.sockets[0].getsockname()[1]
    async def client(i):
        r, w = await asyncio.open_connection('127.0.0.1', port)
        payload = bytes([i % 256]) * (100000 + i)
        w.write(payload); await w.drain(); w.write_eof()
        got = await r.read()
        w.close(); await w.wait_closed()
        return got == payload
    print('tcp', all(await asyncio.gather(*[client(i) for i in range(40)])))
    srv.close(); await srv.wait_closed()
    us = os.path.join(tempfile.mkdtemp(), 's')
    srv = await asyncio.start_unix_server(echo, us)
    r, w = await asyncio.open_unix_connection(us); w.write(b'hi'); w.write_eof(); print('unix', await r.read()); srv.close(); await srv.wait_closed()
    p = await asyncio.create_subprocess_exec(sys.executable, '-c', 'import sys; sys.stdout.write(sys.stdin.read().upper()); sys.exit(3)', stdin=-1, stdout=-1, stderr=-1)
    out, err = await p.communicate(b'abc' * 100000)
    print('exec', len(out), out[:6], err, p.returncode)
    p = await asyncio.create_subprocess_shell('echo $((6*7)); echo oops >&2', stdout=-1, stderr=-1)
    print('shell', await p.communicate(), p.returncode)
    ps = [await asyncio.create_subprocess_exec(sys.executable, '-c', f'import time; time.sleep({0.3 if i%2 else 0.1}); print({i})', stdout=-1) for i in range(6)]
    res = await asyncio.gather(*[p.communicate() for p in ps])
    print('many', [r[0].strip() for r in res])
    p = await asyncio.create_subprocess_exec(sys.executable, '-c', 'import time; print("go", flush=True); time.sleep(100)', stdout=-1)
    print('line', await p.stdout.readline()); p.terminate(); print('term', await p.wait())
    p = await asyncio.create_subprocess_exec(sys.executable, '-c', 'import time; time.sleep(100)')
    p.kill(); print('kill', await p.wait())
    loop = asyncio.get_running_loop()
    ev = asyncio.Event()
    loop.add_signal_handler(signal.SIGUSR1, ev.set)
    os.kill(os.getpid(), signal.SIGUSR1); await asyncio.wait_for(ev.wait(), 5); print('signal ok')
    class U(asyncio.DatagramProtocol):
        def connection_made(s, t): s.t = t
        def datagram_received(s, d, a): s.t.sendto(d.upper(), a)
    t, _ = await loop.create_datagram_endpoint(U, local_addr=('127.0.0.1', 0))
    addr = t.get_extra_info('sockname')
    f = loop.create_future()
    class C(asyncio.DatagramProtocol):
        def connection_made(s, t): t.sendto(b'udp')
        def datagram_received(s, d, a): f.done() or f.set_result(d)
    t2, _ = await loop.create_datagram_endpoint(C, remote_addr=addr)
    print('udp', await asyncio.wait_for(f, 5)); t.close(); t2.close()
    a, b = socket.socketpair(); a.setblocking(False); b.setblocking(False)
    await loop.sock_sendall(a, b'pair'); print('pair', await loop.sock_recv(b, 10))
    r, w = os.pipe()
    rd = asyncio.StreamReader(); await loop.connect_read_pipe(lambda: asyncio.StreamReaderProtocol(rd), os.fdopen(r, 'rb'))
    os.write(w, b'piped\n'); os.close(w); print('pipe', await rd.read())
    print('to_thread', await asyncio.to_thread(sum, range(1000)))
    try: await asyncio.wait_for(asyncio.sleep(5), 0.05)
    except TimeoutError: print('timeout')
    print('getaddrinfo', (await loop.getaddrinfo('localhost', 80, family=socket.AF_INET, type=socket.SOCK_STREAM))[0][4])

asyncio.run(main())
