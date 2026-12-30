// C++ in a program with shared libraries and fork: the standard library on both sides of a library boundary, virtual
// calls and dynamic_cast across it, threads, static objects, and a fork whose child goes on using all of them.
// build: forkpic
// lib: shapes
// covers: f:dlerror
#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstdio>
#include <dlfcn.h>
#include <iostream>
#include <map>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

struct Shape {
  virtual ~Shape() = default;
  virtual std::string name() const = 0;
  virtual int sides() const = 0;
};
struct Named { virtual ~Named() = default; int tag = 7; };

#ifdef LIB_shapes

struct Square : Shape, Named {
  std::string name() const override { return "square"; }
  int sides() const override { return 4; }
};
static std::map<std::string, int> built;

extern "C" Shape *make_shape() {
  built["square"]++;
  return new Square;
}
extern "C" int count_built() { return built["square"]; }
extern "C" void sort_words(std::vector<std::string> &words) { std::sort(words.begin(), words.end()); }
extern "C" int fork_in_library() {
  std::string kept = "kept by the library";
  pid_t child = fork();
  if (child == 0) {
    std::cout << "child in library: " << kept << ", built " << count_built() << std::endl;
    _exit(3);
  }
  int status = 0;
  waitpid(child, &status, 0);
  return WEXITSTATUS(status) + static_cast<int>(kept.size());
}

#else

static void report(const char *who, Shape &shape) {
  Named *named = dynamic_cast<Named *>(&shape);
  std::cout << who << ": " << shape.name() << " " << shape.sides() << " tag " << (named ? named->tag : -1) << std::endl;
}

int main() {
  void *library = dlopen("./shapes.so", RTLD_NOW);
  if (!library) { std::puts(dlerror()); return 1; }
  auto make = reinterpret_cast<Shape *(*)()>(dlsym(library, "make_shape"));
  auto built = reinterpret_cast<int (*)()>(dlsym(library, "count_built"));
  auto sort = reinterpret_cast<void (*)(std::vector<std::string> &)>(dlsym(library, "sort_words"));
  auto forking = reinterpret_cast<int (*)()>(dlsym(library, "fork_in_library"));

  std::unique_ptr<Shape> shape(make());
  report("parent", *shape);
  std::vector<std::string> words = {"pear", "apple", "a word too long to be kept inside the string object"};
  sort(words);
  for (const auto &word : words) std::cout << word << std::endl;

  std::atomic<int> sum{0};
  std::vector<std::thread> threads;
  for (int i = 1; i <= 4; i++) threads.emplace_back([&sum, i] { sum += i; });
  for (auto &thread : threads) thread.join();
  std::cout << "threads " << sum << std::endl;

  std::cout << "from the library's fork: " << forking() << std::endl;
  pid_t child = fork();
  if (child == 0) {
    std::unique_ptr<Shape> second(make());
    report("child", *second);
    std::ostringstream text;
    text << "child built " << built() << ", word " << words[1];
    std::cout << text.str() << std::endl;
    _exit(0);
  }
  waitpid(child, nullptr, 0);
  std::cout << "parent built " << built() << std::endl;
  // What nothing catches ends the program the same way whether the library threw it or gave up on it.
  child = fork();
  if (child == 0) { std::vector<int> none; std::cout << none.at(1) << std::endl; _exit(0); }
  int status = 0;
  waitpid(child, &status, 0);
  std::cout << "at() past the end: " << (WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT ? "SIGABRT" : "other") << std::endl;
  std::cout << "nothrow " << (new (std::nothrow) char[0x7fffffff] == nullptr) << std::endl;
  return 0;
}

#endif
