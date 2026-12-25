const Pipe = require('bare-pipe')

const server = Pipe.createServer({ ownerOnly: true }, (socket) => {
  console.log('peer is this user', typeof socket.remoteCredentials().uid)
  socket.on('data', (data) => { console.log('server got', String(data)); socket.end('pong') })
})

server.listen('/owner.sock', () => {
  const client = Pipe.createConnection('/owner.sock')
  client.on('data', (data) => console.log('client got', String(data)))
  client.on('end', () => { client.end(); server.close() })
  client.write('ping')
})
