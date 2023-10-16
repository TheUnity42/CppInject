#pragma once

#include "SequenceJob.h"
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace Axient {

namespace ThreadPool {

/**
 * @brief A thread pool implementation that can automitically sequence tasks
 * based onm shared_futures
 *
 */
class AutoSequencingThreadPool {
private:
  typedef std::shared_ptr<PrioritizedPackagedTask> Task;
  std::priority_queue<Task, std::vector<Task>, PrioritizedPtrGreater>
      task_queue;         ///< the queue of tasks to be executed by this pool
  std::mutex queue_mutex; ///< mutex to lock access to the queue
  std::condition_variable
      queue_notification; ///< condition variable to signal threads when queued
                          ///< jobs are available
  std::vector<std::thread> threads; ///< threads that make up this pool
  bool stop_signal; ///< signal that indicated the pool should shutdown

  /**
   * @brief loop task to be run by all consumer threads
   * This loop consists of quering the task queue, checking if the task is
   * ready, then executing it if it is. If the task is not ready, is is placed
   * back on the queue
   *
   */
  void consumer_task() {
    while (true) {
      Task task;
      // enter critical section (wait for task)
      {
        std::unique_lock<std::mutex> lock(queue_mutex);
        // loop in case of spurious wakeup
        while (task_queue.empty()) {
          if (stop_signal) {
            return;
          }
          // wait until woken up
          queue_notification.wait(lock);
        }
        task = std::move(task_queue.top());
        task_queue.pop();
        // check if its not ready yet
        if (!task->is_ready()) {
          // task isnt ready, increment its priority, place it back on the
          // queue, and continue
          task->increment();
          task_queue.push(task);
          queue_notification.notify_one(); // re notify
          continue;                        // we'll loop around
        }
      }
      // excecute the task
      if (task != nullptr) {
        (*task)();
      }
    }
  }

public:
  /**
   * @brief Construct a new Auto Sequencing Thread Pool object
   *
   * @param num_workers the number of workers this pool should use. defaults to
   * std::thread::hardware_concurrency
   */
  explicit AutoSequencingThreadPool(
      size_t num_workers = std::thread::hardware_concurrency())
      : stop_signal(false) {
    for (size_t i = 0; i < num_workers; i++) {
      threads.emplace_back(&AutoSequencingThreadPool::consumer_task, this);
    }
  }

  ~AutoSequencingThreadPool() {
    // enter critical section (instucting stop)
    {
      std::lock_guard<std::mutex> lock(queue_mutex);
      stop_signal = true;
    }
    queue_notification.notify_all();
    for (std::thread &thread : threads) {
      if (thread.joinable()) {
        thread.join();
      }
    }
  }

  /**
   * @brief Enqueues a job on this thread pool. If the job has futures as its
   * argument, then the job will wait (non-blocking) until the futures are
   * available before executing
   *
   * @tparam T a callable (lambda, function, class overriding operator())
   * @tparam Args the argument types to the task
   * @param t the task (callable)
   * @param args the arguments
   * @return std::shared_future<typename std::invoke_result<T, Args...>::type> a
   * future to the result of the task
   */
  template <class T, typename... Args>
  [[nodiscard]] std::shared_future<
      typename std::invoke_result<T, Args...>::type>
  enqueue(T &&t, Args &&...args);

  AutoSequencingThreadPool(AutoSequencingThreadPool &&) = delete;
  AutoSequencingThreadPool(const AutoSequencingThreadPool &) = delete;
  AutoSequencingThreadPool &operator=(AutoSequencingThreadPool &&) = delete;
  AutoSequencingThreadPool &
  operator=(const AutoSequencingThreadPool &) = delete;
};

template <class T, typename... Args>
std::shared_future<typename std::invoke_result<T, Args...>::type>
AutoSequencingThreadPool::enqueue(T &&t, Args &&...args) {
  // get the type returned by the callable
  using return_t = typename std::invoke_result<T, Args...>::type;
  // forward to get a SequenceJob
  std::shared_ptr<SequenceJob<T, Args...>> sj =
      std::make_shared<SequenceJob<T, Args...>>(std::forward<T>(t),
                                                std::forward<Args>(args)...);

  // capture the returned future
  std::shared_future<return_t> future = sj->get_future();

  // enter the critical section (enqueuing)
  {
    // aquire a lock
    std::lock_guard<std::mutex> lock(queue_mutex);
    // enqueue the sequence task
    task_queue.push(sj);
  }
  // notify all threads that the queue has a new value
  queue_notification.notify_one();
  // return the captured future
  return future;
}

} // namespace ThreadPool

} // namespace Axient