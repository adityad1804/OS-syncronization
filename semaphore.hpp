#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>

namespace osync {

// A counting semaphore built from a mutex and a condition variable.
//
// Invariant: count_ >= 0 at all times. A thread that calls wait() when
// count_ == 0 blocks until some other thread calls signal().
//
// The predicate form of cv_.wait() makes this safe against spurious
// wakeups. Note that it gives NO fairness/FIFO guarantee: a thread that
// calls wait() after a signal has been posted may consume that signal
// ahead of a thread that was already blocked. Where a problem needs
// fairness we build it explicitly on top (see the turnstile pattern in
// the reader-writer and unisex-bathroom solutions).
class Semaphore {
public:
    explicit Semaphore(int initial = 0) : count_(initial) {
        if (initial < 0) {
            throw std::invalid_argument("semaphore initial value must be >= 0");
        }
    }

    Semaphore(const Semaphore&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    // P / down / acquire. Blocks while count_ == 0.
    void wait() {
        std::unique_lock<std::mutex> lock(mu_);
        cv_.wait(lock, [this] { return count_ > 0; });
        --count_;
    }

    // Non-blocking wait. Returns false instead of blocking.
    bool try_wait() {
        std::lock_guard<std::mutex> lock(mu_);
        if (count_ == 0) return false;
        --count_;
        return true;
    }

    // Bounded wait. Returns false if the timeout expires first.
    template <class Rep, class Period>
    bool wait_for(const std::chrono::duration<Rep, Period>& timeout) {
        std::unique_lock<std::mutex> lock(mu_);
        if (!cv_.wait_for(lock, timeout, [this] { return count_ > 0; })) {
            return false;
        }
        --count_;
        return true;
    }

    // V / up / release. Wakes one waiter per unit posted.
    void signal(int n = 1) {
        if (n <= 0) return;
        {
            std::lock_guard<std::mutex> lock(mu_);
            count_ += n;
        }
        if (n == 1) {
            cv_.notify_one();
        } else {
            cv_.notify_all();
        }
    }

    // Diagnostic only. The value can change the instant this returns.
    int value() const {
        std::lock_guard<std::mutex> lock(mu_);
        return count_;
    }

private:
    mutable std::mutex mu_;
    std::condition_variable cv_;
    int count_;
};

// RAII wrapper for a semaphore used as a mutex (initial value 1).
class SemGuard {
public:
    explicit SemGuard(Semaphore& s) : sem_(s) { sem_.wait(); }
    ~SemGuard() { sem_.signal(); }

    SemGuard(const SemGuard&) = delete;
    SemGuard& operator=(const SemGuard&) = delete;

private:
    Semaphore& sem_;
};

// The "lightswitch" pattern: the first thread in locks a shared room
// semaphore, the last thread out unlocks it. Used wherever a category of
// threads needs collective exclusion against another category
// (readers vs writers, men vs women in the bathroom problem).
class Lightswitch {
public:
    void lock(Semaphore& room) {
        std::lock_guard<std::mutex> g(mu_);
        if (++counter_ == 1) {
            room.wait();  // first one in blocks the room
        }
    }

    void unlock(Semaphore& room) {
        std::lock_guard<std::mutex> g(mu_);
        if (--counter_ == 0) {
            room.signal();  // last one out releases it
        }
    }

    int count() const {
        std::lock_guard<std::mutex> g(mu_);
        return counter_;
    }

private:
    mutable std::mutex mu_;
    int counter_ = 0;
};

}  // namespace osync
