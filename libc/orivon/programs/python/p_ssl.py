import ssl, socket, threading, subprocess, os, sys, urllib.request, http.server, functools
# certificate made by the test harness beside this script
here = os.path.dirname(os.path.abspath(__file__))
s = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); s.load_cert_chain(here + '/cert.pem', here + '/key.pem')
srv = socket.create_server(('127.0.0.1', 0)); port = srv.getsockname()[1]
def serve():
    for _ in range(3):
        c, _a = srv.accept()
        try:
            with s.wrap_socket(c, server_side=True) as t:
                n = 0
                while d := t.recv(65536):
                    n += len(d); t.sendall(d)
        except ssl.SSLError as e: print('server', type(e).__name__)
threading.Thread(target=serve, daemon=True).start()
cl = ssl.create_default_context(cafile=here + '/cert.pem')
for i in range(2):
    with cl.wrap_socket(socket.create_connection(('127.0.0.1', port)), server_hostname='localhost') as t:
        payload = os.urandom(300000); got = b''
        th = threading.Thread(target=t.sendall, args=(payload,)); th.start()
        while len(got) < len(payload): got += t.recv(65536)
        th.join(); print('echo', got == payload, t.version(), t.cipher()[0][:3], t.getpeercert()['subject'][0][0][1])
try: ssl.create_default_context().wrap_socket(socket.create_connection(('127.0.0.1', port)), server_hostname='localhost')
except ssl.SSLCertVerificationError as e: print('verify fail', e.verify_message)
import hashlib, hmac, secrets
print(hashlib.sha3_256(b'x').hexdigest()[:16], hashlib.blake2b(b'x').hexdigest()[:16], hashlib.pbkdf2_hmac('sha256', b'p', b's', 100000).hex()[:16], hashlib.scrypt(b'p', salt=b's', n=16384, r=8, p=1).hex()[:16])
print(len(secrets.token_bytes(32)), len(ssl.get_default_verify_paths()) > 0, ssl.OPENSSL_VERSION[:9])
import urllib.error
for url in ('https://pypi.org/simple/six/', 'http://pypi.org/'):
    try:
        with urllib.request.urlopen(url, timeout=30) as r: print('url', r.status, len(r.read()) > 100)
    except urllib.error.URLError as e: print('url err', e.reason.__class__.__name__)
# The default store is one the system has: a build pointing into its own build folder verifies nothing.
v = ssl.get_default_verify_paths()
print('store', os.path.exists(v.openssl_cafile) or os.path.isdir(v.openssl_capath))
