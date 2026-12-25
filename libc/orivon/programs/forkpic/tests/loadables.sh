# loadables.sh <folder> <name>...: loads each builtin of bash's examples/loadables, then uses them.
dir=$1; shift
for name; do
  enable -f "$dir/$name" "$name" || echo "not loaded: $name"
  [ "$(type -t "$name")" = builtin ] || echo "not a builtin: $name"
done
enable -f "$dir/truefalse" true false || echo "not loaded: truefalse"
mkdir -p d/e && echo "made"
printf 'a:b:c\nd:e:f\n' > d/file
echo "$(<d/file)"
cut -d: -f2 d/file
head -n 1 d/file
basename /x/y.c .c; dirname /x/y.c
seq 1 3 | tee d/copy
ln -s file d/link; realpath d/link | sed 's,.*/d/,d/,'
finfo -s d/file
stat d/file && echo "size ${STAT[size]} type ${STAT[type]}"
printenv HOME; uname -s
true && echo yes; false || echo no
sleep 0.2 && echo slept
TZ=UTC0 strftime '%Y-%m-%d' 0
mkfifo d/pipe && { echo through > d/pipe & read -r line < d/pipe; echo $line; wait; }
a=(); IFS= csv -a a 'one,"two, three",four'; echo "${#a[@]} ${a[1]}"
dsv -d : -a a 'p:q:r'; echo "${a[2]}"
# In a subshell and a command substitution the loaded builtins are there, and loading another works.
( seq 3 3; enable -f "$dir/basename" basename; basename /p/q )
echo "$( dirname /m/n )"
pipe=$(seq 1 5 | cut -c1 | tee d/copy2 | head -n 2); echo $pipe
tty < /dev/null; echo "tty $?"
pathchk d/file && echo fine
sync && echo synced
unlink d/link && rm d/file d/copy d/copy2 d/pipe && rmdir d/e d && echo removed
for name; do enable -d "$name" || echo "not removed: $name"; done
type -t basename; echo "end"
