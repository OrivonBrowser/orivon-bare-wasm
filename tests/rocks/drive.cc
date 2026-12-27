// drive.cc: RocksDB itself, driven the way librocksdb drives it, with no Bare. Usage: drive <mode> <folder> [name=number ...]
//   full     open, write, flush, compact, close, reopen, read all; column families and snapshots. A number for every step
//   crash    write for ever, printing `synced <n>` after each batch that was synced. For a runner to kill
//   verify   reopen, and check that every key up to synced=<n> is there and right, and that no batch is there in part
//   hold     open, print `held`, keep it for ms=<n>
//   refused  open, and succeed only if the database is locked by somebody else
//   pair     open, start program=<path> of its own as `refused`, which must be, then close and start it as `hold`, which must open
//   again    open and close n=<n> times: what does not come back shows as memory
//   large    a file past 4 GiB: written, and read back at both sides of the 32-bit edge
//   crowded  make n=<n> caches, each of which maps its table, while takers=<n> threads take memory: no byte is held twice
#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <rocksdb/advanced_cache.h>
#include <rocksdb/cache.h>
#include <rocksdb/db.h>
#include <rocksdb/env.h>
#include <rocksdb/file_system.h>
#include <rocksdb/table.h>
#include <rocksdb/write_batch.h>

using namespace rocksdb;

static std::map<std::string, long long> given;
static long long arg(const char *name, long long fallback) {
  auto it = given.find(name);
  return it == given.end() ? fallback : it->second;
}

[[noreturn]] static void fail(const std::string &what) {
  printf("FAIL %s\n", what.c_str());
  fflush(stdout);
  _exit(1);
}
static void ok(const Status &s, const char *what) {
  if (!s.ok()) fail(std::string(what) + ": " + s.ToString());
}

