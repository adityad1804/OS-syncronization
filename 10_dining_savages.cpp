// Problem 10 — The Dining Savages.
//
// A tribe eats from a shared pot holding M servings. Each savage takes
// one serving; the savage who finds the pot empty wakes the cook, waits
// for it to be refilled, and then eats.
//
// The pattern here is a bounded resource with LAZY REFILL, and it shows
// up constantly in real systems — connection pools, token buckets, buffer
// arenas. The invariants are worth stating explicitly:
//
//   - savages cannot invoke the cook while the pot is not empty
//   - the cook cannot refill unless the pot is empty
//   - exactly one savage does the waking, not all of them
//
// The third point is the one that trips people up. If every savage that
// finds servings == 0 signals the cook, the cook refills once per waiter
// and the pot overflows. The mutex around the check-and-decrement makes
// the "I was the one who emptied it" observation exclusive.
//
// Note the mutex is held across the cook rendezvous. That looks alarming,
// but it is required: releasing it while waiting for the refill would let
// another savage observe an empty pot and wake the cook a second time.

#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kSavages = 5;
constexpr int kPotSize = 4;
constexpr int kMealsPerSavage = 4;

Semaphore mutex(1);
Semaphore empty_pot(0);  // savage -> cook: pot is empty
Semaphore full_pot(0);   // cook -> savage: pot refilled

int servings = kPotSize;
int refills = 0;
int meals_eaten = 0;

// Total servings the cook will ever need to produce, so it can stop.
constexpr int kTotalMeals = kSavages * kMealsPerSavage;
constexpr int kRefillsNeeded = (kTotalMeals - kPotSize + kPotSize - 1) / kPotSize;

void cook() {
    for (int i = 0; i < kRefillsNeeded; ++i) {
        empty_pot.wait();
        servings = kPotSize;
        ++refills;
        sayf("   COOK: pot refilled (refill #", refills, ")");
        work(40, 90);
        full_pot.signal();
    }
    say("   COOK: done for the day");
}

void savage(int id) {
    for (int m = 0; m < kMealsPerSavage; ++m) {
        mutex.wait();
        if (servings == 0) {
            sayf("savage ", id, " found the pot EMPTY, waking the cook");
            empty_pot.signal();
            full_pot.wait();  // mutex deliberately still held here
        }
        --servings;
        ++meals_eaten;
        sayf("savage ", id, " took a serving (", servings, " left)");
        mutex.signal();

        work(60, 160);  // eating happens outside the critical section
    }
    sayf("savage ", id, " full");
}

}  // namespace

int main() {
    banner("Dining Savages");
    sayf("savages=", kSavages, " pot=", kPotSize, " meals each=",
         kMealsPerSavage);

    std::thread c(cook);
    std::vector<std::thread> threads;
    for (int i = 0; i < kSavages; ++i) threads.emplace_back(savage, i);
    for (auto& t : threads) t.join();
    c.join();

    sayf("meals eaten=", meals_eaten, "/", kTotalMeals, " refills=", refills);
    return 0;
}
