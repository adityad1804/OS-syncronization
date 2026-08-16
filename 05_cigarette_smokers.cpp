// Problem 5 — The Cigarette Smokers Problem (Patil, 1971).
//
// Three smokers each hold an infinite supply of one ingredient (tobacco,
// paper, matches). An agent puts two different ingredients on the table;
// whichever smoker holds the third can roll and smoke.
//
// The constraint that makes this interesting: the AGENT CODE CANNOT BE
// MODIFIED and the smokers may not use conditional statements over the
// semaphore values. Patil used this to argue semaphores were not
// expressive enough — Parnas' answer was that you are allowed to add
// helper threads.
//
// The naive attempt deadlocks: the smoker with matches waits on tobacco,
// grabs it, then waits on paper — meanwhile the smoker with paper has
// grabbed the tobacco's partner and waits for something that will never
// come. Two smokers each hold half of what the other needs.
//
// Parnas' fix: three "pusher" threads sit between the agent and the
// smokers. Each pusher waits on exactly one ingredient and records what
// it has seen in shared boolean state. Because the pushers serialise on a
// single mutex, the bookkeeping is atomic, and only the pusher that
// completes a pair signals the one smoker who can act on it.

#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kRounds = 9;

// Agent side — treat as unmodifiable.
Semaphore agent_sem(1);
Semaphore tobacco(0);
Semaphore paper(0);
Semaphore matches(0);

// Pusher side.
Semaphore pusher_mutex(1);
bool is_tobacco = false;
bool is_paper = false;
bool is_matches = false;

// Smoker wake-up signals, named for the ingredient the smoker HAS.
Semaphore tobacco_smoker(0);
Semaphore paper_smoker(0);
Semaphore matches_smoker(0);

// Each agent variant puts out two of the three ingredients.
void agent_a() {  // paper + matches  -> the tobacco smoker can go
    for (int i = 0; i < kRounds / 3; ++i) {
        agent_sem.wait();
        say("agent: put out PAPER + MATCHES");
        paper.signal();
        matches.signal();
    }
}

void agent_b() {  // tobacco + matches -> the paper smoker can go
    for (int i = 0; i < kRounds / 3; ++i) {
        agent_sem.wait();
        say("agent: put out TOBACCO + MATCHES");
        tobacco.signal();
        matches.signal();
    }
}

void agent_c() {  // tobacco + paper  -> the matches smoker can go
    for (int i = 0; i < kRounds / 3; ++i) {
        agent_sem.wait();
        say("agent: put out TOBACCO + PAPER");
        tobacco.signal();
        paper.signal();
    }
}

void tobacco_pusher() {
    for (int i = 0; i < 2 * kRounds / 3; ++i) {
        tobacco.wait();
        SemGuard g(pusher_mutex);
        if (is_paper) {
            is_paper = false;
            matches_smoker.signal();  // paper + tobacco on table
        } else if (is_matches) {
            is_matches = false;
            paper_smoker.signal();  // matches + tobacco on table
        } else {
            is_tobacco = true;  // first half of a pair, remember it
        }
    }
}

void paper_pusher() {
    for (int i = 0; i < 2 * kRounds / 3; ++i) {
        paper.wait();
        SemGuard g(pusher_mutex);
        if (is_tobacco) {
            is_tobacco = false;
            matches_smoker.signal();
        } else if (is_matches) {
            is_matches = false;
            tobacco_smoker.signal();
        } else {
            is_paper = true;
        }
    }
}

void matches_pusher() {
    for (int i = 0; i < 2 * kRounds / 3; ++i) {
        matches.wait();
        SemGuard g(pusher_mutex);
        if (is_tobacco) {
            is_tobacco = false;
            paper_smoker.signal();
        } else if (is_paper) {
            is_paper = false;
            tobacco_smoker.signal();
        } else {
            is_matches = true;
        }
    }
}

void smoker(const char* name, Semaphore& my_signal) {
    for (int i = 0; i < kRounds / 3; ++i) {
        my_signal.wait();
        sayf("   smoker with ", name, ": rolling and smoking");
        work(50, 120);
        agent_sem.signal();  // table is clear, agent may act again
    }
    sayf("   smoker with ", name, ": done");
}

}  // namespace

int main() {
    banner("Cigarette Smokers (Parnas pusher solution)");

    std::vector<std::thread> threads;
    threads.emplace_back(agent_a);
    threads.emplace_back(agent_b);
    threads.emplace_back(agent_c);
    threads.emplace_back(tobacco_pusher);
    threads.emplace_back(paper_pusher);
    threads.emplace_back(matches_pusher);
    threads.emplace_back(smoker, "TOBACCO", std::ref(tobacco_smoker));
    threads.emplace_back(smoker, "PAPER", std::ref(paper_smoker));
    threads.emplace_back(smoker, "MATCHES", std::ref(matches_smoker));

    for (auto& t : threads) t.join();

    say("all rounds complete, no deadlock");
    return 0;
}
