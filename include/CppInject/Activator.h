#pragma once

#include <iostream>
#include <memory>
#include <optional>
#include "Component.h"
#include "InjectException.h"

namespace CppInject {

class Context;

/**
 * @brief A function that creates an instance of a component
 * 
 */
using FactoryMethod = void *(*)(Context *);

/**
 * @brief A function that destroys an instance of a component
 * 
 */
using DestroyerMethod = void (*)(void *);

/**
 * @brief default factory method, uses new to create an instance of a component
 * 
 * @tparam T the type of the component
 * @return void* a pointer to the created instance
 */
template <class T>
void *defaultFactory(Context *) {
    return new T();
}

/**
 * @brief The default bean factory
 * uses new to create an instance of a component,
 * then calls postConstruct on the component with the 
 * context as an argument
 * 
 * @tparam T the type of the component
 * @param ctx the context
 * @return void* the created instance
 */
template <class T>
void *defaultBeanFactory(Context * ctx) {
    T* bean = new T();
    std::optional<std::string> pcopt = ((Component*)bean)->postConstruct(ctx);
    if(!pcopt) {
        return bean;
    } else {
        delete bean;
        throw InjectException("Failure occured in postconstruct for type " + std::string(typeid(T).name()) + "\n\tError was: " + pcopt.value());
        // std::cerr << "Failure in postconstruct for type " << typeid(T).name() << std::endl;
        
        // return nullptr;
    }
}

/**
 * @brief default destroyer, uses delete to destroy an instance of a component
 * 
 * @tparam T type of the component
 * @param instance the instance to destroy
 */
template <class T>
void defaultDestroyer(void *instance) {
    delete static_cast<T*>(instance);
}

/**
 * @brief A class that holds the factory and destroyer methods for a component
 * 
 */
class ComponentManager {
    private:
        FactoryMethod factory; ///< the factory method
        DestroyerMethod destroyer; ///< the destroyer method

    public:

        ComponentManager() : factory(nullptr), destroyer(nullptr) {}
        
        /**
         * @brief Construct a new Component Manager object
         * 
         * @param factory the factory method
         * @param destroyer the destroyer method
         */
        ComponentManager(FactoryMethod factory, DestroyerMethod destroyer) : factory(factory), destroyer(destroyer) {}
        
        /**
         * @brief Construct a new Component Manager object
         * 
         * @param other the object to copy
         */
        ComponentManager(const ComponentManager& other) : factory(other.factory), destroyer(other.destroyer) {}

        /**
         * @brief copies the factory and destroyer methods from another ComponentManager
         * 
         * @param other 
         */
        void operator=(const ComponentManager& other) {
            factory = other.factory;
            destroyer = other.destroyer;
        }

        /**
         * @brief Get the Factory for the component
         * 
         * @return FactoryMethod 
         */
        FactoryMethod getFactory() const {
            return factory;
        }

        /**
         * @brief Get the Destroyer for the component
         * 
         * @tparam T 
         * @return DestroyerMethod 
         */
        template <class T>
        DestroyerMethod getDestroyer() const {
            if (destroyer == nullptr)
                return defaultDestroyer<T>;
            return destroyer;
        }
};
}