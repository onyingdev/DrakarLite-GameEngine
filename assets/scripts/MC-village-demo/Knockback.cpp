#include "scripts/MC-village-demo/Knockback.h"

#include <cmath>
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"

// sits on an EntityObjects: moves everyone who was thrown back, until they stand still on the ground again
struct KnockbackScript : Script {
    float drag    = 5.0f;    // how fast they slow down. Somebody hit with strength 10 slides 10 / drag = 2 meters
    float gravity = 20.0f;   // meters per second, every second

    void fields(Fields& f) override {
        f.add("drag", drag);
        f.add("gravity", gravity);
    }

    void tick(float dt) override {
        if (!pool()) return;
        const float slower = std::exp(-drag * dt);   // the same slide at every frame rate

        // on all processor cores: everyone only changes its own data
        pool()->entities.eachParallel<Knockback, Place>([&](Entity, Knockback& knockback, Place& place) {
            glm::vec3& velocity = knockback.velocity;
            if (velocity == glm::vec3(0.0f)) return;

            place.position.x += velocity.x * dt;
            place.position.z += velocity.z * dt;
            velocity.x *= slower;
            velocity.z *= slower;

            // the hop. Only the difference is added, so it lands at the height where it started
            const float before = knockback.height;
            velocity.y       -= gravity * dt;
            knockback.height += velocity.y * dt;
            if (knockback.height <= 0.0f) {
                knockback.height = 0.0f;
                velocity.y       = 0.0f;
            }
            place.position.y += knockback.height - before;

            const bool slow = glm::length(glm::vec2(velocity.x, velocity.z)) < 0.1f;
            if (slow && knockback.height == 0.0f) velocity = glm::vec3(0.0f);
        });
    }
};

REGISTER_COMPONENT(KnockbackScript, "Knockback");
