#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"

// sits on an EntityObjects: makes the crowd. pool()->entities is where its people live
struct CrowdSpawner : Script {
    void fields(Fields& /*f*/) override {
    }

    // once, when play starts
    void start() override {
        Entities& entities = pool()->entities;
        const Entity person = entities.create();

        Place place;
        place.position = glm::vec3(0.0f, -0.8f, 0.0f);
        place.scale    = glm::vec3(0.2f);
        entities.add(person, place);
    }

    // every frame, once for the whole crowd and not once per entity
    void tick(float /*dt*/) override {
    }
};

REGISTER_COMPONENT(CrowdSpawner, "CrowdSpawner");
