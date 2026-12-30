// build: eh
// flags: -std=c++20
// limit: 240
// covers:
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
namespace fs = std::filesystem;
#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
static void list(const char *what, const fs::path &d) {
  std::set<std::string> s;
  std::error_code ec;
  for (auto it = fs::recursive_directory_iterator(d, fs::directory_options::skip_permission_denied, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
    s.insert(it->path().lexically_relative(d).string() + (it->is_symlink() ? "@" : it->is_directory() ? "/" : ":" + std::to_string(it->file_size())));
  std::string all; for (auto &x : s) all += " " + x;
  SAY("%s:%s%s", what, all.c_str(), ec ? " error" : "");
}
#define E(expr) do { std::error_code ec; expr; SAY("%s -> %s", #expr, ec ? ec.message().c_str() : "ok"); } while (0)
static void put(const fs::path &p, const std::string &s) { std::ofstream(p) << s; }
static std::string get(const fs::path &p) { std::ifstream f(p); std::string s((std::istreambuf_iterator<char>(f)), {}); return s; }

int main() {
  umask(022);
  fs::create_directory("w"); fs::current_path("w");
  { bool made = fs::create_directories("a/b/c"), again = fs::create_directories("a/b/c/"); SAY("create_directories %d %d", made, again); }
  put("a/f", "hello"); put("a/b/g", "world!!");
  fs::create_symlink("f", "a/l"); fs::create_directory_symlink("b", "a/dl"); fs::create_symlink("nowhere", "a/dangling");
  list("tree", "a");
  SAY("status l: %d %d %d", fs::is_symlink("a/l"), fs::is_regular_file("a/l"), fs::symlink_status("a/l").type() == fs::file_type::symlink);
  SAY("dangling: exists %d symlink %d", fs::exists("a/dangling"), fs::is_symlink("a/dangling"));
  SAY("read_symlink %s", fs::read_symlink("a/l").c_str());
  fs::copy("a", "c1", fs::copy_options::recursive | fs::copy_options::copy_symlinks); list("copy recursive symlinks", "c1");
  E(fs::copy("a", "c2", fs::copy_options::recursive, ec));
  E(fs::copy("a", "c3", fs::copy_options::recursive | fs::copy_options::skip_symlinks, ec)); list("skip", "c3");
  E(fs::copy("a", "c4", ec)); list("copy plain", "c4");
  E(fs::copy_file("a/f", "a/b/g", ec));
  SAY("skip %d", fs::copy_file("a/f", "a/b/g", fs::copy_options::skip_existing));
  SAY("update %d", fs::copy_file("a/f", "a/b/g", fs::copy_options::update_existing));
  { bool over = fs::copy_file("a/f", "a/b/g", fs::copy_options::overwrite_existing); SAY("over %d %s", over, get("a/b/g").c_str()); }
  E(fs::copy_file("a/f", "a/f", fs::copy_options::overwrite_existing, ec));
  E(fs::copy_file("a/f", "a/l", fs::copy_options::overwrite_existing, ec));
  SAY("equivalent %d %d", fs::equivalent("a/f", "a/l"), fs::equivalent("a/f", "a/b/g"));
  fs::create_hard_link("a/f", "a/h"); SAY("links %ju", (uintmax_t)fs::hard_link_count("a/f"));
  fs::resize_file("a/h", 2); SAY("resized %s %ju", get("a/f").c_str(), (uintmax_t)fs::file_size("a/f"));
  fs::resize_file("a/h", 5); SAY("grown %zu", get("a/f").size());
  fs::permissions("a/f", fs::perms::owner_read, fs::perm_options::replace); SAY("perms %o", (unsigned)fs::status("a/f").permissions());
  { std::ofstream o("a/f"); SAY("open read-only for writing: %d", o.good()); }
  fs::permissions("a/f", fs::perms::owner_write | fs::perms::group_read, fs::perm_options::add); SAY("perms %o", (unsigned)fs::status("a/f").permissions());
  fs::permissions("a/f", fs::perms::group_read, fs::perm_options::remove); SAY("perms %o", (unsigned)fs::status("a/f").permissions());
  auto t = fs::file_time_type(std::chrono::seconds(100)) + std::chrono::nanoseconds(123456789);
  auto before = fs::last_write_time("a/f"); fs::last_write_time("a/f", t); SAY("time set %d, differs %d", fs::last_write_time("a/f") == t, before != t);
  struct stat st; stat("a/f", &st); SAY("mtime nsec %ld", (long)st.st_mtim.tv_nsec);
  SAY("canonical %s", fs::canonical("a/dl/g").lexically_relative(fs::current_path()).c_str());
  SAY("weakly %s", fs::weakly_canonical("a/dl/none/../x").lexically_relative(fs::current_path()).c_str());
  SAY("relative %s | %s", fs::relative("a/b/c", "a/dl").c_str(), fs::proximate("a/f", "a/b").c_str());
  SAY("absolute %d", fs::absolute("a") == fs::current_path() / "a");
  E(fs::canonical("a/dangling", ec));
  E(fs::file_size("a", ec));
  E(fs::file_size("none", ec));
  E((void)fs::status("none", ec));
  E((void)fs::exists("a/f/x", ec));
  E(fs::create_directory("a", ec));
  E(fs::create_directory("a/f", ec));
  E(fs::create_directories("a/f/x", ec));
  E(fs::create_directory("none/x", ec));
  E(fs::create_symlink("f", "a/l", ec));
  E(fs::create_hard_link("a/b", "a/b2", ec));
  E(fs::remove("a/b", ec));
  E(fs::remove("none", ec));
  E(fs::rename("a", "a/b/in", ec));
  E(fs::rename("a/b", "a/h", ec));
  E(fs::rename("a/h", "a/b", ec));
  E(fs::directory_iterator("a/f", ec));
  E(fs::current_path("a/f", ec));
  E(fs::read_symlink("a/f", ec));
  try { fs::file_size("none"); } catch (fs::filesystem_error &e) { SAY("threw %s %d", e.path1().c_str(), e.code() == std::errc::no_such_file_or_directory); }
  fs::create_symlink("loop2", "loop1"); fs::create_symlink("loop1", "loop2"); { std::error_code a, b; (void)fs::status("loop1", a); fs::canonical("loop1", b); SAY("loop %d %d", a == std::errc::too_many_symbolic_link_levels, b == std::errc::too_many_symbolic_link_levels); }
  fs::create_directory("cyc"); fs::create_directory_symlink("..", "cyc/up");
  { int n = 0; std::error_code ec; for (auto it = fs::recursive_directory_iterator("cyc", fs::directory_options::follow_directory_symlink, ec); !ec && it != fs::recursive_directory_iterator() && n < 500; it.increment(ec)) n++; SAY("cycle ended %d with error %d", n < 500, (bool)ec); }
  // entries removed and added under an iterator
  fs::create_directory("many"); for (int i = 0; i < 2000; i++) put("many/f" + std::to_string(i), "x");
  { int n = 0; for (auto &e : fs::directory_iterator("many")) { fs::remove(e.path()); n++; } SAY("removed while listing %d, left %d", n, (int)!fs::is_empty("many")); }
  auto s = fs::space("."); SAY("space %d %d", s.capacity >= s.free, s.free >= s.available && s.available > 0);
  SAY("temp is dir %d", fs::is_directory(fs::temp_directory_path()));
  mkfifo("fifo", 0600); SAY("fifo %d other %d", fs::is_fifo("fifo"), fs::is_other("fifo")); { std::error_code c; fs::copy_file("fifo", "fc", c); SAY("copy of a fifo %d", (bool)c); }
  SAY("remove_all %ju", (uintmax_t)fs::remove_all("a"));
  SAY("remove_all none %ju", (uintmax_t)fs::remove_all("a"));
  fs::current_path(".."); fs::remove_all("w"); SAY("gone %d", !fs::exists("w"));
}
