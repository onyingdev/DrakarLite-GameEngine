#include "Core/Scene/Scene.h"

std::shared_ptr<Scene> Scene::makeLive() const
{
    auto live = std::make_shared<Scene>();
    live->name = name;
    for (const auto& object : gameObjects)   live->gameObjects.push_back(object->makeLive());
    for (const auto& object : canvasObjects) live->canvasObjects.push_back(object->makeLive());
    for (const auto& object : entityObjects) live->entityObjects.push_back(object->makeLive());
    return live;
}

void Scene::start()
{
    for (const auto& object : gameObjects)   object->start();
    for (const auto& object : canvasObjects) object->start();
    for (const auto& object : entityObjects) object->start();
}

void Scene::update(float dt)
{
    for (const auto& object : gameObjects)   object->update(dt);
    for (const auto& object : canvasObjects) object->update(dt);
    for (const auto& object : entityObjects) object->update(dt);   // one after the other, each uses all cores itself
    if (dt > 0.0f) pushEntitiesApart(entityObjects);               // not while paused
}

static GameObject* findIn(const std::vector<std::unique_ptr<GameObject>>& objects, const std::string& objectName)
{
    for (const auto& object : objects) {
        if (object->name == objectName) return object.get();
        if (GameObject* found = findIn(object->children, objectName)) return found;
    }
    return nullptr;
}

GameObject* Scene::find(const std::string& objectName) const
{
    return findIn(gameObjects, objectName);
}
