#pragma once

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
#include <vector>

#include <iostream>

namespace Axient {

namespace ThreadPool {

class SimpleThreadPool {

private:
  std::queue<std::function<void()>> task_queue;
  std::mutex queue_mutex;
  std::condition_variable queue_notification;
  std::vector<std::thread> threads;
  bool stop_signal;

  void consumer_task();

public:
  explicit SimpleThreadPool(
      size_t num_workers = std::thread::hardware_concurrency())
      : stop_signal(false) {
    for (size_t i = 0; i < num_workers; i++) {
      threads.emplace_back(&SimpleThreadPool::consumer_task, this);
    }
  }

  ~SimpleThreadPool();

  template <class T, typename... Args>
  [[nodiscard]] std::shared_future<typename std::invoke_result<T, Args...>::type>
  enqueue(T &&t, Args &&...args);

  SimpleThreadPool(SimpleThreadPool &&) = delete;
  SimpleThreadPool(const SimpleThreadPool &) = delete;
  SimpleThreadPool &operator=(SimpleThreadPool &&) = delete;
  SimpleThreadPool &operator=(const SimpleThreadPool &) = delete;
};

template <class T, typename... Args>
std::shared_future<typename std::invoke_result<T, Args...>::type>
SimpleThreadPool::enqueue(T &&t, Args &&...args) {
  // get the type returned by the callable
  using ret_t = typename std::invoke_result<T, Args...>::type;
  // create task
  std::shared_ptr<std::packaged_task<ret_t()>> task =
      std::make_shared<std::packaged_task<ret_t()>>(
          std::bind(std::forward<T>(t), std::forward<Args>(args)...));
  // capture the future result of the task
  std::future<ret_t> future = task->get_future();
  // enter the critical section (enqueuing)
  {
    // aquire a lock
    std::lock_guard<std::mutex> lock(queue_mutex);
    // enqueue a wrapper around the task
    task_queue.emplace([task]() {
      try {
        (*task)();
      } catch (...) {
        std::cerr << "Caught Exception" << std::endl;
      }
    });
  }
  // notify all threads that the queue has a new value
  queue_notification.notify_one();
  // return the captured future, but share it so multiple threads can wait on it
  return future.share();
}

void SimpleThreadPool::consumer_task() {
  while (true) {
    std::function<void()> task;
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
      task = std::move(task_queue.front());
      task_queue.pop();
    }
    task();
  }
}

SimpleThreadPool::~SimpleThreadPool() {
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