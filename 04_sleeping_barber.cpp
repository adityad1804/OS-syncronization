// Problem 4 — The Sleeping Barber.
//
// One barber, one chair, N seats in the waiting room. If a customer
// arrives and every seat is taken, they leave. If the shop is empty the
// barber sleeps until someone wakes him.
//
// Two things are easy to get wrong here:
//
// 1. The waiting-room count must be checked and incremented atomically.
//    Test-then-act without the mutex lets two customers both observe the
//    same free seat and both sit down.
//
// 2. The rendezvous. It is not enough for the customer to signal the
//    barber and walk off — the customer has to stay in the chair for the
//    duration of the haircut. That needs a second pair of semaphores
//    (customer_done / barber_done) so neither side runs ahead of the
//    other. With a single semaphore you get a customer leaving mid-cut.
//
// Shutdown uses an explicit closing flag rather than counting, because
// the barber must not exit while a customer is still parked on
// barber_ready — that would hang the customer thread forever.

#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kSeats = 3;
constexpr int kCustomers = 12;

Semaphore mutex(1);           // guards waiting / served / turned_away
Semaphore customer_ready(0);  // customer -> barber: someone is here
Semaphore barber_ready(0);    // barber -> customer: chair is yours
Semaphore customer_done(0);   // customer -> barber: I'm seated, cut away
Semaphore barber_done(0);     // barber -> customer: cut finished

int waiting = 0;
int served = 0;
int turned_away = 0;
bool shop_closing = false;

void barber() {
    while (true) {
        customer_ready.wait();  // the barber sleeps here when idle

        {
            SemGuard g(mutex);
            if (shop_closing && waiting == 0) break;
        }

        barber_ready.signal();
        customer_done.wait();

        say("   barber: cutting hair");
        work(80, 160);

        barber_done.signal();
        {
            SemGuard g(mutex);
            ++served;
        }
    }
    say("   barber: shop closed");
}

void customer(int id) {
    work(20, 200);

    mutex.wait();
    if (waiting == kSeats) {
        ++turned_away;
        sayf("customer ", id, " -> shop full, leaving");
        mutex.signal();
        return;
    }
    ++waiting;
    sayf("customer ", id, " -> sat down (waiting: ", waiting, ")");
    mutex.signal();

    customer_ready.signal();  // wake the barber if he is asleep
    barber_ready.wait();      // block until the chair is free

    {
        SemGuard g(mutex);
        --waiting;
    }

    sayf("customer ", id, " -> in the chair");
    customer_done.signal();
    barber_done.wait();
    sayf("customer ", id, " -> haircut finished, leaving");
}

}  // namespace

int main() {
    banner("Sleeping Barber");
    sayf("seats=", kSeats, " customers=", kCustomers);

    std::thread b(barber);
    std::vector<std::thread> customers;
    for (int i = 0; i < kCustomers; ++i) customers.emplace_back(customer, i);
    for (auto& t : customers) t.join();

    {
        SemGuard g(mutex);
        shop_closing = true;
    }
    customer_ready.signal();  // one last wake-up so the barber can exit
    b.join();

    sayf("served=", served, " turned_away=", turned_away, " total=",
         served + turned_away, " (expected ", kCustomers, ")");
    return 0;
}
