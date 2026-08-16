// Problem 6 — Building H2O.
//
// Oxygen and hydrogen threads arrive in arbitrary order. A thread may
// only "bond" as part of a complete molecule: exactly two hydrogens and
// one oxygen. Surplus atoms wait.
//
// The shape of the solution is a BARRIER specialised by type. The
// bookkeeping mutex counts what has arrived; whichever thread completes
// the set releases the other two, and the three of them pass through a
// barrier so all three bond calls happen before any of them proceeds to
// the next molecule.
//
// The subtlety is who reopens the gate. The oxygen thread — not the
// hydrogens — releases the mutex at the very end, AFTER the barrier. If
// the mutex were released earlier, a fourth atom could slip in and start
// forming the next molecule while this one was still bonding, and you
// would get interleaved molecules (2 H from one set bonding with the O
// from another).

#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kMolecules = 4;

Semaphore mutex(1);
Semaphore oxygen_queue(0);
Semaphore hydrogen_queue(0);

int oxygen_waiting = 0;
int hydrogen_waiting = 0;
int molecules_formed = 0;

// Three-thread barrier, reused once per molecule.
Semaphore barrier_mutex(1);
Semaphore barrier_gate(0);
int barrier_count = 0;

void barrier_wait() {
    barrier_mutex.wait();
    ++barrier_count;
    if (barrier_count == 3) {
        barrier_count = 0;
        barrier_gate.signal(3);  // release all three at once
    }
    barrier_mutex.signal();
    barrier_gate.wait();
}

void bond(const char* who, int id) {
    sayf("   ", who, " ", id, " bonding");
}

void oxygen(int id) {
    work(20, 150);
    sayf("O ", id, " arrived");

    mutex.wait();
    ++oxygen_waiting;
    if (hydrogen_waiting >= 2) {
        hydrogen_queue.signal(2);
        hydrogen_waiting -= 2;
        oxygen_queue.signal();
        --oxygen_waiting;
    } else {
        mutex.signal();  // not enough hydrogen yet, let others in
    }

    oxygen_queue.wait();
    bond("O", id);
    barrier_wait();

    ++molecules_formed;
    sayf("=== molecule ", molecules_formed, " complete ===");
    mutex.signal();  // only the oxygen reopens the gate, and only here
}

void hydrogen(int id) {
    work(20, 150);
    sayf("H ", id, " arrived");

    mutex.wait();
    ++hydrogen_waiting;
    if (hydrogen_waiting >= 2 && oxygen_waiting >= 1) {
        hydrogen_queue.signal(2);
        hydrogen_waiting -= 2;
        oxygen_queue.signal();
        --oxygen_waiting;
    } else {
        mutex.signal();
    }

    hydrogen_queue.wait();
    bond("H", id);
    barrier_wait();
}

}  // namespace

int main() {
    banner("Building H2O");
    sayf("target: ", kMolecules, " molecules (", kMolecules, " O + ",
         2 * kMolecules, " H)");

    std::vector<std::thread> threads;
    for (int i = 0; i < kMolecules; ++i) threads.emplace_back(oxygen, i);
    for (int i = 0; i < 2 * kMolecules; ++i) threads.emplace_back(hydrogen, i);
    for (auto& t : threads) t.join();

    sayf("molecules formed: ", molecules_formed, " / ", kMolecules);
    return 0;
}
