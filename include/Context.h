#pragma once

#include "Activator.h"
#include "Component.h"
#include "Destroyer.h"
#include <iostream>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>

namespace CppInject {

/**
 * @brief The scope of a component determines in which context it will be created
 * A global scoped component will be created in the parent context if it exists, otherwise in the current context
 * A local scoped component will be created in the current context, even if a parent context exists
 *
 */
enum Scope {
    GLOBAL_SCOPE = -1, ///< The component will be created in the parent context if it exists, otherwise in the current context
    LOCAL_SCOPE = 0    ///< The component will be created in the current context
};

/**
 * @brief the context class hold the information required to create, destroy, and manage components
 * A context may optionally have a parent context, in which case it will
 * delegate the creation of components to the parent context for global scoped components
 *
 */
class Context {
  private:

    /**
     * @brief A destroyer for a component of type T
     * 
     * @tparam T the component type
     */
    template <class T>
    class TDestroyer : public Destroyer {
      protected:
        Context *context;

      public:
        /**
         * @brief Construct a new TDestroyer from this context
         * 
         * @param context 
         */
        TDestroyer(Context *context) : context(context) {}

        /**
         * @brief destroys the object managed by this destroyer
         * 
         */
        void operator()() const override {
            context->release<T>();
        }
    };

    /**
     * @brief a container for a component type
     * holds information on creation, destruction, scope, and the instance itself
     * 
     */
    struct TypeContainer {
        ComponentManager activator;
        Destroyer *destroyer;
        Scope scope;
        void *instance;
    };

  private:
    std::unordered_map<std::type_index, TypeContainer> components; ///< the map of components
    Context *parent; ///< the parent context

    /**
     * @brief checks if a component of type is registered
     * 
     * @param type 
     * @return true 
     * @return false 
     */
    bool is_registered(const std::type_index &type) {
        return components.find(type) != components.end();
    }

    /**
     * @brief checks if a component of type is registered and has an instance
     * 
     * @param type 
     * @return true 
     * @return false 
     */
    bool has_component(const std::type_index &type) {
        return is_registered(type) && components[type].instance != nullptr;
    }

    /**
     * @brief Get the componet of type
     * 
     * @param type 
     * @return TypeContainer& 
     */
    TypeContainer &get_component(const std::type_index &type) {
        return components[type];
    }

  public:

    /**
     * @brief Constructs a new Context with no parent
     * 
     */
    Context() : parent(nullptr){};

    /**
     * @brief Construct a new Context with a parent
     * 
     * @param parent 
     */
    Context(Context *parent) : parent(parent){};

    virtual ~Context() {
        // iterate over instances and delete them
        for (std::pair<const std::type_index, CppInject::Context::TypeContainer> component : components) {
            if (component.second.instance == nullptr) {
                continue;
            }
            component.second.destroyer->operator()();
            delete component.second.destroyer;
        }
    };

    /**
     * @brief configures a component with the given manager
     *
     * @param typeInfo the type of the component to configure
     * @param manager the manager to use for the component
     * @tparam scope the scope of the component
     */
    template <Scope scope>
    void configure(const std::type_info &typeInfo,
                   const ComponentManager &manager) {
        if (components.find(typeInfo) == components.end()) {
            components[typeInfo] = TypeContainer{
                manager,
                nullptr,
                scope,
                nullptr};
        }
    }

    /**
     * @brief configures a component with the given factory and destroyer
     * 
     * @tparam scope the scope of the component
     * @param typeInfo the type of the component to configure
     * @param factory the factory method
     * @param destroyer the destroyer method
     */
    template <Scope scope = GLOBAL_SCOPE>
    void configure(const std::type_info &typeInfo,
                   const FactoryMethod &factory,
                   const DestroyerMethod &destroyer) {
        configure<scope>(typeInfo, ComponentManager(factory, destroyer));
    }

    template <class T, Scope scope = GLOBAL_SCOPE>
    void configure(const ComponentManager &activator) {
        configure<scope>(typeid(T), activator);
    }

    template <class T, Scope scope = GLOBAL_SCOPE>
    void configure(const FactoryMethod &factory) {
        configure<scope>(typeid(T), factory, defaultDestroyer<T>);
    }

    template <class T, Scope scope = GLOBAL_SCOPE>
    void configure(const FactoryMethod &factory,
                   const DestroyerMethod &destroyer) {
        configure<scope>(typeid(T), factory, destroyer);
    }

    /**
     * @brief Default configuration for a component
     * 
     * @tparam T the type to configure
     * @tparam scope the scope to configure with, defaults to GLOBAL_SCOPE
     */
    template <class T, Scope scope = GLOBAL_SCOPE, typename std::enable_if<!std::is_base_of<Component, T>::value>::type * = nullptr>
    void configure() {
        static_assert(!std::is_base_of<CppInject::Component, T>::value, "type must not be a Component");
        configure<scope>(typeid(T), ComponentManager(defaultFactory<T>, defaultDestroyer<T>));
    }

