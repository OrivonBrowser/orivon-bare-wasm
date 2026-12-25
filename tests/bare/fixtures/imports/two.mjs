const { name } = await import('./one.mjs')
console.log('two runs after', name, import.meta.url.endsWith('two.mjs'))
export default 2
