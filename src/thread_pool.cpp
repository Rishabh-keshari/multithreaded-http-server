
#include "thread_pool.hpp"

#include <iostream>
#include <stdexcept>
#include <utility>

ThreadPool::ThreadPool(std::size_t worker_count,
                       std::size_t max_queue_size)
    : max_queue_size_(max_queue_size) {

    if (worker_count == 0 || max_queue_size == 0) {
        throw std::invalid_argument(
            "Worker count and queue size must be positive."
        );
    }

    for (std::size_t i = 0; i < worker_count; ++i) {
        workers_.emplace_back(&ThreadPool::worker_loop, this);
    }
}

ThreadPool::~ThreadPool() {

    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }

    condition_.notify_all();

    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

bool ThreadPool::enqueue(std::function<void()> task) {

    {
        std::lock_guard<std::mutex> lock(mutex_);

        if (stopping_ || tasks_.size() >= max_queue_size_) {
            return false;
        }

        tasks_.push(std::move(task));
    }

    condition_.notify_one();
    return true;
}

void ThreadPool::worker_loop() {

    while (true) {

        std::function<void()> task;

        {
            std::unique_lock<std::mutex> lock(mutex_);

            condition_.wait(lock, [this]() {
                return stopping_ || !tasks_.empty();
            });

            if (stopping_ && tasks_.empty()) {
                return;
            }

            task = std::move(tasks_.front());
            tasks_.pop();
        }

        active_workers_.fetch_add(1);

        try {
            task();
        }
        catch (const std::exception& error) {
            std::cerr << "Worker exception: "
                      << error.what() << '\n';
        }
        catch (...) {
            std::cerr << "Unknown worker exception.\n";
        }

        active_workers_.fetch_sub(1);
    }
}

std::size_t ThreadPool::active_workers() const {
    return active_workers_.load();
}

std::size_t ThreadPool::queue_size() const {

    std::lock_guard<std::mutex> lock(mutex_);

    return tasks_.size();
}
