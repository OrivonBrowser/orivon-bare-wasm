// build: eh
// flags: -O2
// covers: f:longjmp f:sigsetjmp f:siglongjmp
// setjmp in a C++ function whose scopes hold objects, as every C++ user of libpng and libjpeg has it: a jump back leaves them alone, with
// their values, and each is destroyed once, when its scope ends. The jump comes from a call beside a try, in it, in a loop, and after an exception.
#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#define N __attribute__((noinline))
static jmp_buf jump; static sigjmp_buf signal_jump; static int living;
struct Guard { const char *name; Guard(const char *n) : name(n) { living++; } Guard(const Guard &) = delete; ~Guard() { living--; printf(" ~%s", name); } };
struct Plain { double d; int i; ~Plain() { printf(" ~plain %g %d", d, i); } };
N static void fail(int k) { if (k > 0) longjmp(jump, k); if (k < 0) throw k; }
N static int decode(int k) {
	std::vector<int> rows(1000, 3); Guard guard("rows"); std::string name = "a name long enough to lie on the heap, surely"; long long wide = k * 10000000000LL; double part = k / 4.0;
	if (int why = setjmp(jump)) { printf("failed %d: %zu %d %s %lld %g", why, rows.size(), rows[999], name.c_str(), wide, part); return -1; }
	fail(k); return rows[5];
}
// No call before the setjmp but one in the scope.
N static int plain(int k) { Plain p{k * 0.5, k}; int more[8]; for (int i = 0; i < 8; i++) more[i] = i * k; if (setjmp(jump)) return more[7] + p.i; fail(k); return more[1]; }
N static int caught(int k) {
	auto kept = std::make_unique<int[]>(50); for (int i = 0; i < 50; i++) kept[i] = i * 2; std::vector<double> sums(4, 0.25); int r = 0; double scale = k * 1.5;
	if (setjmp(jump)) { printf("jumped %d %g %g", kept[49], sums[3], scale); return -2; }
	try { Guard g("inside"); fail(k); r = 1; } catch (int e) { Guard g("caught"); r = kept[-e]; if (e == -7) fail(9); } 
	try { std::string t(40, 'x'); fail(k > 50 ? k : 0); r += t.size(); } catch (...) { r = -3; }
	return r;
}
N static int turns(int n) {
	std::string all; int volatile done = 0;
	for (int i = 0; i < n; i++) {
		std::string one = "turn " + std::to_string(i) + " with a tail that is not short;"; Guard g("turn"); int base = i * 11;
		if (setjmp(jump) == 0) { std::vector<char> room(100 + i, 'r'); room.clear(); fail(i % 2); all += one; } else { all += "(" + one.substr(0, 6) + std::to_string(base) + ")"; done = done + 1; }
	}
	printf(" %s", all.c_str()); return done;
}
N static int scopes(int n) {
	Guard outer("outer"); volatile int k = 0;
	{ Guard inner("inner"); int size = n + 3; char *room = static_cast<char *>(alloca(size)); for (int i = 0; i < size; i++) room[i] = 'a' + i;
		if (sigsetjmp(signal_jump, 1)) k = k + 1;
		if (k < 3) siglongjmp(signal_jump, 1);
		printf("%.*s after %d", size, room, k); }
	return living;
}
// A constructor and a destructor written outside the class have two names each.
struct Named { std::string s; int n; Named(const char *p, int k); ~Named(); }; N Named::Named(const char *p, int k) : s(p), n(k) { living++; } N Named::~Named() { living--; printf(" ~%s %d", s.c_str(), n); }
N static int two_names(int k) { Named a("the first of two, on the heap", k); if (setjmp(jump)) return a.n + static_cast<int>(a.s.size()); Named b("the second of two, on the heap", k); fail(k); return b.n; }
struct Reader { std::vector<unsigned char> out; std::string error; jmp_buf back; N static void give_up(Reader *r) { r->error = "bad data"; longjmp(r->back, 1); }
	N bool read(const unsigned char *p, int n) { std::vector<unsigned char> line(n); if (setjmp(back)) { out.clear(); line.resize(1); return false; } for (int i = 0; i < n; i++) { if (p[i] == 255) give_up(this); line[i] = p[i] * 2; } out.insert(out.end(), line.begin(), line.end()); return true; } };
int main() {
	for (int k : {0, 4}) printf(" -> %d\n", decode(k));
	for (int k : {0, 6}) printf(" -> %d\n", plain(k));
	for (int k : {0, 5, -3, -7, 60}) printf(" -> %d\n", caught(k));
	for (int k : {0, 3}) printf(" -> %d\n", two_names(k));
	printf(" -> %d\n", turns(4)); printf(" -> %d\n", scopes(3));
	Reader r; const unsigned char good[] = {1, 2, 3}, bad[] = {1, 255, 3};
	for (int i = 0; i < 2000; i++) { r.read(good, 3); r.read(bad, 3); } r.read(good, 3); printf("%zu %d %s, living %d\n", r.out.size(), r.out[2], r.error.c_str(), living);
	return 0;
}
