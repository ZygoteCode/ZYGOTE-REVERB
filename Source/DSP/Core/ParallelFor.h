#pragma once

#include <algorithm>
#include <atomic>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace zygote::reverb
{
/** Runs fn (0) .. fn (count - 1) on up to `maxThreads` threads, this one included, and returns when all
    are done. For offline work only (impulse responses, analysis). When the system has no more threads to
    give, the others share the rest. Every call is made, also when one of them throws; the first exception is
    passed on once all are done. */
template <typename F>
void parallelFor (int count, int maxThreads, F&& fn)
{
    std::atomic<int> next { 0 };
    std::mutex failing;
    std::exception_ptr failure;
    auto work = [&] {
        for (int i = next++; i < count; i = next++)
            try
            {
                fn (i);
            }
            catch (...) // (out of memory)
            {
                const std::lock_guard<std::mutex> lock (failing);
                if (failure == nullptr)
                    failure = std::current_exception();
            }
    };
    std::vector<std::thread> pool;
    try
    {
        for (int t = 1; t < std::min ({ count, maxThreads, (int) std::max (1u, std::thread::hardware_concurrency()) }); ++t)
            pool.emplace_back (work);
    }
    catch (...) // (std::system_error: no more threads)
    {
    }
    work();
    for (auto& t : pool)
        t.join();
    if (failure != nullptr)
        std::rethrow_exception (failure);
}
} // namespace zygote::reverb
