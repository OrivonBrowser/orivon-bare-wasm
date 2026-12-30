// build: eh
// flags: -std=c++23
// limit: 240
// covers:
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <format>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <random>
#include <regex>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>
#include <cerrno>
#include <cstring>
#include <ctime>
int main() {
  std::cout << "a "; printf("b "); std::cout << "c" << std::endl;
  std::cerr << std::unitbuf;
  int x; std::string w; double d;
  std::istringstream is("12 word 3.5e3 xx"); is >> x >> w >> d; std::cout << x << '|' << w << '|' << d << ' ' << bool(is >> x) << is.fail() << '\n';
  std::cout << std::hex << 255 << std::showbase << std::uppercase << 255 << std::dec << std::noshowbase << std::nouppercase << ' ' << std::setw(8) << std::setfill('*') << std::left << 42 << std::right << std::setfill(' ') << '|' << std::fixed << std::setprecision(3) << 3.14159 << ' ' << std::scientific << 12345.678 << std::defaultfloat << std::setprecision(17) << ' ' << 0.1 << ' ' << 1e100 << ' ' << -0.0 << ' ' << std::nan("") << ' ' << INFINITY << ' ' << std::hexfloat << 1.0 << std::defaultfloat << std::setprecision(6) << '\n';
  std::cout << 1.0L / 3 << '\n';
  { std::ofstream o("f.txt"); for (int i = 0; i < 100000; i++) o << i << '\n'; }
  { std::ifstream i("f.txt"); long long s = 0; int v; int n = 0; while (i >> v) { s += v; n++; } std::cout << n << ' ' << s << ' ' << i.eof() << '\n'; i.clear(); i.seekg(-6, std::ios::end); std::string l; std::getline(i, l); std::cout << l << ' ' << i.tellg() << '\n'; }
  { std::fstream f("g.bin", std::ios::in | std::ios::out | std::ios::trunc | std::ios::binary); f << "hello world"; f.seekp(6); f << "there"; f.seekg(0); std::string l; std::getline(f, l); std::cout << l << '\n'; f.clear(); f.seekp(100); f << "!"; f.flush(); f.seekg(0, std::ios::end); std::cout << f.tellg() << '\n'; }
  { std::ofstream a("g.bin", std::ios::app); a << "+app"; } { std::ifstream i("g.bin", std::ios::ate); std::cout << i.tellg() << '\n'; }
  { std::ifstream none("none"); std::cout << "none " << !none << ' ' << strerror(errno) << '\n'; }
  { std::ifstream dir("."); std::string s; bool ok = bool(std::getline(dir, s)); std::cout << "dir " << bool(dir.is_open()) << ok << '\n'; }
  { std::ofstream full("/dev/full"); full << std::string(100000, 'x') << std::flush; std::cout << "full " << full.good() << full.bad() << '\n'; }
  { int p[2]; (void)!pipe(p); std::thread t([&] { std::ofstream o("/proc/self/fd/" + std::to_string(p[1])); o << "through pipe\n"; o.close(); close(p[1]); }); std::ifstream i("/proc/self/fd/" + std::to_string(p[0])); std::string l; std::getline(i, l); t.join(); std::cout << l << '\n'; close(p[0]); }
  { std::regex r("(\\d+)-([a-z]+)"); std::smatch m; std::string s = "id 42-abc, 7-z"; while (std::regex_search(s, m, r)) { std::cout << m[1] << ':' << m[2] << ' '; s = m.suffix(); } std::cout << std::regex_replace("aaa", std::regex("a"), "b$&") << '\n'; try { std::regex bad("("); } catch (std::regex_error &e) { std::cout << "regex_error " << (e.code() == std::regex_constants::error_paren) << '\n'; } }
  std::cout << std::format("{:08.3f}|{:>6}|{:^6}|{:#x}|{}|{:e}", 3.14159, "ab", "cd", 255, 0.1, 1234.5) << '\n';
  char buf[64]; auto r = std::to_chars(buf, buf + 64, 1.0 / 3); std::cout << std::string(buf, r.ptr) << ' '; double back; std::from_chars(buf, r.ptr, back); std::cout << (back == 1.0 / 3) << ' ' << std::to_string(2.5) << ' ' << std::stod("0x1p4") << ' ' << std::stoll("-9223372036854775808") << '\n';
  std::mt19937_64 g(5); std::uniform_int_distribution<int> u(1, 6); std::cout << g() << ' ' << std::random_device{}() % 1 << '\n';
  std::locale c(""); std::cout << "env locale ok\n";
  { std::locale::global(std::locale("C.UTF-8")); std::wostringstream o; o << L"h\u00e9"; std::wcout.imbue(std::locale()); std::cout << o.str().size() << '\n'; std::locale::global(std::locale::classic()); }
  auto now = std::chrono::system_clock::now(); std::cout << (now.time_since_epoch() > std::chrono::hours(400000)) << '\n';
  using namespace std::chrono; std::cout << std::format("{:%F %T}", sys_seconds{1700000000s}) << ' ' << std::format("{}", year_month_day{2024y / February / 29}) << ' ' << weekday{sys_days{2024y/1/1}}.c_encoding() << '\n';
  time_t t = 1700000000; setenv("TZ", "Europe/Paris", 1); tzset(); std::tm tm; localtime_r(&t, &tm); std::cout << std::put_time(&tm, "%F %T %Z %z") << '\n';
  std::cin >> w; std::cout << "stdin [" << w << "] " << std::cin.eof() << '\n';
  std::ios::sync_with_stdio(false); std::cout << "unsynced" << '\n';
}
