#include "Core/Scene/Item.h"
#include "Core/Scene/Scene.h"

// TODO: a scene that contains itself would never stop copying or drawing, refuse it when adding

// ----------------- shared by both item types

void Item::copyTo(Item& live) const
{
    live.name = name;

    for (const auto& component : components) {
        auto copy = component->clone();
        copy->owner = &live;   // clone copied the old owner
        live.components.push_back(std::move(copy));
    }

    if (scene) live.scene = scene->makeLive();
}

void Item::startSelf()
{
    for (const auto& component : components) component->start();
    if (scene) scene->start();
}

void Item::updateSelf(float dt)
{
    for (const auto& component : components) component->update(dt);
    if (scene) scene->update(dt);
}

// ----------------- GameItem

std::unique_ptr<GameItem> GameItem::makeLive() const
{
    auto live = std::make_unique<GameItem>();
    copyTo(*live);
    live->transform = transform;
    for (const auto& child : children) live->children.push_back(child->makeLive());

    // the copies belong to this one placement, so they can know what they are placed under
    for (const auto& child : live->children) child->parent = live.get();
    if (live->scene) {
        for (const auto& item : live->scene->gameItems) item->parent = live.get();
    }
    return live;
}

glm::mat4 GameItem::worldMatrix() const
{
    if (parent) return parent->worldMatrix() * transform.matrix();
    return transform.matrix();
}

void GameItem::start()
{
    startSelf();
    for (const auto& child : children) child->start();
}

void GameItem::update(float dt)
{
    updateSelf(dt);
    for (const auto& child : children) child->update(dt);
}

void GameItem::draw(const glm::mat4& parentWorld, IShader& shader) const
{
    glm::mat4 world = parentWorld * transform.matrix();

    for (const auto& component : components)
        component->draw(world, shader);

    for (const auto& child : children)
        child->draw(world, shader);

    if (scene) {
        for (const auto& child : scene->gameItems)
            child->draw(world, shader);
    }
}

// ----------------- CanvasItem

std::unique_ptr<CanvasItem> CanvasItem::makeLive() const
{
    auto live = std::make_unique<CanvasItem>();
    copyTo(*live);
    live->transform = transform;
    for (const auto& child : children) live->children.push_back(child->makeLive());
    return live;
}

void CanvasItem::start()
{
    startSelf();
    for (const auto& child : children) child->start();
}

void CanvasItem::update(float dt)
{
    updateSelf(dt);
    for (const auto& child : children) child->update(dt);
}
