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

static GameItem* findIn(const std::vector<std::unique_ptr<GameItem>>& items, const std::string& itemName)
{
    for (const auto& item : items) {
        if (item->name == itemName) return item.get();
        if (GameItem* found = findIn(item->children, itemName)) return found;
    }
    return nullptr;
}

GameItem* Scene::find(const std::string& itemName) const
{
    return findIn(gameItems, itemName);
}
