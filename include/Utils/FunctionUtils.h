#pragma once

#include <functional>

namespace Axient {
namespace FunctionUtils {

/**
 * @brief serves as a place holder for function args during bind
 *
 * @tparam N the number position of this argument
 */
template <int N> struct argument_placeholder {
  const static argument_placeholder ph;
};

/**
 * @brief serves as a place holder for function args during bind
 *
 * @tparam N the number position of this argument
 */
template <int N> const argument_placeholder<N> argument_placeholder<N>::ph;

/**
 * @brief binds the first parameter of a function to the provided value,
 * returning a new function of the remaining parameters
 *
 * @tparam R the return type of the function
 * @tparam T the first argument type
 * @tparam Types the remaining argument types
 * @tparam U the type of the inserted value
 * @tparam indices the indices of the un-inserted parameters
 */
template <class R, class T, class... Types, class U, int... indices>
std::function<R(Types...)>
bind_first(std::function<R(T, Types...)> f, U val,
           std::integer_sequence<int, indices...> /*seq*/) {
  return std::bind(f, val, argument_placeholder<indices + 1>::ph...);
}

/**
 * @brief binds the first parameter of a lambda function to the provided value,
 * returning a new function of the remaining parameters
 *
 * @tparam R the return type of the function
 * @tparam T the first argument type
 * @tparam Types the remaining argument types
 * @tparam U the type of the inserted value
 * @tparam indices the indices of the un-inserted parameters
 */
template <class R, class T, class... Types, class U, int... indices>
std::function<R(Types...)>
bind_first(R (*f)(T, Types...), U val,
           std::integer_sequence<int, indices...> /*seq*/) {
  return std::bind(f, val, argument_placeholder<indices + 1>::ph...);
}

/**
 * @brief binds the first parameter of a function to the provided value,
 * returning a new function of the remaining parameters
 *
 * @tparam R the return type of the function
 * @tparam T the first argument type
 * @tparam Types the remaining argument types
 * @tparam U the type of the inserted value
 */
template <class R, class T, class... Types, class U>
std::function<R(Types...)> bind_first(std::function<R(T, Types...)> f, U val) {
  return bind_first(f, val,
                    std::make_integer_sequence<int, sizeof...(Types)>());
}

/**
 * @brief binds the first parameter of a lambda function to the provided value,
 * returning a new function of the remaining parameters
 *
 * @tparam R the return type of the function
 * @tparam T the first argument type
 * @tparam Types the remaining argument types
 * @tparam U the type of the inserted value
 */
template <class R, class T, class... Types, class U>
std::function<R(Types...)> bind_first(R (*f)(T, Types...), U val) {
  return bind_first(f, val,
                    std::make_integer_sequence<int, sizeof...(Types)>());
}
} // namespace FunctionUtils
} // namespace Axient

namespace std {
template <int N>
struct is_placeholder<::Axient::FunctionUtils::argument_placeholder<N>>
    : std::integral_constant<int, N> {};
} // namespace std