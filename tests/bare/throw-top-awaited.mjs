console.log('before')
await null
throw new RangeError('after an await')
