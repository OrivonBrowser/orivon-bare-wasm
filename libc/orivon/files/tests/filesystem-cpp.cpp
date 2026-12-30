// std::filesystem of the toolchain's libc++, which reads struct dirent where wasix-libc has it: folders listed, walked,
// resolved and removed.
// build: eh
// covers: f:chdir f:opendir f:readdir
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <cstdio>
#include <unistd.h>
#include <dirent.h>
namespace fs = std::filesystem;
int main() {
  if (chdir("/tmp") != 0) return 1;
  std::error_code ec;
  fs::remove_all("t", ec);
  fs::create_directories("t/d1/d2");
  std::ofstream("t/d1/f1") << "x";
  fs::create_symlink("d1", "t/link", ec); std::printf("symlink %s\n", ec.message().c_str());
  DIR *d = opendir("t"); int n = 0; while (d && readdir(d)) n++; std::printf("readdir %d\n", n); if (d) closedir(d);
  n = 0; for (auto &e : fs::directory_iterator("t", ec)) { n++; (void)e; } std::printf("iter %d %s\n", n, ec.message().c_str());
  std::printf("empty %d\n", fs::is_empty("t", ec));
  n = 0; std::set<std::string> found;
  for (auto &e : fs::recursive_directory_iterator("t")) { n++; found.insert(e.path().string()); }
  for (auto &e : found) std::printf("  %s\n", e.c_str()); std::printf("rec %d\n", n);
  auto c = fs::canonical("t/link", ec); std::printf("canonical %s %s\n", c.filename().c_str(), ec.message().c_str());
  auto r = fs::relative("t/d1/f1", "t", ec); std::printf("relative %s %s\n", r.c_str(), ec.message().c_str());
  auto w = fs::weakly_canonical("t/nope/x", ec); std::printf("weakly %d %s\n", w.has_filename(), ec.message().c_str());
  char buf[4096]; char *rp = realpath("t/link/f1", buf); std::printf("realpath %s\n", rp ? "ok" : "fail");
  auto k = fs::remove_all("t", ec); std::printf("remove_all %ju %s\n", (uintmax_t)k, ec.message().c_str());
}
