# OS Synchronization — Semaphores From Scratch

Ten classic concurrency problems in C++17, solved using a counting semaphore
built from scratch on `std::mutex` + `std::condition_variable` rather than
`std::counting_semaphore`.

The point of the exercise is that every solution here is expressed in terms of
`wait()` and `signal()` only. No `std::atomic` in the solutions, no lock-free
tricks, no higher-level primitives — the constraint forces the actual
synchronization reasoning to be visible in the code instead of hidden behind a
library abstraction.

## Build and run

```bash
make            # build all ten into bin/
make run        # build and run each one in sequence
./bin/03_dining_philosophers

make tsan       # rebuild under ThreadSanitizer
make asan       # rebuild under Address/UB sanitizer
make clean
```

Requires a C++17 compiler and pthreads. Tested with GCC 13.3 on Linux.

## The semaphore

`include/semaphore.hpp` implements a counting semaphore whose invariant is
`count >= 0` at all times:

```cpp
void wait() {
    std::unique_lock<std::mutex> lock(mu_);
    cv_.wait(lock, [this] { return count_ > 0; });
    --count_;
}

void signal(int n = 1) {
    { std::lock_guard<std::mutex> lock(mu_); count_ += n; }
    n == 1 ? cv_.notify_one() : cv_.notify_all();
}
```

The predicate form of `cv_.wait()` handles spurious wakeups. What it does *not*
give you is fairness: a thread calling `wait()` after a signal has been posted
can consume it ahead of a thread that was already blocked. Where a problem
needs fairness it is built explicitly on top, using the turnstile pattern —
see problems 2 and 7.

Two helpers ship alongside it:

- **`SemGuard`** — RAII acquire/release for a semaphore used as a mutex.
- **`Lightswitch`** — first-thread-in locks a shared room, last-thread-out
  unlocks it. The building block for "any number of category A together, but
  never A and B at once".

## The problems

| # | Problem | The thing that makes it hard |
|---|---------|------------------------------|
| 01 | Producer / Consumer | Acquiring the slot-count semaphore *before* the mutex. Reverse the order and a full buffer deadlocks instantly, because the blocked producer is holding the lock consumers need to drain it. |
| 02 | Readers / Writers | The naive solution is safe but starves writers forever under continuous reader arrival. Fixed with a turnstile that a waiting writer holds shut. |
| 03 | Dining Philosophers | Four Coffman conditions, two ways out. Implemented with a footman semaphore (breaks hold-and-wait); the asymmetric-pickup variant (breaks circular wait) is included for comparison. |
| 04 | Sleeping Barber | The rendezvous needs two semaphore pairs, not one — the customer has to remain in the chair for the duration of the cut rather than signalling and leaving. |
| 05 | Cigarette Smokers | Patil's problem, Parnas' solution. Three pusher threads serialised on one mutex do the bookkeeping the smokers are forbidden from doing themselves. |
| 06 | Building H2O | A type-specialised barrier. The oxygen thread releases the mutex only *after* the barrier, otherwise a fourth atom interleaves into the next molecule. |
| 07 | Unisex Bathroom | Readers-writers with two symmetric categories. Two lightswitches plus a turnstile to stop either category starving the other, and an occupancy cap on top. |
| 08 | Reusable Barrier | Two turnstiles with baton passing. Posting N signals at once looks equivalent but deadlocks on round two — the counter drains and the re-lock never returns. |
| 09 | Santa Claus | Priority is resolved *after* waking, by inspecting counters under a mutex — you cannot wait selectively on two semaphores. Group formation uses a lock held by the first elf and released by the third. |
| 10 | Dining Savages | Exactly one savage must wake the cook. The mutex is deliberately held across the refill rendezvous, which looks wrong until you consider what a second waiter would do. |

Each file opens with a comment explaining the failure mode it avoids, since the
interesting part of these problems is almost always the wrong solution.

## Correctness

Concurrency bugs are probabilistic, so the solutions are checked three ways:

1. **Self-checking runs.** Each program asserts its own invariant and prints the
   result — the bathroom checks for mixed occupancy, the barrier checks that no
   thread is a round behind when the gate opens, the producer/consumer checks
   the buffer drains completely.
2. **Repeat runs.** All ten pass 20/20 consecutive runs with no hangs.
3. **ThreadSanitizer.** `make tsan` — zero data races reported across all ten.

```
01_producer_consumer         20/20 pass    races: 0
02_readers_writers           20/20 pass    races: 0
03_dining_philosophers       20/20 pass    races: 0
04_sleeping_barber           20/20 pass    races: 0
05_cigarette_smokers         20/20 pass    races: 0
06_water_molecule            20/20 pass    races: 0
07_unisex_bathroom           20/20 pass    races: 0
08_reusable_barrier          20/20 pass    races: 0
09_santa_claus               20/20 pass    races: 0
10_dining_savages            20/20 pass    races: 0
```

A clean run proves nothing on its own — it proves the bug did not surface on
this scheduler on this machine. Under-constrained solutions to several of these
problems will pass casual testing for a long time before failing.

## Layout

```
include/semaphore.hpp   counting semaphore, SemGuard, Lightswitch
include/util.hpp        serialised logging, timing helpers
src/01..10_*.cpp        one problem per translation unit
Makefile                build, run, tsan, asan targets
```

## Reference

Downey, *The Little Book of Semaphores* — the canonical treatment of most of
these, and the source of the turnstile and lightswitch patterns used here.
