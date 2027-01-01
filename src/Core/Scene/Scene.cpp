#include "Core/Scene/Scene.h"

std::shared_ptr<Scene> Scene::makeLive() const
{
    auto live = std::make_shared<Scene>();
    live->name = name;
    for (const auto& object : gameObjects)   live->gameObjects.push_back(object->makeLive(live.get()));
    for (const auto& object : canvasObjects) live->canvasObjects.push_back(object->makeLive(live.get()));
    for (const auto& object : entityObjects) live->entityObjects.push_back(object->makeLive(live.get()));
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

template<typename T>
static Scene* findSceneIn(const std::vector<std::unique_ptr<T>>& objects, const std::string& sceneName)
{
    for (const auto& object : objects) {
        if (object->scene) {
            if (Scene* found = object->scene->findScene(sceneName)) return found;
        }
        if (Scene* found = findSceneIn(object->children, sceneName)) return found;
    }
    return nullptr;
}

Scene* Scene::findScene(const std::string& sceneName)
{
    if (name == sceneName) return this;
    if (Scene* found = findSceneIn(gameObjects, sceneName)) return found;
    return findSceneIn(canvasObjects, sceneName);
}
