let left = 2
Bare.on('beforeExit', () => {
  console.log('beforeExit', left)
  if (left-- > 0) setTimeout(() => console.log('kept alive'), 5)
})
