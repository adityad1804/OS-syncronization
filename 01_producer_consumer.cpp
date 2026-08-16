// Problem 1 — Producer / Consumer with a bounded buffer.
//
// Three semaphores do three distinct jobs, and mixing them up is the
// classic bug:
//   empty  — counts free slots, blocks producers when the buffer is full
//   full   — counts filled slots, blocks consumers when it is empty
//   mutex  — protects the queue itself (one mutator at a time)
//
// Ordering matters. A producer must wait(empty) BEFORE wait(mutex).
// If it took the mutex first and then blocked on a full buffer, it would
// hold the lock that consumers need in order to drain the buffer, and the
// system deadlocks immediately.

#include <deque>
#include <thread>
#include <vector>

#include "semaphore.hpp"
#include "util.hpp"

using namespace osync;

namespace {

constexpr int kBufferCapacity = 5;
constexpr int kProducers = 3;
constexpr int kConsumers = 2;
constexpr int kItemsPerProducer = 6;

std::deque<int> buffer;

Semaphore empty_slots(kBufferCapacity);  // free slots
Semaphore full_slots(0);                 // occupied slots
Semaphore mutex(1);                      // buffer guard

// Consumers are told how many items total to expect so the demo can end.
Semaphore items_remaining(0);

void producer(int id) {
    for (int i = 0; i < kItemsPerProducer; ++i) {
        int item = id * 100 + i;
        work(30, 120);

        empty_slots.wait();  // must come first — see note above
        {
            SemGuard g(mutex);
            buffer.push_back(item);
            sayf("producer ", id, " -> pushed ", item, " (buffer size ",
                 buffer.size(), ")");
        }
        full_slots.signal();
    }
    sayf("producer ", id, " done");
}

void consumer(int id, int items_to_consume) {
    for (int i = 0; i < items_to_consume; ++i) {
        full_slots.wait();
        int item;
        {
            SemGuard g(mutex);
            item = buffer.front();
            buffer.pop_front();
            sayf("             consumer ", id, " <- popped ", item,
                 " (buffer size ", buffer.size(), ")");
        }
        empty_slots.signal();
        work(60, 160);
    }
    sayf("             consumer ", id, " done");
}

}  // namespace

int main() {
    banner("Producer / Consumer (bounded buffer)");
    sayf("capacity=", kBufferCapacity, " producers=", kProducers,
         " consumers=", kConsumers);

    const int total = kProducers * kItemsPerProducer;
    std::vector<std::thread> threads;

    for (int i = 0; i < kProducers; ++i) threads.emplace_back(producer, i);

    // Split the work so every consumer terminates and nothing is left
    // stranded in the buffer.
    int assigned = 0;
    for (int i = 0; i < kConsumers; ++i) {
        int share = total / kConsumers + (i < total % kConsumers ? 1 : 0);
        threads.emplace_back(consumer, i, share);
        assigned += share;
    }

    for (auto& t : threads) t.join();

    sayf("buffer drained: ", buffer.empty() ? "yes" : "NO — bug",
         " | consumed ", assigned, "/", total);
    return 0;
}
