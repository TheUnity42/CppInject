#pragma once

#include <optional>
#include <string>

namespace CppInject {
class Context;

/**
 * @brief the component interface to be extended by all components
 * 
 */
class Component {
  public:

    /**
     * @brief empty parent constructor
     * 
     */
    Component() {}

    /**
     * @brief empty destructor
     * 
     */
    virtual ~Component() {}

    /**
     * @brief configures a component after it has been created. This method will be called automatically 
     * when the component is created by the context. If it returns false, the component will be destroyed immediately
     * 
     * @param context the context to configure from
     * @return true if the configuration was successful
     * @return false false if the configuration failed
     */
    virtual std::optional<std::string> postConstruct(Context* context) {
        return std::nullopt;
    }
};
} // namespace CppInject