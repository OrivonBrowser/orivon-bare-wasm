module.exports = (name) => import(name)
module.exports.text = (name) => new Function('name', 'return import(name)')(name)
