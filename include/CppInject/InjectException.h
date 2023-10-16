#pragma once

#include <stdexcept>
namespace CppInject {

class InjectException : public std::runtime_error {
    public:
        InjectException(const std::string& what) : std::runtime_error(what) {}
};

} // namespace CppInject