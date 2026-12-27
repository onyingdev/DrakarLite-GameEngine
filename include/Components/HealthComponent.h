#pragma once

#include "Core/Scene/Component.h"

struct HealthComponent : Component {
    float health = 100.0f;

    std::unique_ptr<Component> clone() const override { return std::make_unique<HealthComponent>(*this); }

    void fields(Fields& f) override { f.add("health", health); }
};
