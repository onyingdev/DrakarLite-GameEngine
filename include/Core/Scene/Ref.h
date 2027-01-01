#pragma once

#include <memory>
#include <type_traits>
#include "Core/Scene/Object.h"

// remembers a GameObject or a component, and becomes null by itself when that is deleted
//   Ref<GameObject> target;
//   if (target) target->transform.position.y = 1.0f;
template<typename T>
struct Ref {
    Ref() = default;
    Ref(T* wanted) : target(wanted) {
        if (!target) return;
        if constexpr (std::is_base_of_v<Object, T>) life = target->life;
        else                                        life = target->owner->life;   // a component lives as long as its object
    }

    T* get() const { return life.expired() ? nullptr : target; }
    T* operator->() const { return get(); }
    explicit operator bool() const { return get() != nullptr; }

private:
    T* target = nullptr;
    std::weak_ptr<bool> life;
};
