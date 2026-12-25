console.log('before')
function deep() {
  throw new TypeError('not today')
}
setTimeout(deep, 1)
setTimeout(() => console.log('never'), 50)
