// Problem 2 — Readers / Writers (no-starve variant).
//
// Requirement: any number of readers may be in the critical section
// together, but a writer needs it entirely to itself.
//
// The naive solution (readers just use a lightswitch on room_empty)
// satisfies the safety property but starves writers: as long as a steady
// trickle of readers keeps arriving, the reader count never drops to zero
// and the writer waits forever.
//
// Fix: a "turnstile" semaphore that every thread must pass through on the
// way in. A waiting writer holds the turnstile shut, so newly arriving
// readers queue behind it instead of joining the readers already inside.
// The readers currently in the room finish and drain naturally, the writer
// gets in, and on the way out it reopens the turnstile.

#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kReaders = 5;
constexpr int kWriters = 2;
constexpr int kRoundsPerThread = 3;

Semaphore room_empty(1);  // held while any reader or a writer is inside
Semaphore turnstile(1);   // a waiting writer closes this
Lightswitch read_switch;  // first reader in / last reader out

int shared_value = 0;
int readers_inside = 0;
std::mutex counter_mu;  // for the demo's own accounting only

void reader(int id) {
    for (int r = 0; r < kRoundsPerThread; ++r) {
        work(40, 140);

        turnstile.wait();    // may block behind a waiting writer
        turnstile.signal();  // immediately release — this is a gate, not a lock
        read_switch.lock(room_empty);

        {
            std::lock_guard<std::mutex> g(counter_mu);
            ++readers_inside;
            sayf("reader ", id, " reading value=", shared_value,
                 " (readers inside: ", readers_inside, ")");
        }
        work(30, 90);
        {
            std::lock_guard<std::mutex> g(counter_mu);
            --readers_inside;
        }

        read_switch.unlock(room_empty);
    }
    sayf("reader ", id, " done");
}

void writer(int id) {
    for (int w = 0; w < kRoundsPerThread; ++w) {
        work(120, 260);

        turnstile.wait();   // close the gate to new readers
        room_empty.wait();  // wait for readers already inside to drain

        ++shared_value;
        sayf("        WRITER ", id, " writing value=", shared_value,
             " (readers inside: ", readers_inside, ")");
        work(60, 120);

        turnstile.signal();  // reopen the gate
        room_empty.signal();
    }
    sayf("        WRITER ", id, " done");
}

}  // namespace

int main() {
    banner("Readers / Writers (writer cannot starve)");

    std::vector<std::thread> threads;
    for (int i = 0; i < kReaders; ++i) threads.emplace_back(reader, i);
    for (int i = 0; i < kWriters; ++i) threads.emplace_back(writer, i);
    for (auto& t : threads) t.join();

    sayf("final value=", shared_value, " (expected ", kWriters * kRoundsPerThread,
         ")");
    return 0;
}
