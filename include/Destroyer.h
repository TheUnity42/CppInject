#pragma once

namespace CppInject {

/**
 * @brief Interface for a destroyer of a component
 *
 */
class Destroyer {
  public:
    Destroyer() {}
    virtual ~Destroyer() {}

    /**
     * @brief Destroys the object
     *
     */
    virtual void operator()() const = 0;
};
} // namespace CppInject