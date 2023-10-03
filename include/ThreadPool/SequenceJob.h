#pragma once

#include <functional>
#include <future>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace Axient {
namespace ThreadPool {

template <class T, template <class...> class Template>
struct is_specialization : std::false_type {};

template <template <class...> class Template, class... Args>
struct is_specialization<Template<Args...>, Template> : std::true_type {};

template <typename R>
static bool is_future_ready(std::shared_future<R> const &f) {
  return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

struct PrioritizedPackagedTask {
  size_t priority;

  PrioritizedPackagedTask() : priority(0) {}

  virtual bool is_ready() = 0;

  virtual void operator()() = 0;

  virtual bool operator>(PrioritizedPackagedTask &other) {
    return this->priority > other.priority;
  }

  void increment() {
    if (priority < ((size_t)-1))
      priority++;
  }

  void decrement() {
    if (priority > 0)
      priority--;
  }
};

struct PrioritizedPtrGreater {
  bool operator()(std::shared_ptr<PrioritizedPackagedTask> rhs,
                  std::shared_ptr<PrioritizedPackagedTask> lhs) {
    return (*rhs) > (*lhs);
  }
};

template <class T, typename... Args>
struct SequenceJob : public PrioritizedPackagedTask {
  using result_t = typename std::result_of<T(Args...)>::type;

  std::packaged_task<result_t()> task;
  std::vector<std::function<bool()>> predicates;

  SequenceJob(T &&task, Args &&...args) {
    (
        [&] {
          if constexpr (is_specialization<
                            typename std::remove_reference<Args>::type,
                            std::shared_future>{}) {
            predicates.push_back([args]() { return is_future_ready(args); });
          }
        }(),
        ...);
    this->task = std::packaged_task<result_t()>(
        std::bind(std::forward<T>(task), std::forward<Args>(args)...));
  }

  std::shared_future<result_t> get_future() {
    return this->task.get_future().share();
  }

  bool is_ready() override {
    if (predicates.empty())
      return true;
    bool ready = true;
    for (std::function<bool()> &predicate : predicates) {
      ready = ready && predicate();
    }
    return ready;
  }

  void operator()() override { this->task(); }
};

} // namespace ThreadPool
} // namespace Axient