// Problem 9 — The Santa Claus Problem (Trono, 1994).
//
// Santa sleeps. He is woken either by all nine reindeer returning, or by
// a group of exactly three elves with a problem. Reindeer take priority:
// if the ninth reindeer and a group of elves are both ready, Santa
// harnesses the reindeer first.
//
// Two mechanisms carry the weight here:
//
// 1. PRIORITY. Santa does not choose between two semaphores — he waits on
//    one (santa_sem) and then inspects the counters under a mutex to
//    decide what woke him. Deciding after waking, rather than trying to
//    wait selectively, is what makes the priority rule expressible with
//    plain semaphores at all.
//
// 2. GROUP FORMATION. Only three elves may consult Santa at a time, and
//    the fourth elf must block until the current group is finished. That
//    is an elf_tex mutex held by the FIRST elf of a group and released by
//    the THIRD — a group-scoped lock rather than a per-thread one.

#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kReindeer = 9;
constexpr int kElves = 9;
constexpr int kDeliveries = 2;      // how many times the sleigh flies
constexpr int kRoundsPerElf = 2;    // consultations each elf needs
// Elves consult in groups of three, so the number of groups Santa must
// handle is fixed by the arrivals. Keeping these consistent is what lets
// every thread terminate instead of blocking on a group that never forms.
constexpr int kElfProblems = kElves * kRoundsPerElf / 3;

Semaphore mutex(1);
Semaphore santa_sem(0);      // wakes Santa
Semaphore reindeer_sem(0);   // reindeer wait to be harnessed
Semaphore elf_sem(0);        // elves wait to be helped
Semaphore elf_tex(1);        // only one group of three at a time

int reindeer_waiting = 0;
int elves_waiting = 0;
int deliveries_done = 0;
int problems_solved = 0;

void prepare_sleigh() {
    say("SANTA: harnessing the reindeer, sleigh away");
    work(60, 120);
}

void help_elves() {
    say("SANTA: helping three elves");
    work(50, 100);
}

void santa() {
    while (deliveries_done < kDeliveries || problems_solved < kElfProblems) {
        santa_sem.wait();
        mutex.wait();

        if (reindeer_waiting == kReindeer) {
            prepare_sleigh();
            reindeer_sem.signal(kReindeer);
            reindeer_waiting = 0;
            ++deliveries_done;
        } else if (elves_waiting == 3) {
            help_elves();
            elf_sem.signal(3);
            elves_waiting = 0;
            ++problems_solved;
        }

        mutex.signal();
    }
    say("SANTA: back to sleep for the year");
}

void reindeer(int id) {
    for (int d = 0; d < kDeliveries; ++d) {
        work(150, 400);  // on holiday in the Pacific
        sayf("reindeer ", id, " back from holiday");

        mutex.wait();
        ++reindeer_waiting;
        if (reindeer_waiting == kReindeer) {
            santa_sem.signal();  // the ninth reindeer wakes Santa
        }
        mutex.signal();

        reindeer_sem.wait();
        sayf("reindeer ", id, " harnessed and flying");
    }
}

void elf(int id) {
    for (int p = 0; p < kRoundsPerElf; ++p) {
        work(100, 300);

        elf_tex.wait();  // held by the first elf of a group

        mutex.wait();
        ++elves_waiting;
        bool is_third = (elves_waiting == 3);
        if (is_third) {
            santa_sem.signal();
        } else {
            elf_tex.signal();  // let the next elf join this group
        }
        mutex.signal();

        elf_sem.wait();
        sayf("     elf ", id, " problem solved, back to work");

        if (is_third) {
            elf_tex.signal();  // the third elf closes the group
        }
    }
}

}  // namespace

int main() {
    banner("Santa Claus Problem");
    sayf("reindeer=", kReindeer, " elves=", kElves,
         " (reindeer take priority)");

    std::thread s(santa);

    std::vector<std::thread> threads;
    for (int i = 0; i < kReindeer; ++i) threads.emplace_back(reindeer, i);
    for (int i = 0; i < kElves; ++i) threads.emplace_back(elf, i);

    for (auto& t : threads) t.join();
    s.join();

    sayf("deliveries=", deliveries_done, " elf problems solved=",
         problems_solved);
    return 0;
}