static double now() {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
static double last;

static long memory() {  // MiB
#ifdef __wasm__
  return (long)(__builtin_wasm_memory_size(0) / 16);
#else
  long kb = 0;
  if (FILE *f = fopen("/proc/self/status", "r")) {
    char line[256];
    while (fgets(line, sizeof line, f)) sscanf(line, "VmRSS: %ld kB", &kb);
    fclose(f);
  }
  return kb / 1024;
#endif
}
static int handles() {
  int n = 0;
  for (int fd = 0; fd < 1024; fd++) n += fcntl(fd, F_GETFD) != -1;
  return n;
}
static void step(const char *name) {
  double t = now();
  printf("%-22s %8.0f ms  %5ld MiB  %3d handles\n", name, t - last, memory(), handles());
  fflush(stdout);
  last = now();
}

// The options librocksdb sets when the caller sets none (its rocksdb__default_options).
static Options options() {
  Options o;
  o.create_if_missing = true;
  o.create_missing_column_families = true;
  o.max_background_jobs = (int)arg("jobs", 2);
  o.max_open_files = (int)arg("files", -1);
  o.max_file_opening_threads = (int)arg("openers", 16);
  o.wal_recovery_mode = WALRecoveryMode::kPointInTimeRecovery;
  o.write_buffer_size = (size_t)arg("buffer", 64 << 20);
  o.target_file_size_base = (uint64_t)arg("table", 64 << 20);
  o.compaction_style = kCompactionStyleLevel;
  if (arg("blobs", 0)) {
    o.enable_blob_files = true;
    o.min_blob_size = 4096;
  }
  BlockBasedTableOptions t;
  t.block_size = 4096;
  t.format_version = 6;
  t.block_cache = NewLRUCache(32 << 20);
  o.table_factory.reset(NewBlockBasedTableFactory(t));
  return o;
}

static std::string key(uint64_t i) {
  char b[24];
  snprintf(b, sizeof b, "key-%016" PRIx64, i * 0x9E3779B97F4A7C15ull);
  return b;
}
static std::string value(uint64_t i) {
  std::string v(100, 0);
  uint64_t x = i + 1;
  for (auto &c : v) {
    x ^= x << 13, x ^= x >> 7, x ^= x << 17;
    c = (char)x;
  }
  return v;
}

static int full(const std::string &dir) {
  const uint64_t n = (uint64_t)arg("n", 100000);
  Options o = options();
  DestroyDB(dir, o);
  std::vector<std::string> names = {kDefaultColumnFamilyName, "one", "two"};
  std::vector<ColumnFamilyDescriptor> families;
  for (auto &name : names) families.emplace_back(name, o);
  std::vector<ColumnFamilyHandle *> h;
  std::unique_ptr<DB> db;
  last = now();
  step("start");
  ok(DB::Open(o, dir, families, &h, &db), "open");
  step("open");

  for (uint64_t i = 0; i < n;) {
    WriteBatch b;
    for (int k = 0; k < 100 && i < n; k++, i++) {
      b.Put(h[0], key(i), value(i));
      if (i % 10 == 0) b.Put(h[1], key(i), "one");
      if (i % 20 == 0) b.Put(h[2], key(i), "two");
    }
    ok(db->Write(WriteOptions(), &b), "write");
  }
  step("write");
  ok(db->Flush(FlushOptions(), h), "flush");
  step("flush");

  const Snapshot *snap = db->GetSnapshot();
  for (uint64_t i = 0; i < n; i += 2) ok(db->Put(WriteOptions(), h[0], key(i), "new"), "put");
  for (uint64_t i = 1; i < n; i += 100) ok(db->Delete(WriteOptions(), h[0], key(i)), "delete");
  step("overwrite half");
  ReadOptions old;
  old.snapshot = snap;
  std::string v;
  for (uint64_t i = 0; i < n; i += 7) {
    ok(db->Get(old, h[0], key(i), &v), "snapshot get");
    if (v != value(i)) fail("a snapshot saw a later write");
  }
  step("read snapshot");
  db->ReleaseSnapshot(snap);
  ok(db->CompactRange(CompactRangeOptions(), h[0], nullptr, nullptr), "compact");
  step("compact");

  uint64_t files = 0, bytes = 0;
  std::vector<LiveFileMetaData> live;
  db->GetLiveFilesMetaData(&live);
  for (auto &f : live) files++, bytes += f.size;
  printf("%-22s %8" PRIu64 " files, %" PRIu64 " bytes\n", "tables", files, bytes);
  for (auto f : h) ok(db->DestroyColumnFamilyHandle(f), "family");
  h.clear();
  last = now();
  ok(db->Close(), "close");
  db.reset();
  step("close");

  ok(DB::Open(o, dir, families, &h, &db), "reopen");
  step("reopen");
  for (uint64_t i = 0; i < n; i++) {
    Status s = db->Get(ReadOptions(), h[0], key(i), &v);
    if (i % 100 == 1) {
      if (!s.IsNotFound()) fail("a deleted key is there");
      continue;
    }
    ok(s, "get");
    if (v != (i % 2 == 0 ? "new" : value(i))) fail("wrong value of key " + std::to_string(i));
  }
  step("read all");
  uint64_t seen[3] = {0, 0, 0};
  for (int f = 0; f < 3; f++) {
    std::unique_ptr<Iterator> it(db->NewIterator(ReadOptions(), h[f]));
    std::string before;
    for (it->SeekToFirst(); it->Valid(); it->Next()) {
      if (it->key().ToString() <= before) fail("keys out of order");
      before = it->key().ToString();
      seen[f]++;
    }
    ok(it->status(), "iterate");
  }
  if (seen[0] != n - (n + 98) / 100 || seen[1] != (n + 9) / 10 || seen[2] != (n + 19) / 20)
    fail("counts " + std::to_string(seen[0]) + " " + std::to_string(seen[1]) + " " + std::to_string(seen[2]));
  step("iterate");
  for (auto f : h) ok(db->DestroyColumnFamilyHandle(f), "family");
  ok(db->Close(), "close");
  db.reset();
  step("end");
  puts("PASS");
  return 0;
}

// Batch b holds the 50 keys b*50 to b*50+49, so a batch that is there in part shows.
static int crash(const std::string &dir) {
  Options o = options();
  o.write_buffer_size = (size_t)arg("buffer", 1 << 20);
  std::unique_ptr<DB> db;
  ok(DB::Open(o, dir, &db), "open");
  std::string v;
  uint64_t b = 0;
  if (db->Get(ReadOptions(), "next", &v).ok()) b = strtoull(v.c_str(), nullptr, 10);
  printf("from %" PRIu64 "\n", b);
  fflush(stdout);
  WriteOptions w;
  for (;; b++) {
    WriteBatch batch;
    for (uint64_t i = b * 50; i < b * 50 + 50; i++) batch.Put(key(i), value(i));
    batch.Put("next", std::to_string(b + 1));
    w.sync = b % 8 == 7;
    ok(db->Write(w, &batch), "write");
    if (w.sync) {
      printf("synced %" PRIu64 "\n", b + 1);
      fflush(stdout);
    }
  }
}

static int verify(const std::string &dir) {
  std::unique_ptr<DB> db;
  Options o = options();
  o.paranoid_checks = true;
  ok(DB::Open(o, dir, &db), "open after a kill");
  std::string v;
  uint64_t next = 0;
  if (db->Get(ReadOptions(), "next", &v).ok()) next = strtoull(v.c_str(), nullptr, 10);
  uint64_t want = (uint64_t)arg("synced", 0);
  if (next < want) fail("lost: " + std::to_string(want) + " batches were synced, " + std::to_string(next) + " are there");
  for (uint64_t i = 0; i < next * 50; i++) {
    ok(db->Get(ReadOptions(), key(i), &v), "get");
    if (v != value(i)) fail("wrong value");
  }
  std::unique_ptr<Iterator> it(db->NewIterator(ReadOptions()));
  uint64_t count = 0;
  for (it->SeekToFirst(); it->Valid(); it->Next()) count++;
  ok(it->status(), "iterate");
  if (count != (next ? next * 50 + 1 : 0)) fail("a batch is there in part");
  it.reset();
  ok(db->VerifyChecksum(), "checksums");
  ok(db->Close(), "close");
  printf("PASS batches %" PRIu64 " synced %" PRIu64 "\n", next, want);
  return 0;
}

static int hold(const std::string &dir) {
  std::unique_ptr<DB> db;
  ok(DB::Open(options(), dir, &db), "open");
  puts("held");
  fflush(stdout);
  std::this_thread::sleep_for(std::chrono::milliseconds(arg("ms", 5000)));
  ok(db->Close(), "close");
  puts("PASS");
  return 0;
}
static int refused(const std::string &dir) {
  std::unique_ptr<DB> db;
  Status s = DB::Open(options(), dir, &db);
  if (s.ok()) fail("two processes have the database open");
  if (s.ToString().find("lock") == std::string::npos) fail("refused for another reason: " + s.ToString());
  printf("PASS %s\n", s.ToString().c_str());
  return 0;
}

static int child(const char *program, const char *mode, const std::string &dir) {
  char *args[] = {(char *)program, (char *)mode, (char *)dir.c_str(), (char *)"ms=0", nullptr};
  char *none[] = {nullptr};
  pid_t pid;
  int status = 0;
  if (int e = posix_spawn(&pid, program, nullptr, nullptr, args, none)) fail(std::string("spawn: ") + strerror(e));
  if (waitpid(pid, &status, 0) != pid) fail("waitpid");
  return WIFEXITED(status) ? WEXITSTATUS(status) : 255;
}
static int pair(const std::string &dir, const char *program) {
  std::unique_ptr<DB> db;
  ok(DB::Open(options(), dir, &db), "open");
  if (child(program, "refused", dir) != 0) fail("a second process was not refused");
  ok(db->Put(WriteOptions(), "still", "mine"), "write after the refusal");
  ok(db->Close(), "close");
  db.reset();
  if (child(program, "hold", dir) != 0) fail("a second process cannot open a database that was closed");
  puts("PASS");
  return 0;
}

static int again(const std::string &dir) {
  long n = (long)arg("n", 100), first = 0;
  for (long i = 0; i < n; i++) {
    std::unique_ptr<DB> db;
    ok(DB::Open(options(), dir + std::to_string(i % 4), &db), "open");
    ok(db->Put(WriteOptions(), key(i), value(i)), "put");
    ok(db->Close(), "close");
    db.reset();
    if (i == n / 10) first = memory();
    if (i % 10 == 0) step(("opened " + std::to_string(i + 1)).c_str());
  }
  // One open more or less at a time is noise; a leak of its threads' stacks is not.
  if (memory() > first + 64) fail("memory grew from " + std::to_string(first) + " to " + std::to_string(memory()) + " MiB");
  puts("PASS");
  return 0;
}

static int large(const std::string &dir) {
  auto fs = FileSystem::Default();
  mkdir(dir.c_str(), 0755);
  std::string name = dir + "/large";
  const uint64_t edge = 1ull << 32;
  int fd = open(name.c_str(), O_CREAT | O_RDWR | O_TRUNC, 0644);
  if (fd < 0 || pwrite(fd, "0123456789abcdef", 16, (off_t)(edge - 8)) != 16) fail("sparse write");
  close(fd);
  IODebugContext d;
  uint64_t size = 0;
  ok(fs->GetFileSize(name, IOOptions(), &size, &d), "size");
  if (size != edge + 8) fail("size " + std::to_string(size));
  char b[32];
  Slice r;
  std::unique_ptr<FSRandomAccessFile> f;
  ok(fs->NewRandomAccessFile(name, FileOptions(), &f, &d), "random access");
  ok(f->Read(edge - 8, 16, IOOptions(), &r, b, &d), "read");
  if (r != Slice("0123456789abcdef")) fail("read across 4 GiB");
  ok(f->Read(edge, 8, IOOptions(), &r, b, &d), "read");
  if (r != Slice("89abcdef")) fail("read at 4 GiB");
  std::unique_ptr<FSSequentialFile> q;
  ok(fs->NewSequentialFile(name, FileOptions(), &q, &d), "sequential");
  ok(q->Skip(edge - 4), "skip");
  ok(q->Read(8, IOOptions(), &r, b, &d), "read after a skip");
  if (r != Slice("456789ab")) fail("a skip past 2 GiB went elsewhere");
  std::unique_ptr<FSWritableFile> w;
  ok(fs->ReopenWritableFile(name, FileOptions(), &w, &d), "append");
  ok(w->Append("tail", IOOptions(), &d), "append");
  ok(w->Sync(IOOptions(), &d), "sync");
  if (w->GetFileSize(IOOptions(), &d) != edge + 12) fail("size of a file appended to: " + std::to_string(w->GetFileSize(IOOptions(), &d)));
  ok(w->Close(IOOptions(), &d), "close");
  ok(f->Read(edge + 8, 4, IOOptions(), &r, b, &d), "read the tail");
  if (r != Slice("tail")) fail("the tail is elsewhere");
  uint64_t space = 0;
  ok(fs->GetFreeSpace(dir, IOOptions(), &space, &d), "free space");
  printf("free space %" PRIu64 " MiB\n", space >> 20);
  ok(fs->DeleteFile(name, IOOptions(), &d), "delete");
  puts("PASS");
  return 0;
}

static int crowded() {
  static std::atomic<bool> over{false};
  static std::atomic<size_t> going{0};
  struct Taker { std::vector<std::pair<unsigned char *, size_t>> blocks; std::thread thread; };
  std::vector<Taker> takers((size_t)arg("takers", 2));
  for (size_t who = 0; who < takers.size(); who++) {
    takers[who].thread = std::thread([&, who] {
      auto &blocks = takers[who].blocks;
      while (!over && blocks.size() < 6000) {
        size_t size = 30000 + (blocks.size() * 7919 + who * 104729) % 150000;
        auto *at = (unsigned char *)malloc(size);
        if (!at) break;
        memset(at, (int)(who + 1), size);
        blocks.push_back({at, size});
        if (blocks.size() == 10) going++;
      }
    });
  }
  while (going < takers.size()) std::this_thread::yield();
  std::vector<std::shared_ptr<Cache>> caches((size_t)arg("n", 3000));
  for (auto &cache : caches) {
    cache = HyperClockCacheOptions(1 << 20, 0).MakeSharedCache();
    ok(cache->Insert("a key of 16 byte", nullptr, &kNoopCacheItemHelper, 1), "insert");
  }
  over = true;
  for (auto &t : takers) t.thread.join();
  size_t count = 0, wrong = 0;
  for (size_t who = 0; who < takers.size(); who++) {
    for (auto [at, size] : takers[who].blocks) {
      count++;
      for (size_t k = 0; k < size; k++) {
        if (at[k] != who + 1) { wrong++; break; }
      }
    }
  }
  printf("%zu caches, %zu blocks, %ld MiB\n", caches.size(), count, memory());
  if (wrong) fail(std::to_string(wrong) + " blocks hold another's bytes");
  puts("PASS");
  return 0;
}

int main(int argc, char **argv) {
  if (argc < 3) return 64;
  std::string mode = argv[1], dir = argv[2];
  for (int i = 3; i < argc; i++) {
    std::string a = argv[i];
    auto at = a.find('=');
    if (at != std::string::npos) given[a.substr(0, at)] = atoll(a.c_str() + at + 1);
  }
  if (mode == "full") return full(dir);
  if (mode == "crash") return crash(dir);
  if (mode == "verify") return verify(dir);
  if (mode == "hold") return hold(dir);
  if (mode == "refused") return refused(dir);
  if (mode == "pair" && argc > 3) return pair(dir, argv[3]);
  if (mode == "again") return again(dir);
  if (mode == "large") return large(dir);
  if (mode == "crowded") return crowded();
  return 64;
}
