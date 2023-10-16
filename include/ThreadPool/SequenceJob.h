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

/**
 * @brief Checks if a future is ready (available)
 *
 * @tparam R the type enclosed by the future
 * @param f the future
 * @return true if this future is ready
 * @return false
 */
template <typename R>
static bool is_future_ready(std::shared_future<R> const &f) {
  return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

/**
 * @brief Wraps a task that can define a priority for use in a priorty queue
 *
 */
struct PrioritizedPackagedTask {
  size_t priority; ///< priority of this task

  /**
   * @brief Construct a new Prioritized Packaged Task object with a default
   * priority of 0
   *
   */
  explicit PrioritizedPackagedTask(size_t priority = 0) : priority(priority) {}

  /**
   * @brief Checks if this task is ready to be executed
   *
   * @return true if this task is ready to be executed
   */
  virtual bool is_ready() = 0;

  /**
   * @brief executes the task
   *
   */
  virtual void operator()() = 0;

  virtual bool operator>(PrioritizedPackagedTask &other) {
    return this->priority > other.priority;
  }

  /**
   * @brief Increases the priority value of this task by 1. Will not overflow
   *
   */
  void increment() {
    if (priority < ((size_t)-1))
      priority++;
  }

  /**
   * @brief decreases the priortiy value of this task by 1. Will not overflow
   *
   */
  void decrement() {
    if (priority > 0)
      priority--;
  }
};

/**
 * @brief Defines custom priority sort order, where pointers to tasks are sorted
 * so the LOWEST priority comes first
 *
 */
struct PrioritizedPtrGreater {
  bool operator()(std::shared_ptr<PrioritizedPackagedTask> rhs,
                  std::shared_ptr<PrioritizedPackagedTask> lhs) {
    return (*rhs) > (*lhs);
  }
};

/**
 * @brief A sequenceJob is a task that can wait for future arguments to be
 * resolved before entering its execution block
 *
 * @tparam T the callable type this wraps
 * @tparam Args the arguments to the callable
 */
template <class T, typename... Args>
struct SequenceJob : public PrioritizedPackagedTask {
  using result_t = typename std::invoke_result<T, Args...>::type;

  std::packaged_task<result_t()> task; ///< task to be executed
  std::vector<std::function<bool()>>
      predicates; ///< predicated to sequence this job on

  /**
   * @brief Construct a new Sequence Job object
   *
   * @param task the callable task
   * @param args the arguments to forward
   */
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

  /**
   * @brief Get the shared future for this task
   *
   * @return std::shared_future<result_t>
   */
  std::shared_future<result_t> get_future() {
    return this->task.get_future().share();
  }

  /**
   * @brief indicates if this task is ready (i.e. all predicates are true)
   *
   * @return true
   * @return false
   */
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