    /**
     * @brief Default configuration for a component
     *
     * @tparam T the type to configure
     * @tparam scope the scope to configure with, defaults to GLOBAL_SCOPE
     */
    template <class T, Scope scope = GLOBAL_SCOPE, typename std::enable_if<std::is_base_of<Component, T>::value>::type * = nullptr>
    void configure() {
        static_assert(std::is_base_of<CppInject::Component, T>::value, "type must be a Component");
        configure<scope>(typeid(T), ComponentManager(defaultBeanFactory<T>, defaultDestroyer<T>));
    }

    // template <class T, typename... Args, typename std::enable_if<std::is_base_of<Component, T>::value>::type * = nullptr>
    // void configure() {
    //     static_assert(std::is_base_of<CppInject::Component, T>::value, "type must be a Component");
    //     configure(typeid(T), ComponentManager(constructibleBeanFactory<T, Args...>, defaultDestroyer<T>));
    // }

    // template <class T, std::enable_if_t<std::is_base_of_v<Component, T>, bool> = true>
    // void configure() {
    //     configure(typeid(T), ComponentManager(defaultFactory<T>, defaultDestroyer<T>));
    // }

    /**
     * @brief returns a component of type T.
     * The component must be registered, otherwise a nullptr will be returned
     * If an instance exists, it will be returned, otherwise a new instance will be created
     * 
     * This method will check the parent scope if the component scope is GLOBAL_SCOPE
     * 
     * @tparam T the component type to get
     * @return T* a pointer to the managed instance
     */
    template <class T>
    T *get() {
        void *value = nullptr;
        if (components.find(typeid(T)) != components.end()) {
            // Found, maybe null
            value = components[typeid(T)].instance;
        } else if (parent != nullptr && parent->is_registered(typeid(T))) {
            // check of the component is global scoped
            if (parent->get_component(typeid(T)).scope == GLOBAL_SCOPE) {
                // found on parent, maybe null
                value = parent->get_component(typeid(T)).instance;
            }
        }

        if (value == nullptr) {
            // check if its registered here
            if (is_registered(typeid(T))) {
                // activate
                {
                    value = components[typeid(T)].activator.getFactory()(this);
                    components[typeid(T)].instance = value;
                    components[typeid(T)].destroyer = new TDestroyer<T>(this);
                }
            } else if (parent != nullptr && parent->is_registered(typeid(T))) {
                // if the component is global scoped, make it in the parent context
                if (parent->get_component(typeid(T)).scope == GLOBAL_SCOPE) {
                    // activate in parent context
                    {
                        value = parent->get_component(typeid(T)).activator.getFactory()(parent);
                        parent->get_component(typeid(T)).instance = value;
                        parent->get_component(typeid(T)).destroyer = new TDestroyer<T>(parent);
                    }
                } else if (parent->get_component(typeid(T)).scope == LOCAL_SCOPE) {
                    // activate in this context
                    {
                        components[typeid(T)] = parent->get_component(typeid(T));
                        value = components[typeid(T)].activator.getFactory()(this);
                        components[typeid(T)].instance = value;
                        components[typeid(T)].destroyer = new TDestroyer<T>(this);
                    }
                }
            }
        }

        return static_cast<T *>(value);
    }

    /**
     * @brief releases a component of type T
     * if the component is registered and has an instance, it will be destroyed
     * 
     * @tparam T the type to destroyer
     */
    template <class T>
    void release() {
        void *value = nullptr;
        if (components.find(typeid(T)) != components.end()) {
            // Found, maybe null
            value = components[typeid(T)].instance;
        }

        if (value != nullptr) {
            {
                components[typeid(T)].activator.getDestroyer<T>()(static_cast<T *>(value));
                components[typeid(T)].instance = nullptr;
            }
        }
    }

    /**
     * @brief creates an instance of type T, but does not manage it.
     * 
     * @tparam T the type to create
     * @param context the context to create from
     * @return T* a pointer to a new T
     */
    template <class T, typename std::enable_if<std::is_base_of<Component, T>::value>::type * = nullptr>
    T *make(Context *context) {
        if (is_registered(typeid(T))) {
            FactoryMethod factory = components[typeid(T)].activator.getFactory();
            T *instance = static_cast<T *>(factory(context));
            if (((Component *)instance)->postConstruct(context)) {
                return instance;
            } else {
                delete instance;
                return nullptr;
            }
        } else if (parent != nullptr && parent->is_registered(typeid(T))) {
            return parent->make<T>(context);
        }
        return nullptr;
    }

    /**
     * @brief creates an instance of type T, but does not manage it.
     * 
     * @tparam T the type to create
     * @return T* a pointer to a new T
     */
    template <class T, typename std::enable_if<std::is_base_of<Component, T>::value>::type * = nullptr>
    T *make() {
        return make<T>(this);
    }

    /**
     * @brief creates an instance of type T, but does not manage it.
     * 
     * @tparam T the type to create
     * @tparam Args the constructor arguments
     * @param args the constructor arguments
     * @return T* a pointer to the new T
     */
    template <class T, typename... Args, typename std::enable_if<std::is_base_of<Component, T>::value>::type * = nullptr>
    T *constructor(Args &&...args) {
        T *t = new T(std::forward<Args>(args)...);

        if (((Component *)t)->postConstruct(this)) {
            return t;
        } else {
            delete t;
            return nullptr;
        }
    }
};

} // namespace CppInject