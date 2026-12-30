import os, subprocess, sys, venv, shutil
here = os.path.dirname(os.path.abspath(__file__))
def run(*a, **kw):
    r = subprocess.run(a, capture_output=True, text=True, **kw)
    if r.returncode: print('FAILED', a[1:4], r.returncode, r.stdout[-1500:], r.stderr[-1500:])
    return r.stdout
shutil.rmtree('v', ignore_errors=True)
venv.create('v', with_pip=True)
py = os.path.abspath('v/bin/python')
print('link', os.path.islink('v/bin/python'), os.path.exists(py))
print(run(py, '-c', 'import sys; print(sys.prefix != sys.base_prefix, sys.prefix.endswith("/v"))'))
env = dict(os.environ, PIP_CERT=here + '/ca.crt', PIP_DISABLE_PIP_VERSION_CHECK='1', PIP_NO_CACHE_DIR='1')
run(py, '-m', 'pip', 'install', 'six==1.17.0', 'requests==2.32.3', 'click==8.1.8', env=env)
print(run(py, '-c', 'import six, requests, click, idna, urllib3; print(six.__version__, requests.__version__, click.__version__)'))
print(run(py, '-c', 'import requests,sys; r=requests.get("https://pypi.org/simple/six/", verify=sys.argv[1], timeout=60); print(r.status_code, len(r.content)>100)', here + '/ca.crt'))
names = [l.split()[0].lower() for l in run(py, '-m', 'pip', 'list', env=env).splitlines()[2:]]
print(sorted(n for n in names if n in ('six','requests','click','pip','idna','urllib3','certifi','charset-normalizer')))
run(py, '-m', 'pip', 'uninstall', '-y', 'six', env=env)
r = subprocess.run([py, '-c', 'import six'], capture_output=True); print('uninstalled', r.returncode)
bin = os.path.abspath('v/bin')
print(run('/bin/sh', '-c', '. %s/activate; python -c "import sys;print(sys.prefix.endswith(\'/v\'))"; which pip | grep -c v/bin; deactivate' % bin))
print(run(bin + '/pip', '--version').split()[0], run(bin + '/pip3', 'check', env=env))
