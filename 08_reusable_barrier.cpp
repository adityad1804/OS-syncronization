// Problem 8 — The Reusable Barrier.
//
// N threads run in rounds. No thread may begin round k+1 until every
// thread has finished round k.
//
// A single-use barrier is easy: count arrivals, and the Nth thread
// signals the gate N times. Making it REUSABLE is where the classic bug
// lives.
//
// The bug: with one gate, a fast thread can loop around, arrive at the
// barrier again, and consume a signal intended for a slower thread that
// has not yet woken from the previous round. The barrier "leaks" and the
// invariant breaks silently — sometimes after thousands of rounds, which
// is what makes it nasty to debug.
//
// The fix is TWO turnstiles used in sequence. The first gate is opened by
// the last thread to arrive and closed again by the last thread to leave;
// the second gate does the mirror image. A thread cannot re-enter phase
// one until every thread has cleared phase two, so no signal can be
// stolen across rounds.
//
// Each gate is opened for ONE thread, which re-signals it after passing —
// a baton pass down the queue. Posting N signals at once instead looks
// equivalent but is not: the counter drains to zero as the threads go
// through, so the subsequent wait() that is supposed to re-lock the gate
// blocks forever and the whole barrier deadlocks on round two.
//
// The demo asserts the invariant directly: at the moment any thread
// starts round k, no thread may still be in round k-1.

#include <atomic>
#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kThreads = 6;
constexpr int kRounds = 5;

Semaphore mutex(1);
Semaphore turnstile_a(0);  // phase 1 gate — starts locked
Semaphore turnstile_b(1);  // phase 2 gate — starts open
int arrived = 0;

// Per-thread progress, used only to verify the barrier invariant.
std::atomic<int> round_of[kThreads];
std::atomic<int> threads_in_round{0};
std::atomic<bool> violation{false};

void barrier_wait() {
    // Phase 1: everyone arrives, then everyone is let through.
    mutex.wait();
    ++arrived;
    if (arrived == kThreads) {
        turnstile_b.wait();    // lock the second gate
        turnstile_a.signal();  // open the first for one thread
    }
    mutex.signal();

    turnstile_a.wait();
    turnstile_a.signal();  // baton pass: wake the next thread in line

    // Phase 2: everyone leaves, then the barrier resets itself.
    mutex.wait();
    --arrived;
    if (arrived == 0) {
        turnstile_a.wait();    // re-lock the first gate
        turnstile_b.signal();  // open the second
    }
    mutex.signal();

    turnstile_b.wait();
    turnstile_b.signal();  // baton pass again

    // Net effect: turnstile_a is back to 0 and turnstile_b back to 1,
    // exactly the state the barrier started in — which is what makes it
    // reusable.
}

void worker(int id) {
    for (int r = 0; r < kRounds; ++r) {
        round_of[id].store(r);
        int now = threads_in_round.fetch_add(1) + 1;
        sayf("thread ", id, " working round ", r + 1, " (", now,
             " threads currently running)");
        work(20, 90);
        threads_in_round.fetch_sub(1);

        barrier_wait();

        // If the barrier is correct, every thread has now completed round r,
        // so nobody can still be recorded as being behind it. Threads that
        // have already raced ahead to r+1 are fine — that is allowed the
        // instant the barrier opens.
        for (int j = 0; j < kThreads; ++j) {
            if (round_of[j].load() < r) {
                violation.store(true);
            }
        }
    }
}

}  // namespace

int main() {
    banner("Reusable Barrier (two-phase turnstile)");
    sayf("threads=", kThreads, " rounds=", kRounds);

    for (int i = 0; i < kThreads; ++i) round_of[i].store(0);

    std::vector<std::thread> threads;
    for (int i = 0; i < kThreads; ++i) threads.emplace_back(worker, i);
    for (auto& t : threads) t.join();

    sayf("barrier invariant held: ", violation.load() ? "NO — bug" : "yes");
    return 0;
}
