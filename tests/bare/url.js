const u = new URL('../b?x=1&y=%20#h', 'https://user:pw@\u00e9xample.com:8080/a/c/')
console.log(u.href, u.host, u.pathname, u.searchParams.get('y'))
u.searchParams.append('z', 'a b')
u.hash = ''
console.log(u.href)
try {
  new URL('nope')
} catch (err) {
  console.log(err.name, err.code)
}
