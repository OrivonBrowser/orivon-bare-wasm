export GIT_AUTHOR_NAME=a GIT_AUTHOR_EMAIL=a@x GIT_COMMITTER_NAME=c GIT_COMMITTER_EMAIL=c@x GIT_AUTHOR_DATE='1700000000 +0000' GIT_COMMITTER_DATE='1700000000 +0000' GIT_CONFIG_NOSYSTEM=1 GIT_PAGER=cat
D=$(mktemp -d ${TMPDIR:-/tmp}/n.XXXXXX); export HOME=$D; cd $D
for u in git://127.0.0.1:19418/r.git http://127.0.0.1:18080/r.git http://localhost:18080/r.git; do
 echo "== $u"
 git ls-remote $u; echo $?
 rm -rf c; git clone -q $u c; echo $?; cd c; git rev-parse HEAD; git fsck --full 2>&1; echo $?; ls | wc -l; wc -c < big
 git checkout -q -b br-$(echo $u | cksum | cut -d' ' -f1)-$1; echo $1 > new-$1; git add new-$1; git commit -qm push-$1; git push -q origin HEAD 2>&1; echo push $?; git fetch -q; echo fetch $?
 git clone -q --depth 1 $u ../shallow; echo $?; git -C ../shallow log --oneline | wc -l; rm -rf ../shallow; cd ..
done
git clone -q http://127.0.0.1:18080/nothing.git n 2>&1; echo $?
git clone -q git://127.0.0.1:19418/nothing.git n 2>&1; echo $?
git clone -q http://127.0.0.1:1/r.git n 2>&1; echo $?
git clone -q git://127.0.0.1:1/r.git n 2>&1; echo $?
