#pragma once

#include <memory>
#include <string>
#include <vector>
#include "Core/Scene/EntityObjects.h"
#include "Core/Scene/Object.h"

struct Scene {
    std::string name;
    std::vector<std::unique_ptr<GameObject>> gameObjects;
    std::vector<std::unique_ptr<CanvasObject>> canvasObjects;
    std::vector<std::unique_ptr<EntityObjects>> entityObjects;

    // a separate copy to play with. Nested scenes are copied too, once for every placement
    std::shared_ptr<Scene> makeLive() const;
    void start();
    void update(float dt);

    // the first game object with this name, children included, or null
    // doesn't look inside nested scenes: names repeat there, so go step by step
    // children from a .gobj file are only found while playing, before that they are shared and belong to nobody
    GameObject* find(const std::string& objectName) const;

    // this scene or the first one nested in it with this name, or null
    Scene* findScene(const std::string& sceneName);
};
