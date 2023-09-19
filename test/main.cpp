#include <iostream>
#include "CppInject.h"
#include <memory>


class Foo {
    public:
        Foo() {
        }

        ~Foo() {
        }

        std::string getName() {
            return "Test Name";
        }
};

class Bar : public CppInject::Component {
private:
    Foo *foo;
    std::string extra;

    bool postConstruct(CppInject::Context *context) override {
        foo = context->get<Foo>();
        return true;
    }

  public:
    Bar() : extra("") {}

    Bar(std::string extra) : extra(extra) {}

    ~Bar() {
    }

    void sayHi() {
        std::cout << "Hi " << foo->getName() << "! " << extra << std::endl;
    }
};

int main() {
    CppInject::Context context;
    context.configure<Foo>();
    context.configure<Bar, CppInject::LOCAL_SCOPE>();

    CppInject::Context childContext(&context);

    Bar *bar = childContext.get<Bar>();

    bar->sayHi();

    Bar* bar2 = childContext.constructor<Bar>("extra");

    bar2->sayHi();

    delete bar2;

    return 0;
}
