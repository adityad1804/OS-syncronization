#pragma once

#include <chrono>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <thread>

namespace osync {

// Serialises writes to stdout. Without this, output from N threads
// interleaves mid-line and the traces become unreadable.
inline void say(const std::string& msg) {
    static std::mutex io_mu;
    std::lock_guard<std::mutex> g(io_mu);
    std::cout << msg << '\n';
}

// Convenience: build a line from mixed types without a stringstream at
// every call site.
template <typename... Args>
inline void sayf(Args&&... args) {
    std::ostringstream os;
    (os << ... << args);
    say(os.str());
}

inline void sleep_ms(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// Thread-local RNG. Each thread gets its own engine, so no locking and
// no shared-state data race on the generator itself.
inline int rand_ms(int lo, int hi) {
    static thread_local std::mt19937 gen(std::random_device{}());
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(gen);
}

inline void work(int lo_ms, int hi_ms) { sleep_ms(rand_ms(lo_ms, hi_ms)); }

inline void banner(const std::string& title) {
    say("=== " + title + " ===");
}

}  // namespace osync
