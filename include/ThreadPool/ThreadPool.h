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

class AutoSequencingThreadPool {
private:
  typedef std::shared_ptr<PrioritizedPackagedTask> Task;
  std::priority_queue<Task, std::vector<Task>, PrioritizedPtrGreater>
      task_queue;
  std::mutex queue_mutex;
  std::condition_variable queue_notification;
  std::vector<std::thread> threads;
  bool stop_signal;

  void consumer_task();

public:
  explicit AutoSequencingThreadPool(
      size_t num_workers = std::thread::hardware_concurrency())
      : stop_signal(false) {
    for (size_t i = 0; i < num_workers; i++) {
      threads.emplace_back(&AutoSequencingThreadPool::consumer_task, this);
    }
  }

  ~AutoSequencingThreadPool();

  template <class T, typename... Args>
  [[nodiscard]] std::shared_future<typename std::result_of<T(Args...)>::type>
  enqueue(T &&t, Args &&...args);

  AutoSequencingThreadPool(AutoSequencingThreadPool &&) = delete;
  AutoSequencingThreadPool(const AutoSequencingThreadPool &) = delete;
  AutoSequencingThreadPool &operator=(AutoSequencingThreadPool &&) = delete;
  AutoSequencingThreadPool &
  operator=(const AutoSequencingThreadPool &) = delete;
};

template <class T, typename... Args>
std::shared_future<typename std::result_of<T(Args...)>::type>
AutoSequencingThreadPool::enqueue(T &&t, Args &&...args) {
  // get the type returned by the callable
  using return_t = typename std::result_of<T(Args...)>::type;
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

void AutoSequencingThreadPool::consumer_task() {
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
        // task isnt ready, increment its priority, place it back on the queue,
        // and continue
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

AutoSequencingThreadPool::~AutoSequencingThreadPool() {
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

} // namespace ThreadPool

} // namespace Axient