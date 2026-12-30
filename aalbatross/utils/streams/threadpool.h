#ifndef INCLUDED_STREAMS4CPP_THREADPOOL_H_
#define INCLUDED_STREAMS4CPP_THREADPOOL_H_

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace aalbatross::utils::streams {
/**
 * \class ThreadPool
 * \brief Threads for parallel streams. They are started when first needed, reused afterwards, and stopped by the destructor.
 *
 * Streams share one pool unless given another one with parallel(pool), which has to outlive them.
 *
 * The thread that submits work takes part in it, and never waits for work that has not been started. Submitting
 * work from within a task is therefore safe, even when all threads are busy.
 */
class ThreadPool {
 public:
  /**
   * \class Job
   * \brief Numbered tasks of which the later ones may turn out to be unnecessary.
   */
  class Job {
   public:
    /// Runs the task with the given index. Returns false if tasks with a higher index are not needed.
    using Task = std::function<bool(std::size_t, const Job &)>;

    Job(std::size_t count, Task task) : dCount_(count), dTask_(std::move(task)), dLast_(count) {}

    /// Whether the result of the task still matters. Long tasks should check this now and then.
    bool isNeeded(std::size_t index) const { return index <= dLast_.load(std::memory_order_relaxed); }

   private:
    friend class ThreadPool;

    /// Whether there are no more tasks to start.
    bool isExhausted() const { return dNext_ >= dCount_; }

    /// Run tasks until all of them have been started.
    void work() {
      for (std::size_t index = dNext_++; index < dCount_; index = dNext_++) {
        if (isNeeded(index)) {
          try {
            if (!dTask_(index, *this)) {
              stopAt(index, nullptr);
            }
          } catch (...) {
            stopAt(index, std::current_exception());
          }
        }
        const std::lock_guard<std::mutex> lock(dMutex_);
        if (++dFinished_ == dCount_) {
          dAllFinished_.notify_all();
        }
      }
    }

    // the lowest index wins, so the outcome is the same as when running the tasks in order
    void stopAt(std::size_t index, std::exception_ptr error) {
      const std::lock_guard<std::mutex> lock(dMutex_);
      if (index < dLast_) {
        dLast_ = index;
        dError_ = std::move(error);
      }
    }

    /// Returns whether a task made later ones unnecessary, or throws what the task threw.
    bool wait() {
      std::unique_lock<std::mutex> lock(dMutex_);
      dAllFinished_.wait(lock, [this] { return dFinished_ == dCount_; });
      if (dError_) {
        const std::exception_ptr error = std::exchange(dError_, nullptr);
        lock.unlock();
        std::rethrow_exception(error);
      }
      return dLast_ < dCount_;
    }

    const std::size_t dCount_;
    const Task dTask_;
    std::atomic<std::size_t> dNext_{0};
    std::atomic<std::size_t> dLast_;// tasks after this one are not needed
    std::size_t dFinished_ = 0;
    std::exception_ptr dError_;
    std::mutex dMutex_;
    std::condition_variable dAllFinished_;
  };

  /// Starts as many threads as the work submitted to it asks for.
  ThreadPool() = default;

  /**
   * \fn ThreadPool(std::size_t workers)
   * \brief a pool with a limited number of threads.
   * @param workers maximum number of threads to start, at most 256. Threads that submit work take part in it in addition to these, so with 0 they do all of it.
   */
  explicit ThreadPool(std::size_t workers) : dMaxWorkers_(std::min(workers, MAX_WORKERS)), dMaxThreads_(dMaxWorkers_ + 1) {}

  ThreadPool(const ThreadPool &) = delete;
  ThreadPool &operator=(const ThreadPool &) = delete;

  ~ThreadPool() {
    {
      const std::lock_guard<std::mutex> lock(dMutex_);
      dStopping_ = true;
    }
    dWorkAvailable_.notify_all();
    for (auto &worker : dWorkers_) {
      worker.join();
    }
  }

  /**
   * \fn ThreadPool &shared()
   * \brief the pool used by parallel streams that were not given another one.
   */
  static ThreadPool &shared() {
    static ThreadPool pool;
    return pool;
  }

  /// Number of threads the hardware can run at the same time, at least one.
  static std::size_t hardwareThreads() { return std::max<std::size_t>(1, std::thread::hardware_concurrency()); }

  /// Number of threads a stream using this pool may run on, including the calling one. Without a limit, what the hardware supports.
  std::size_t maxThreads() const { return dMaxThreads_; }

  /**
   * \fn bool run(std::size_t count, std::size_t threads, Job::Task task)
   * \brief run tasks 0 to count - 1 and wait for them. If tasks throw, the exception of the one with the lowest index is rethrown.
   * @param count number of tasks
   * @param threads maximum number of threads to use, including the calling one
   * @param task called once per index, from several threads at the same time
   * @return true if a task made later ones unnecessary
   */
  bool run(std::size_t count, std::size_t threads, Job::Task task) {
    const auto job = std::make_shared<Job>(count, std::move(task));
    if (const std::size_t helpers = std::min({threads, count, dMaxWorkers_ + 1}); helpers > 1) {
      submit(job, helpers - 1);
    }
    job->work();
    return job->wait();
  }

 private:
  static constexpr std::size_t MAX_WORKERS = 256;
  static constexpr std::size_t MAX_QUEUED = 4 * MAX_WORKERS;

  void submit(const std::shared_ptr<Job> &job, std::size_t helpers) {
    {
      const std::lock_guard<std::mutex> lock(dMutex_);
      while (dWorkers_.size() < helpers) {
        try {
          dWorkers_.emplace_back([this] { serve(); });
        } catch (const std::system_error &) {
          break;// no more threads available: the existing ones, or just the caller, do the work
        }
      }
      if (dQueue_.size() > MAX_QUEUED) {
        // the threads are busy with something slow, while others completed their jobs without them
        dQueue_.erase(std::remove_if(dQueue_.begin(), dQueue_.end(), [](const auto &queued) { return queued->isExhausted(); }), dQueue_.end());
      }
      dQueue_.insert(dQueue_.end(), helpers, job);
    }
    dWorkAvailable_.notify_all();
  }

  void serve() {
    std::unique_lock<std::mutex> lock(dMutex_);
    while (true) {
      dWorkAvailable_.wait(lock, [this] { return dStopping_ || !dQueue_.empty(); });
      if (dStopping_) {
        return;
      }
      auto job = std::move(dQueue_.front());
      dQueue_.pop_front();
      lock.unlock();
      job->work();
      job.reset();
      lock.lock();
    }
  }

  const std::size_t dMaxWorkers_ = MAX_WORKERS;
  const std::size_t dMaxThreads_ = hardwareThreads();
  std::mutex dMutex_;
  std::condition_variable dWorkAvailable_;
  std::deque<std::shared_ptr<Job>> dQueue_;
  std::vector<std::thread> dWorkers_;
  bool dStopping_ = false;
};

namespace detail {
/// What a stream may run on.
struct Workers {
  ThreadPool *pool = nullptr;// empty for the shared one, which is only created when needed
  std::size_t threads = 1;   // including the calling one
};
}// namespace detail
}// namespace aalbatross::utils::streams
#endif// INCLUDED_STREAMS4CPP_THREADPOOL_H_
