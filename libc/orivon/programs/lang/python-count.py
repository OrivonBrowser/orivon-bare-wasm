# python-count.py <log> [<other log>]: how many tests of a regrtest -v log passed, failed and were skipped. With a second
# log, also the tests that passed there and did not pass here.
import re, sys

LINE = re.compile(r'^(test\w*) \(([\w.]+)\)')
END = re.compile(r'(?:\.\.\. (?:[\d.]+s )?|^)(ok|FAIL|ERROR|skipped|expected failure|unexpected success)\b')

def read(path):
    found, name = {}, None
    for line in open(path, errors='replace'):
        start = LINE.match(line)
        if start:
            name = start.group(2)
            if not name.endswith(start.group(1)):
                name += '.' + start.group(1)
        head = re.match(r'^(ERROR|FAIL): (test\w*) \(([\w.]+)\)', line)
        if head:
            full = head.group(3)
            found[full if full.endswith(head.group(2)) else full + '.' + head.group(2)] = head.group(1)
            continue
        end = END.search(line)
        if end and name:
            found[name], name = end.group(1), None
    if name:
        found[name] = 'did not finish'
    return found

mine = read(sys.argv[1])
ok = [n for n, s in mine.items() if s in ('ok', 'expected failure')]
skipped = [n for n, s in mine.items() if s == 'skipped']
print(f'{len(ok)} ok, {len(mine) - len(ok) - len(skipped)} not ok, {len(skipped)} skipped')
if len(sys.argv) > 2:
    for name, state in sorted(read(sys.argv[2]).items()):
        if state == 'ok' and mine.get(name) != 'ok':
            print(f'  {name}: {mine.get(name, "not run")}')
