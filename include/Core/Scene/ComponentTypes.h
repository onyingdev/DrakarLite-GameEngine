#pragma once

#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include "Core/Scene/Component.h"

// the names files use for components: "Spin" -> makes a SpinComponent
struct ComponentTypes {
    std::map<std::string, std::function<std::unique_ptr<Component>()>> makers;

    // REGISTER_COMPONENT calls this, nobody else has to
    template<typename T>
    void add(const std::string& name) {
        if (makers.contains(name)) std::cerr << "[Components] two components are called \"" << name << "\", only one of them will work\n";
        makers[name] = [name] {
            auto component = makeComponent<T>();
            component->typeName = name;
            return component;
        };
    }
};

// the one list, for the engine and the game together
ComponentTypes& allComponents();

// a component or script puts itself in the list, before main starts. One line at the bottom of its own .cpp:
//   REGISTER_COMPONENT(PlayerScript, "Player");
// always in a .cpp: a header does nothing until someone includes it, and would register again in the next program part
#define REGISTER_COMPONENT(Type, name) \
    [[maybe_unused]] static const bool registered_##Type = (allComponents().add<Type>(name), true)
