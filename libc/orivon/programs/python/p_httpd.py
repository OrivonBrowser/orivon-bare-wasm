import http.server, threading, urllib.request, functools, os, sys, json, socketserver
os.makedirs('site', exist_ok=True); open('site/a.txt', 'w').write('A' * 200000); open('site/index.html', 'w').write('<p>idx')
class H(http.server.SimpleHTTPRequestHandler):
    def log_message(s, *a): pass
    def do_POST(s):
        n = int(s.headers['content-length']); b = s.rfile.read(n)
        s.send_response(200); s.send_header('content-length', str(n)); s.end_headers(); s.wfile.write(b)
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(H, directory='site'))
t = threading.Thread(target=srv.serve_forever, daemon=True); t.start()
base = 'http://127.0.0.1:%d' % srv.server_address[1]
def get(p, **kw):
    with urllib.request.urlopen(base + p, **kw) as r: return r.status, r.headers['content-type'], len(r.read())
import concurrent.futures as cf
with cf.ThreadPoolExecutor(20) as ex: print(set(ex.map(get, ['/a.txt'] * 100)))
print(get('/'), get('/index.html'))
with urllib.request.urlopen(urllib.request.Request(base + '/x', data=os.urandom(1000000))) as r: print('post', len(r.read()))
try: get('/nope')
except urllib.error.HTTPError as e: print(e.code)
import http.client
c = http.client.HTTPConnection('127.0.0.1', srv.server_address[1]); c.request('GET', '/a.txt'); r = c.getresponse(); print(r.status, len(r.read())); c.close()
srv.shutdown(); srv.server_close(); print('closed')
import socketserver, socket
class E(socketserver.BaseRequestHandler):
    def handle(s): s.request.sendall(s.request.recv(100).upper())
for cls in (socketserver.ThreadingTCPServer, socketserver.ForkingTCPServer):
    with cls(('127.0.0.1', 0), E) as sv:
        th = threading.Thread(target=sv.serve_forever); th.start()
        for i in range(5):
            c = socket.create_connection(sv.server_address); c.sendall(b'abc'); print(cls.__name__, c.recv(10)); c.close()
        sv.shutdown(); th.join()
