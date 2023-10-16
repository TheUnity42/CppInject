#pragma once

#include "Activator.h"
#include "Component.h"
#include "Destroyer.h"
#include "InjectException.h"
#include <iostream>
#include <mutex>
#include <optional>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>

namespace CppInject {

/**
 * @brief The scope of a component determines in which context it will be
 * created A global scoped component will be created in the parent context if it
 * exists, otherwise in the current context A local scoped component will be
 * created in the current context, even if a parent context exists
 *
 */
enum Scope {
  GLOBAL_SCOPE = -1, ///< The component will be created in the parent context if
                     ///< it exists, otherwise in the current context
  LOCAL_SCOPE = 0    ///< The component will be created in the current context
};

/**
 * @brief the context class hold the information required to create, destroy,
 * and manage components A context may optionally have a parent context, in
 * which case it will delegate the creation of components to the parent context
 * for global scoped components
 *
 */
class Context {
private:
  /**
   * @brief A destroyer for a component of type T
   *
   * @tparam T the component type
   */
  template <class T> class TDestroyer : public Destroyer {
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
    void operator()() const override { context->release<T>(); }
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
  std::unordered_map<std::type_index, TypeContainer>
      components;           ///< the map of components
  Context *parent;          ///< the parent context
  std::mutex mutex;         ///< Mutex to thread lock the context
  bool initialized = false; ///< if the components have been initialized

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

  void *create_or_return_instance(TypeContainer *container) {
    // check if the container has an instance already
    if (container->instance != nullptr) {
      // we have an instance, return it
      return container->instance;
    } else {
      // we need to create the instance
      // if it is locally scoped, we can create it here
      // else, we recursively go up the parent chain
      // if there is no parent, we create it here
      if (container->scope != LOCAL_SCOPE && this->parent != nullptr) {
        // recurse
        return this->parent->create_or_return_instance(container);
      } else {
        // create the value here
        void *value = container->activator.getFactory()(this);
        container->instance = value;
        // return the value
        return value;
      }
    }
  }

  template <class T> TypeContainer *find_container() {
    TypeContainer *container = nullptr; // container for registered type

    // Check if we have this type locally. If not, recurse up the parent chain
    if (components.find(typeid(T)) != components.end()) {
      // We have this component locally. Get the type container
      container = &components[typeid(T)];
    } else if (this->parent != nullptr) {
      container = this->parent->find_container<T>();
    }

    return container;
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
    for (std::pair<const std::type_index, CppInject::Context::TypeContainer>
             component : components) {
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
  // template <Scope scope>
  // void configure(const std::type_info &typeInfo,
  //                const ComponentManager &manager) {
  //   if (components.find(typeInfo) == components.end()) {
  //     components[typeInfo] = TypeContainer{manager, nullptr, scope, nullptr};
  //   }
  // }

  /**
   * @brief configures a component with the given factory and destroyer
   *
   * @tparam scope the scope of the component
   * @param typeInfo the type of the component to configure
   * @param factory the factory method
   * @param destroyer the destroyer method
   */
  // template <Scope scope = GLOBAL_SCOPE>
  // void configure(const std::type_info &typeInfo, const FactoryMethod
  // &factory,
  //                const DestroyerMethod &destroyer) {
  //   configure<scope>(typeInfo, ComponentManager(factory, destroyer));
  // }

  template <class T, Scope scope = GLOBAL_SCOPE>
  void configure(const ComponentManager &manager) {
    if(initialized) {
      throw InjectException("Adding components to the context after it has been initialized is not currently supported");
    }
    // configure<scope>(typeid(T), activator);
    if (components.find(typeid(T)) == components.end()) {
      components[typeid(T)] =
          TypeContainer{manager, new TDestroyer<T>(this), scope, nullptr};
    }
  }

  template <class T, Scope scope = GLOBAL_SCOPE>
  void configure(const FactoryMethod &factory) {
    configure<T, scope>(factory, defaultDestroyer<T>);
  }

  template <class T, Scope scope = GLOBAL_SCOPE>
  void configure(const FactoryMethod &factory,
                 const DestroyerMethod &destroyer) {
    configure<T, scope>(ComponentManager(factory, destroyer));
  }

  /**
   * @brief Default configuration for a component
   *
   * @tparam T the type to configure
   * @tparam scope the scope to configure with, defaults to GLOBAL_SCOPE
   */
  template <class T, Scope scope = GLOBAL_SCOPE,
            typename std::enable_if<!std::is_base_of<Component, T>::value>::type
                * = nullptr>
  void configure() {
    static_assert(!std::is_base_of<CppInject::Component, T>::value,
                  "type must not be a Component");
    configure<T, scope>(ComponentManager(defaultFactory<T>, defaultDestroyer<T>));
  }

  /**
   * @brief Default configuration for a component
   *
   * @tparam T the type to configure
   * @tparam scope the scope to configure with, defaults to GLOBAL_SCOPE
   */
  template <class T, Scope scope = GLOBAL_SCOPE,
            typename std::enable_if<std::is_base_of<Component, T>::value>::type
                * = nullptr>
  void configure() {
    static_assert(std::is_base_of<CppInject::Component, T>::value,
                  "type must be a Component");
    configure<T, scope>(ComponentManager(defaultBeanFactory<T>, defaultDestroyer<T>));
  }

  /**
   * @brief returns a component of type T.
   * The component must be registered, otherwise a nullptr will be returned
   * If an instance exists, it will be returned, otherwise a new instance will
   * be created
   *
   * This method will check the parent scope if the component scope is
   * GLOBAL_SCOPE
   *
   * @tparam T the component type to get
   * @return T* a pointer to the managed instance
   */
  template <class T> T *get() {
    // find the type container (recurses into parent)
    TypeContainer *container = this->find_container<T>();

    // return value
    void *value = nullptr;
    // check if we have a container registered. If not, this is not a managed
    // component
    if (container != nullptr) {
      // get the value
      value = this->create_or_return_instance(container);
    }

    return static_cast<T *>(value);
  }

  /**
   * @brief releases a component of type T
   * if the component is registered and has an instance, it will be destroyed
   *
   * @tparam T the type to destroyer
   */
  template <class T> void release() {
    void *value = nullptr;
    if (components.find(typeid(T)) != components.end()) {
      // Found, maybe null
      value = components[typeid(T)].instance;
    }

    if (value != nullptr) {
      {
        std::lock_guard<std::mutex> lock(mutex);
        components[typeid(T)].activator.getDestroyer<T>()(
            static_cast<T *>(value));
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
  template <class T,
            typename std::enable_if<std::is_base_of<Component, T>::value>::type
                * = nullptr>
  T *make(Context *context) {
    TypeContainer *container = this->find_container<T>();

    if (container != nullptr) {
      FactoryMethod factory = container->activator.getFactory();
      T *instance = static_cast<T *>(factory(context));
      if (((Component *)instance)->postConstruct(context)) {
        return instance;
      } else {
        delete instance;
        return nullptr;
      }
    }
    return nullptr;
  }

  /**
   * @brief creates an instance of type T, but does not manage it.
   *
   * @tparam T the type to create
   * @return T* a pointer to a new T
   */
  template <class T,
            typename std::enable_if<std::is_base_of<Component, T>::value>::type
                * = nullptr>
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
  template <class T, typename... Args,
            typename std::enable_if<std::is_base_of<Component, T>::value>::type
                * = nullptr>
  T *constructor(Args &&...args) {
    T *t = new T(std::forward<Args>(args)...);

    std::optional<std::string> pcopt = ((Component *)t)->postConstruct(this);

    if (!pcopt) {
      return t;
    } else {
      delete t;
      return nullptr;
    }
  }

  template <class T> void insert(T *t) {
    // check if we have this type managed
    TypeContainer *container = this->find_container<T>();

    if (container != nullptr) {
      if (container->instance != nullptr) {
        this->release<T>();
      }
      container->instance = t;
      container->destroyer = new TDestroyer<T>(this);
    }
  }

  void initialize() {
    if (initialized)
      return; // only init once
    // recurse up to parent first
    if (parent != nullptr) {
      parent->initialize();
    }
    // iterate through the types we have
    for (std::pair<const std::type_index, CppInject::Context::TypeContainer>
             &component : components) {
      // check if the instance doesn't exist
      if (component.second.instance == nullptr) {
        // create the instance
        create_or_return_instance(&component.second);
      }
    }
    // set that we're initialized
    initialized = true;
  }
};

} // namespace CppInject