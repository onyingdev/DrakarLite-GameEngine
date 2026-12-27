#include <iostream>
#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"
#include "scripts/PlayerScript.h"

// walks after the player and jumps along
struct FollowScript : Script {
    std::string target;               // name of the object to follow, it needs a PlayerScript
    float speed    = 2.0f;
    float distance = 3.0f;            // stops this close
    PlayerScript* player = nullptr;   // found in start, so it points to the playing copy and not to the recipe

    std::unique_ptr<Component> clone() const override { return std::make_unique<FollowScript>(*this); }

    void fields(Fields& f) override {
        f.add("target", target);
        f.add("speed", speed);
        f.add("distance", distance);
    }

    void start() override {
        GameObject* found = find(target);
        if (found) player = found->getComponent<PlayerScript>();
        if (!player) std::cerr << "[FollowScript] no object called \"" << target << "\" with a PlayerScript\n";
    }

    void tick(float dt) override {
        if (!player) return;
        glm::vec3& position = object()->transform.position;

        glm::vec3 way = player->object()->transform.position - position;
        way.y = 0.0f;   // walk on the ground only
        if (glm::length(way) > distance) position += glm::normalize(way) * speed * dt;

        position.y = player->jumpHeight;
    }
};

REGISTER_COMPONENT(FollowScript, "Follow");
