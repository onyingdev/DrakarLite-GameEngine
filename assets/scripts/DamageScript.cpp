#include <iostream>
#include "Components/HealthComponent.h"
#include "Components/HurtBoxComponent.h"
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"

// hurts everything with Health that enters its HurtBox, once each time
struct DamageScript : Script {
    float damage = 10.0f;

    void fields(Fields& f) override { f.add("damage", damage); }

    void onTriggerEnter(HurtBoxComponent& other) override {
        auto* health = other.owner->getComponent<HealthComponent>();
        if (!health) return;
        health->health -= damage;
        std::cout << other.owner->name << " got hurt, health " << health->health << "\n";
    }
};

REGISTER_COMPONENT(DamageScript, "Damage");
