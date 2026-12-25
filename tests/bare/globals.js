for (const name of ['Bare', 'Buffer', 'URL', 'URLSearchParams', 'console', 'setTimeout', 'setImmediate', 'queueMicrotask', 'structuredClone', 'process', 'WebAssembly']) {
  console.log(name, typeof globalThis[name])
}
console.log(typeof require, typeof module, typeof exports, Object.keys(Bare).sort().join(' '))
