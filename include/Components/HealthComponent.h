#pragma once

#include "Core/Scene/Component.h"

struct HealthComponent : Component {
    float health = 100.0f;

    void fields(Fields& f) override { f.add("health", health); }
};
