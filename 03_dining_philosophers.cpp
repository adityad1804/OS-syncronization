// Problem 3 — Dining Philosophers.
//
// Five philosophers, five forks, each needs the two forks either side.
//
// The deadlock: if all five pick up their left fork simultaneously, every
// fork is held and every philosopher is blocked on a fork held by their
// neighbour. All four Coffman conditions hold at once — mutual exclusion,
// hold-and-wait, no preemption, circular wait.
//
// This solution breaks HOLD-AND-WAIT with a "footman" semaphore
// initialised to N-1, which caps the number of philosophers at the table
// to four. With four contenders and five forks, at least one philosopher
// can always complete a pair, so the cycle never closes.
//
// The alternative fix — breaking CIRCULAR WAIT by having one philosopher
// pick up right-then-left instead of left-then-right — is implemented in
// asymmetric_philosopher() below for comparison.

#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kPhilosophers = 5;
constexpr int kMeals = 3;
constexpr bool kUseFootman = true;

std::vector<Semaphore> forks;    // one per fork, each initialised to 1
Semaphore footman(kPhilosophers - 1);

int left_fork(int i) { return i; }
int right_fork(int i) { return (i + 1) % kPhilosophers; }

void eat(int id, int meal) {
    sayf("philosopher ", id, " EATING (meal ", meal + 1, ")");
    work(60, 140);
}

void think(int /*id*/) {
    work(80, 200);
}

// Footman version: bound the number of seated philosophers.
void footman_philosopher(int id) {
    for (int m = 0; m < kMeals; ++m) {
        think(id);

        footman.wait();
        forks[left_fork(id)].wait();
        forks[right_fork(id)].wait();

        eat(id, m);

        forks[right_fork(id)].signal();
        forks[left_fork(id)].signal();
        footman.signal();
    }
    sayf("philosopher ", id, " done");
}

// Asymmetric version: one philosopher reverses acquisition order, which
// is enough to break the cycle in the wait-for graph.
void asymmetric_philosopher(int id) {
    for (int m = 0; m < kMeals; ++m) {
        think(id);

        if (id == kPhilosophers - 1) {
            forks[right_fork(id)].wait();
            forks[left_fork(id)].wait();
        } else {
            forks[left_fork(id)].wait();
            forks[right_fork(id)].wait();
        }

        eat(id, m);

        forks[left_fork(id)].signal();
        forks[right_fork(id)].signal();
    }
    sayf("philosopher ", id, " done");
}

}  // namespace

int main() {
    banner("Dining Philosophers");
    sayf("strategy: ", kUseFootman ? "footman semaphore (breaks hold-and-wait)"
                                   : "asymmetric pickup (breaks circular wait)");

    // Semaphore is non-copyable, so the vector is built in place.
    forks = std::vector<Semaphore>(kPhilosophers);
    for (auto& f : forks) f.signal();  // each fork starts available

    std::vector<std::thread> threads;
    for (int i = 0; i < kPhilosophers; ++i) {
        threads.emplace_back(kUseFootman ? footman_philosopher
                                         : asymmetric_philosopher,
                             i);
    }
    for (auto& t : threads) t.join();

    say("all philosophers fed, no deadlock");
    return 0;
}
