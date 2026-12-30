// build: fork
// flags: -std=c++20
// limit: 240
// covers:
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <future>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>
#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
struct Noisy { const char *n; Noisy(const char *n) : n(n) {} ~Noisy() { SAY("gone %s", n); } };
static Noisy st("static");
static int wait_for(pid_t p) { int s; waitpid(p, &s, 0); return WIFEXITED(s) ? WEXITSTATUS(s) : 128 + WTERMSIG(s); }

int main() {
  thread_local Noisy tl("main tl");
  { // fork in a try, throw in both
    Noisy a("frame");
    try { Noisy b("inner"); pid_t p = fork(); if (p == 0) { a.n = "frame (child)"; b.n = "inner (child)"; throw std::runtime_error("child"); } SAY("child ended %d", wait_for(p)); throw std::runtime_error("parent"); }
    catch (std::runtime_error &e) { SAY("caught %s", e.what()); if (std::string(e.what()) == "child") _exit(4); }
  }
  // fork inside a catch: both rethrow
  try { try { throw std::string("held"); } catch (...) { pid_t p = fork(); if (p == 0) { try { throw; } catch (std::string &s) { SAY("child rethrew %s", s.c_str()); _exit(0); } } wait_for(p); throw; } }
  catch (std::string &s) { SAY("parent rethrew %s", s.c_str()); }
  // fork with a saved exception_ptr
  std::exception_ptr ep = std::make_exception_ptr(std::logic_error("kept"));
  if (pid_t p = fork(); p == 0) { try { std::rethrow_exception(ep); } catch (std::logic_error &e) { SAY("child %s", e.what()); } _exit(0); } else wait_for(p);
  // fork from a destructor during unwinding
  try { struct F { ~F() { pid_t p = fork(); if (p == 0) return; int s; waitpid(p, &s, 0); SAY("child of dtor %d", WEXITSTATUS(s)); } }; F f; throw 5; }
  catch (int i) { static pid_t self; SAY("caught %d", i); }
  if (getppid() != 1) { static int once; }
  return 0;
}
