Bare.on('uncaughtException', (err) => console.log('uncaught', err.message)).on('unhandledRejection', (err) => console.log('unhandled', err.message))
require('./throw-top-module.mjs')
console.log('never')
