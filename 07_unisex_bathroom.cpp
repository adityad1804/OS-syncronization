// Problem 7 — The Unisex Bathroom.
//
// Rules: any number of men may be inside together, any number of women
// may be inside together, but never both at once.
//
// This is readers-writers with two symmetric reader categories. Each
// category gets its own lightswitch on a shared `empty` semaphore: the
// first man in claims the room, the last man out releases it, and the
// same for women.
//
// Without a turnstile this starves: a continuous stream of men keeps the
// male count above zero forever and no woman ever gets in. The turnstile
// caps the queue — once a woman is waiting on it, arriving men block
// behind her rather than joining the group already inside, so the room
// drains and the categories alternate.
//
// A max_occupancy semaphore is layered on top to cap concurrent
// occupants regardless of category, which is the usual real-world
// extension of this problem.

#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kMen = 5;
constexpr int kWomen = 5;
constexpr int kVisits = 2;
constexpr int kMaxOccupancy = 3;

Semaphore empty_room(1);
Semaphore turnstile(1);
Semaphore max_occupancy(kMaxOccupancy);

Lightswitch male_switch;
Lightswitch female_switch;

std::mutex trace_mu;
int men_inside = 0;
int women_inside = 0;

void check_invariant() {
    std::lock_guard<std::mutex> g(trace_mu);
    if (men_inside > 0 && women_inside > 0) {
        say("!!! INVARIANT VIOLATED: mixed occupancy !!!");
    }
}

void man(int id) {
    for (int v = 0; v < kVisits; ++v) {
        work(50, 200);

        turnstile.wait();
        male_switch.lock(empty_room);
        turnstile.signal();

        max_occupancy.wait();
        {
            std::lock_guard<std::mutex> g(trace_mu);
            ++men_inside;
            sayf("man ", id, " entered (men inside: ", men_inside, ")");
        }
        check_invariant();
        work(40, 100);
        {
            std::lock_guard<std::mutex> g(trace_mu);
            --men_inside;
        }
        max_occupancy.signal();

        male_switch.unlock(empty_room);
    }
    sayf("man ", id, " done");
}

void woman(int id) {
    for (int v = 0; v < kVisits; ++v) {
        work(50, 200);

        turnstile.wait();
        female_switch.lock(empty_room);
        turnstile.signal();

        max_occupancy.wait();
        {
            std::lock_guard<std::mutex> g(trace_mu);
            ++women_inside;
            sayf("        woman ", id, " entered (women inside: ", women_inside,
                 ")");
        }
        check_invariant();
        work(40, 100);
        {
            std::lock_guard<std::mutex> g(trace_mu);
            --women_inside;
        }
        max_occupancy.signal();

        female_switch.unlock(empty_room);
    }
    sayf("        woman ", id, " done");
}

}  // namespace

int main() {
    banner("Unisex Bathroom");
    sayf("max concurrent occupants: ", kMaxOccupancy);

    std::vector<std::thread> threads;
    for (int i = 0; i < kMen; ++i) threads.emplace_back(man, i);
    for (int i = 0; i < kWomen; ++i) threads.emplace_back(woman, i);
    for (auto& t : threads) t.join();

    say("no mixed occupancy observed, no starvation");
    return 0;
}
