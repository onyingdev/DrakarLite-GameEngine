#include "Core/Scene/Scene.h"

std::shared_ptr<Scene> Scene::makeLive() const
{
    auto live = std::make_shared<Scene>();
    live->name = name;
    for (const auto& item : gameItems)   live->gameItems.push_back(item->makeLive());
    for (const auto& item : canvasItems) live->canvasItems.push_back(item->makeLive());
    return live;
}

void Scene::start()
{
    for (const auto& item : gameItems)   item->start();
    for (const auto& item : canvasItems) item->start();
}

void Scene::update(float dt)
{
    for (const auto& item : gameItems)   item->update(dt);
    for (const auto& item : canvasItems) item->update(dt);
}
