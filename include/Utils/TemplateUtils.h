#pragma once

#include <algorithm>

namespace Axient {
namespace TemplateUtils {
template <size_t N> struct StringLiteral {
  constexpr StringLiteral(const char (&str)[N]) { std::copy_n(str, N, value); }

  char value[N]{};
};
} // namespace TemplateUtils

} // namespace Axient