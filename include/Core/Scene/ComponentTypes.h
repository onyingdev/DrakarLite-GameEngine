#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include "Core/Scene/Component.h"

// the names files use for components: "Spin" -> makes a SpinComponent
struct ComponentTypes {
    std::map<std::string, std::function<std::unique_ptr<Component>()>> makers;

    //   types.add<SpinComponent>("Spin");
    template<typename T>
    void add(const std::string& name) {
        makers[name] = [] { return std::make_unique<T>(); };
    }
};
