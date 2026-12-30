import { createServer } from 'node:http'
import { spawn } from 'node:child_process'
const root = '/tmp/git/srv', backend = process.argv[3]
createServer((req, res) => {
  const [path, query = ''] = req.url.split('?')
  const env = { ...process.env, GIT_PROJECT_ROOT: root, GIT_HTTP_EXPORT_ALL: '1', PATH_INFO: path, QUERY_STRING: query, REQUEST_METHOD: req.method, CONTENT_TYPE: req.headers['content-type'] ?? '', REMOTE_USER: 'a', REMOTE_ADDR: '127.0.0.1', HTTP_CONTENT_ENCODING: req.headers['content-encoding'] ?? '', HTTP_GIT_PROTOCOL: req.headers['git-protocol'] ?? '', GIT_PROTOCOL: req.headers['git-protocol'] ?? '' }
  if (req.headers['content-length']) env.CONTENT_LENGTH = req.headers['content-length']
  console.log(req.method, req.url, req.headers['transfer-encoding'] ?? req.headers['content-length'] ?? '')
  const c = spawn(backend, [], { env })
  req.pipe(c.stdin)
  let head = Buffer.alloc(0), sent = false
  c.stdout.on('data', (d) => {
    if (sent) return res.write(d)
    head = Buffer.concat([head, d]); const at = head.indexOf('\r\n\r\n'); if (at < 0) return
    sent = true; let status = 200
    for (const l of head.subarray(0, at).toString().split('\r\n')) { const i = l.indexOf(':'); const k = l.slice(0, i), v = l.slice(i + 1).trim(); if (k === 'Status') status = parseInt(v); else res.setHeader(k, v) }
    res.writeHead(status); res.write(head.subarray(at + 4))
  })
  c.stderr.pipe(process.stderr)
  c.on('close', () => res.end())
}).listen(Number(process.argv[2]), '127.0.0.1')
