console.log('before')
Promise.reject(new Error('nobody waits'))
setTimeout(() => console.log('never'), 50)
