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
    std::vector<std::unique_ptr<GameObject>> spawned;   // wait here until the next flush
    GameObject* holder = nullptr;                       // the object this nested scene sits on. Only while playing

    // a separate copy to play with. Nested scenes are copied too, once for every placement
    std::shared_ptr<Scene> makeLive() const;
    void start();
    void update(float dt);

    // makes a new object from a file, or a copy of another object. Only while playing. Null if the file can't be loaded
    // you can set its values right away. It joins the scene at the end of this frame: then it starts, and find sees it
    //   if (GameObject* bullet = scene().spawn("assets/objects/bullet.gobj")) bullet->transform.position = place;
    GameObject* spawn(const std::string& file);
    GameObject* spawn(const GameObject& recipe);

    // adds the spawned objects and deletes the destroyed ones, nested scenes too. The world calls this at the end of every frame
    void flush();

    // the first game object with this name, children included, or null
    // doesn't look inside nested scenes: names repeat there, so go step by step
    // children from a .gobj file are only found while playing, before that they are shared and belong to nobody
    GameObject* find(const std::string& objectName) const;

    // this scene or the first one nested in it with this name, or null
    Scene* findScene(const std::string& sceneName);
};
