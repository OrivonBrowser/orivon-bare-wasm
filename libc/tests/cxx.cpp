// The toolchain's C++ library against this C library: its waits on 32-bit words and its reading of a folder.
#include <atomic>
#include <barrier>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <latch>
#include <random>
#include <semaphore>
#include <thread>

#include "check.h"

namespace fs = std::filesystem;

static std::atomic<int> gone{0};
struct Counted { bool used = false; ~Counted() { if (used) gone++; } };
static thread_local Counted counted;

int main() {
    std::atomic<int> word{0};
    std::latch arrived{2};
    std::counting_semaphore<4> posted{0};
    std::barrier meet{2};
    std::thread other([&] {
        word.wait(0);
        arrived.count_down();
        posted.release();
        meet.arrive_and_wait();
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    word = 1;
    word.notify_all();
    arrived.arrive_and_wait();
    posted.acquire();
    meet.arrive_and_wait();
    other.join();
    CHECK(true, "atomic wait, latch, semaphore and barrier");

    fs::create_directories("tree/inner");
    std::ofstream("tree/inner/file") << "hello";
    int folders = 0, files = 0;
    for (const auto &entry : fs::recursive_directory_iterator("tree")) {
        if (entry.is_directory() && entry.path().filename() == "inner") folders++;
        if (entry.is_regular_file() && entry.path().filename() == "file") files++;
    }
    CHECK(folders == 1 && files == 1, "recursive_directory_iterator names each entry and its type");
    std::error_code error;
    CHECK(fs::remove_all("tree", error) == 3 && !error, "remove_all empties a tree");

    std::thread([] { counted.used = true; }).join();
    CHECK(gone == 1, "a thread_local object's destructor runs as its thread ends");

    std::mt19937 engine(5489);
    engine.discard(9999);
    CHECK(engine() == 4123659995u, "mt19937");
    DONE();
}
