#include "Core/Scene/Scene.h"
#include "Core/engine.h"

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

GameObject* Scene::spawn(const std::string& file)
{
    const std::shared_ptr<GameObject> recipe = Engine::instance().scenes().loadObject(file);   // it already says why it can't
    return recipe ? spawn(*recipe) : nullptr;
}

GameObject* Scene::spawn(const GameObject& recipe)
{
    spawned.push_back(recipe.makeLive(this));
    spawned.back()->parent = holder;
    return spawned.back().get();
}

template<typename T>
static void flushNested(const std::vector<std::unique_ptr<T>>& objects)
{
    for (const auto& object : objects) {
        if (object->scene) object->scene->flush();
        flushNested(object->children);
    }
}

static void takeDestroyed(std::vector<std::unique_ptr<GameObject>>& objects, std::vector<std::unique_ptr<GameObject>>& dead)
{
    for (auto& object : objects) {
        if (object->destroyed) dead.push_back(std::move(object));
        else                   takeDestroyed(object->children, dead);
    }
    std::erase_if(objects, [](const auto& object) { return !object; });
}

// its children and nested scene too
template<typename T>
static void tellDestroyed(const T& object)
{
    for (const auto& component : object.components) component->onDestroy();
    for (const auto& child : object.children) tellDestroyed(*child);
    if (!object.scene) return;
    for (const auto& inside : object.scene->gameObjects)   tellDestroyed(*inside);
    for (const auto& inside : object.scene->canvasObjects) tellDestroyed(*inside);
    for (const auto& inside : object.scene->entityObjects)
        for (const auto& component : inside->components) component->onDestroy();
}

void Scene::flush()
{
    // start can spawn more, those wait for the next flush
    std::vector<std::unique_ptr<GameObject>> added;
    added.swap(spawned);
    const size_t first = gameObjects.size();
    for (auto& object : added)
        if (!object->destroyed) gameObjects.push_back(std::move(object));
    for (size_t i = first; i < gameObjects.size(); i++) gameObjects[i]->start();   // all are in now, so they can find each other

    flushNested(gameObjects);
    flushNested(canvasObjects);

    // out of the scene first, so onDestroy can destroy and spawn others
    std::vector<std::unique_ptr<GameObject>> dead;
    takeDestroyed(gameObjects, dead);
    for (const auto& object : dead) tellDestroyed(*object);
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
