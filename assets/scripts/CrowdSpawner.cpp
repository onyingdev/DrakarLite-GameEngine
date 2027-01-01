#include "Core/Components/Script.h"
#include "Core/Scene/ComponentTypes.h"

// sits on an EntityObjects: makes the crowd. pool()->entities is where its people live
struct CrowdSpawner : Script {
    void fields(Fields& /*f*/) override {
    }

    // once, when play starts
    void start() override {
        // example of how to create an entity
        // Entities& entities = pool()->entities;
        // const Entity person = entities.create();

        // Place place;
        // place.position = glm::vec3(0.0f, -0.8f, 0.0f);
        // place.scale    = glm::vec3(0.2f); // change for actual model size
        // entities.add(person, place);
    }

    // every frame, once for the whole crowd and not once per entity
    void tick(float /*dt*/) override {
        if (!pool()) return;
        Entities& entities = pool()->entities;
        for (int i = 0; i < 1000; i++) {
            const Entity cube = entities.tryCreate();
            if (!entities.alive(cube)) break;

                Place place;
                place.position.x = (float)(i % 40) - 19.5f;   // column
                place.position.y = -0.8f;                     // on the ground
                place.position.z = (float)(i / 40) - 12.0f;   // row
                place.scale      = glm::vec3(0.2f);
                entities.add(cube, place);
        }
        //Place* place = entities.get<Place>(entities);
    }
};

REGISTER_COMPONENT(CrowdSpawner, "CrowdSpawner");
