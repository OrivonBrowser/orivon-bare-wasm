try {
  require('./nowhere')
} catch (err) {
  console.log(err.code)
}
