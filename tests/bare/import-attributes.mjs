// An import's type attribute decides what a file with no extension is.
import data from './fixtures/plain' with { type: 'json' }

console.log(data.hello)
