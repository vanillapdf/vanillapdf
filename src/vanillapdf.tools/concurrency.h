#ifndef _VANILLAPDF_TOOLS_CONCURRENCY_H
#define _VANILLAPDF_TOOLS_CONCURRENCY_H

#include <atomic>
#include <functional>
#include <thread>
#include <vector>

// Lets threads start their work at the same moment, so that they race on the same data.
// Starting a thread takes about as long as some of the work, so without the barrier
// the first thread could finish before the last one starts.
class StartBarrier {
public:
    explicit StartBarrier(int thread_count) : m_thread_count(thread_count) {
    }

    void ArriveAndWait() {
        m_arrived_count += 1;
        while (m_arrived_count.load() < m_thread_count) {
        }
    }

private:
    int m_thread_count = 0;
    std::atomic<int> m_arrived_count = 0;
};

// Body of every thread started by run_concurrently
template <typename Function, typename... Arguments>
void run_after_barrier(StartBarrier& barrier, Function function, int thread_index, Arguments... arguments) {
    barrier.ArriveAndWait();
    function(thread_index, arguments...);
}

// Runs function(thread_index, arguments...) on thread_count threads.
// The threads start their work at the same moment and are joined before returning.
// The arguments are copied like in the std::thread constructor, pass shared data with std::ref or std::cref.
template <typename Function, typename... Arguments>
void run_concurrently(int thread_count, Function function, Arguments... arguments) {
    StartBarrier barrier(thread_count);

    std::vector<std::thread> threads;
    threads.reserve(thread_count);

    for (int thread_index = 0; thread_index < thread_count; ++thread_index) {
        threads.emplace_back(run_after_barrier<Function, Arguments...>, std::ref(barrier), function, thread_index, arguments...);
    }

    for (auto& thread : threads) {
        thread.join();
    }
}

#endif /* _VANILLAPDF_TOOLS_CONCURRENCY_H */
