#include "Core/Scene/Object.h"
#include "Core/Scene/Scene.h"

// TODO: a scene that contains itself would never stop copying or drawing, refuse it when adding

// ----------------- shared by both object types

void Object::copyTo(Object& live) const
{
    live.name = name;

    for (const auto& component : components) {
        auto copy = component->copy(*component);
        copy->owner = &live;   // the old owner was copied too
        live.components.push_back(std::move(copy));
    }

    if (scene) live.scene = scene->makeLive();
}

void Object::startSelf()
{
    for (const auto& component : components) component->start();
    if (scene) scene->start();
}

void Object::updateSelf(float dt)
{
    for (const auto& component : components) component->update(dt);
    if (scene) scene->update(dt);
}

// ----------------- GameObject

std::unique_ptr<GameObject> GameObject::makeLive(Scene* in) const
{
    // the file's parts first, then our own go on the same object
    auto live = source ? source->makeLive(in) : std::make_unique<GameObject>();
    copyTo(*live);
    live->inScene   = in;
    live->transform = transform;
    for (const auto& child : children) live->children.push_back(child->makeLive(in));

    // the copies belong to this one placement, so they can know what they are placed under
    for (const auto& child : live->children) child->parent = live.get();
    if (live->scene) {
        live->scene->holder = live.get();
        for (const auto& object : live->scene->gameObjects) object->parent = live.get();
    }
    return live;
}

glm::mat4 GameObject::worldMatrix() const
{
    if (parent) return parent->worldMatrix() * transform.matrix();
    return transform.matrix();
}

void GameObject::start()
{
    startSelf();
    for (const auto& child : children) child->start();
}

void GameObject::update(float dt)
{
    updateSelf(dt);
    for (const auto& child : children) child->update(dt);
}

void GameObject::draw(const glm::mat4& parentWorld, IShader& shader) const
{
    glm::mat4 world = parentWorld * transform.matrix();

    if (source) source->draw(world, shader);

    for (const auto& component : components)
        component->draw(world, shader);

    for (const auto& child : children)
        child->draw(world, shader);

    if (scene) {
        for (const auto& child : scene->gameObjects)
            child->draw(world, shader);
        for (const auto& child : scene->entityObjects)
            child->draw(world, shader);
    }
}

// ----------------- CanvasObject

std::unique_ptr<CanvasObject> CanvasObject::makeLive(Scene* in) const
{
    auto live = std::make_unique<CanvasObject>();
    copyTo(*live);
    live->inScene   = in;
    live->transform = transform;
    for (const auto& child : children) live->children.push_back(child->makeLive(in));
    return live;
}

void CanvasObject::start()
{
    startSelf();
    for (const auto& child : children) child->start();
}

void CanvasObject::update(float dt)
{
    updateSelf(dt);
    for (const auto& child : children) child->update(dt);
}
