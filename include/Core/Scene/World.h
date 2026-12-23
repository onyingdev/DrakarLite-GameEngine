#pragma once

#include <memory>
#include "Core/Scene/Scene.h"

// one per running game. The root is a normal scene, it's the root only because the world points to it
struct World {
    std::shared_ptr<Scene> root;   // the recipe: what the file holds. Playing never changes it
    std::shared_ptr<Scene> live;   // the cake: made from root when play starts, empty when stopped

    void play() {
        live = root->makeLive();
        live->start();
    }

    void stop() { live.reset(); }

    // what to draw right now
    Scene& active() { return live ? *live : *root; }
};
