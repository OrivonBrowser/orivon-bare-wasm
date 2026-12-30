// covers: s:shell
import { tools } from './lib.mjs'
export default async function (h) {
  const { cp, fs, path, kid, dir } = h
  const t = tools(h)
  const { say, go, exec, sync, throwing } = t
  await fs.promises.writeFile(path.join(dir, 'words'), 'pear\napple\nfig\napple\n')
  await fs.promises.writeFile(path.join(dir, 'a.txt'), 'A\n')
  await fs.promises.writeFile(path.join(dir, 'b.txt'), 'B\n')
  const lines = [
    'echo plain', 'echo "a  b" \'c  d\'', 'echo $HOME_X ${A_VAR} "$A_VAR" \'$A_VAR\'', 'echo ${NOPE:-fallback} ${#A_VAR}', 'echo one && echo two || echo three', 'false || echo recovered', 'true; false; echo $?',
    'sort words | uniq -c', 'sort -u words | wc -l', 'head -n 2 words | tail -n 1', 'grep -c apple words', 'sed "s/apple/plum/" words', "awk '{ n += length($0) } END { print n }' words", 'cat a.txt b.txt > both && cat < both', 'echo more >> both; cat both',
    'echo *.txt', 'ls *.txt', 'printf "%s|" x y z; echo', 'printf "%05d\\n" 42', 'for f in a.txt b.txt; do echo "<$f>"; done', 'if [ -f words ]; then echo yes; else echo no; fi', 'i=0; while [ $i -lt 3 ]; do i=$((i+1)); echo $i; done',
    'x=$(cat a.txt); echo "[$x]"', 'echo `echo back`', 'echo err >&2', 'echo both 2>&1 1>/dev/null', 'cat nope', 'exit 12', '(exit 3) ; echo $?', 'cd /; cd - >/dev/null; basename "$PWD" | cut -c1-2', 'test -d . && echo dir', 'echo a; # a comment',
    'case apple in a*) echo starts;; *) echo other;; esac', 'f() { echo "in f $1"; }; f arg', 'set -e; false; echo not-here', 'set -- p q; echo $# "$2"', 'cat <<END\nhere $A_VAR\nEND', 'read a b <<END\n1 2 3\nEND\necho "$b"', 'echo {1,2}', 'echo ~ | head -c 1', 'sleep 0.2 & wait; echo waited', 'yes | head -n 3', 'seq 3 | xargs -n1 echo n', 'find . -name "?.txt" | sort',
    'echo $(( 7 / 2 )) $(( 1 << 4 ))', 'tr a-z A-Z < words | head -1', 'mkdir -p d/e && touch d/e/f && ls d/e && rm -r d', 'cp a.txt c && mv c d2 && cat d2 && rm d2', 'env | grep "^A_VAR="', 'export B_VAR=2; env | grep "^B_VAR="',
    'unterminated "', 'echo | |', '| x'
  ]
  const env = { ...process.env, A_VAR: 'value of a', HOME_X: 'hx' }
  for (const line of lines) {
    const r = await t.called(`line ${line}`, (cb) => cp.exec(line, { cwd: dir, env }, cb))
    if (r !== undefined) say(`line ${JSON.stringify(line)}`, r.error ? String(r.error.code) : '0', t.text(r.stdout), line === 'cat nope' || line.startsWith('unterm') || line.endsWith('|') || line.startsWith('|') ? 'err' : t.text(r.stderr))
  }
  // The program from a line.
  await exec('line program', (cb) => cp.exec(`${kid} args "a b" 'c' d\\ e "$A_VAR" $A_VAR`, { env }, cb))
  await exec('line program redirect', (cb) => cp.exec(`${kid} say out err > o 2> e; cat o; echo; cat e`, { cwd: dir }, cb))
  await exec('line program pipes', (cb) => cp.exec(`${kid} sayln hello | ${kid} cat | ${kid} count`, cb))
  await exec('line program head', (cb) => cp.exec(`${kid} out 10000000 | head -c 5`, cb))
  await exec('line program exit', (cb) => cp.exec(`${kid} exit 9; echo $?`, cb))
  await exec('line program kill', (cb) => cp.exec(`${kid} segv; echo $?`, cb))
  // shell: true and a path.
  await go('shell true args', ['two   words', '$A_VAR', '| wc -w'], { shell: true, env }, { program: 'echo' })
  await go('shell true line', [], { shell: true }, { program: 'echo a && echo b' })
  await go('shell /bin/sh', [], { shell: '/bin/sh' }, { program: 'echo $0' })
  await go('shell sh', [], { shell: 'sh' }, { program: 'echo by name' })
  await go('shell false', ['$X'], { shell: false }, { program: kid })
  await go('shell empty string', ['x'], { shell: '' }, { program: kid })
  await go('shell missing', [], { shell: '/bin/no-such-shell' }, { program: 'echo' })
  throwing('shell number', () => cp.spawn('echo', [], { shell: 5 }))
  const c = cp.spawn('echo', ['x'], { shell: true })
  say('shell spawnfile', c.spawnfile, c.spawnargs)
  await t.watch(c)
  await exec('execFile shell', (cb) => cp.execFile('echo', ['$A_VAR', 'b'], { shell: true, env }, cb))
  sync('execFileSync shell', () => cp.execFileSync('echo $A_VAR', { shell: true, env, encoding: 'utf8' }))
  sync('spawnSync shell', () => cp.spawnSync('echo', ['a;', 'echo b'], { shell: true, encoding: 'utf8' }))
  sync('execSync shell option', () => cp.execSync('echo $0', { shell: '/bin/sh', encoding: 'utf8' }))
  await exec('exec shell false', (cb) => cp.exec('echo still a shell', { shell: false }, cb))
  await go('sh -c', ['-c', 'echo "$0 $1 $#"', 'zero', 'one'], {}, { program: 'sh' })
  await go('sh script stdin', [], {}, { program: 'sh', keep: true, give: (child) => child.stdin.end('echo from stdin\nexit 5\n') })
  await fs.promises.writeFile(path.join(dir, 's.sh'), 'echo "script $1"; exit 2\n')
  await go('sh script file', ['s.sh', 'arg'], { cwd: dir }, { program: 'sh' })
  await go('shell kill', [], { shell: true }, { program: 'echo up; sleep 3', give: (child) => t.printed(child, 'up').then(() => child.kill()) })
  await go('shell timeout', [], { shell: true, timeout: 500 }, { program: 'sleep 3' })
  await go('shell stdin', [], { shell: true }, { program: 'read x; echo "read $x"', keep: true, give: (child) => child.stdin.end('line\n') })
  await go('shell fd', [], { shell: true, stdio: ['ignore', 'pipe', 'pipe'] }, { program: 'echo o; echo e >&2' })
}
