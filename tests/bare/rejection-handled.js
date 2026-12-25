Bare.on('unhandledRejection', (reason) => console.log('rejected', reason.message))
Promise.reject(new Error('seen'))
const late = Promise.reject(new Error('late'))
late.catch((err) => console.log('caught in time', err.message))
