#pragma once
 
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>
 
namespace NScheduler {
 
class TThreadPool {
public:
    explicit TThreadPool(size_t workerCount) : Stop_(false), ActiveTasks_(0) {
        Workers_.reserve(workerCount);
        for (size_t i = 0; i < workerCount; ++i) {
            Workers_.emplace_back([this] { WorkerLoop(); });
        }
    }
 
    ~TThreadPool() {
        {
            std::lock_guard lock(Mutex_);
            Stop_ = true;
        }
        Cv_.notify_all();
        for (auto& w : Workers_) {
            if (w.joinable()) w.join();
        }
    }
 
    TThreadPool(const TThreadPool&) = delete;
    TThreadPool& operator=(const TThreadPool&) = delete;
 
    void Submit(std::function<void()> task) {
        {
            std::lock_guard lock(Mutex_);
            ++ActiveTasks_;
            Queue_.push(std::move(task));
        }
        Cv_.notify_one();
    }
 
    void WaitAll() {
        std::unique_lock lock(Mutex_);
        DoneCv_.wait(lock, [this] {
            return ActiveTasks_ == 0 && Queue_.empty();
        });
    }
 
private:
    void WorkerLoop() {
        while (true) {
            std::function<void()> task;
            {
                std::unique_lock lock(Mutex_);
                Cv_.wait(lock, [this] {
                    return Stop_ || !Queue_.empty();
                });
                if (Stop_ && Queue_.empty()) return;
                task = std::move(Queue_.front());
                Queue_.pop();
            }
            task();
            {
                std::lock_guard lock(Mutex_);
                --ActiveTasks_;
            }
            DoneCv_.notify_all();
        }
    }
 
    std::vector<std::thread> Workers_;
    std::queue<std::function<void()>> Queue_;
    std::mutex Mutex_;
    std::condition_variable Cv_;
    std::condition_variable DoneCv_;
    bool Stop_;
    size_t ActiveTasks_;
};
 
}  // namespace NScheduler