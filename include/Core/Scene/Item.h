#pragma once

#include <memory>
#include <string>
#include <vector>
#include "Core/Scene/Component.h"
#include "Core/Scene/Transform.h"

struct Scene;   // the full type is in Scene.h, which needs this file first

// what GameItem and CanvasItem have in common.
// Items are always held by unique_ptr: they never move in memory, so a component can keep a pointer to its owner
struct Item {
    std::string name;
    std::vector<std::unique_ptr<Component>> components;
    std::shared_ptr<Scene> scene;   // nested scene, shared by everyone who points to it

    virtual ~Item() = default;

    // adds a new T and returns it, so its values can be set
    template<typename T>
    T* addComponent() {
        auto component = std::make_unique<T>();
        component->owner = this;
        T* result = component.get();
        components.push_back(std::move(component));
        return result;
    }

    // the first T on this item, or null
    template<typename T>
    T* getComponent() const {
        for (const auto& component : components)
            if (T* found = dynamic_cast<T*>(component.get())) return found;
        return nullptr;
    }

    // the part of makeLive, start and update that both item types share: components and nested scene
    void copyTo(Item& live) const;
    void startSelf();
    void updateSelf(float dt);
};

struct GameItem : Item {
    Transform3D transform;          // built in
    std::vector<std::unique_ptr<GameItem>> children;

    // the item this one is placed under: its parent, or the item that holds its nested scene. Null at the top
    // set by makeLive, so only while playing: in the recipe a shared scene can sit under many items at once
    GameItem* parent = nullptr;

    // where this item is in the world, parents included. Its position is glm::vec3(worldMatrix()[3])
    // needs parent, so only correct while playing
    glm::mat4 worldMatrix() const;

    std::unique_ptr<GameItem> makeLive() const;   // a separate copy to play with, models stay shared
    void start();
    void update(float dt);

    // draws this item, its children and its nested scene. parentWorld = where the parent is in the world
    void draw(const glm::mat4& parentWorld, IShader& shader) const;
};

// placed on the window, but what it shows can be 3D
struct CanvasItem : Item {
    Transform2D transform;          // built in
    std::vector<std::unique_ptr<CanvasItem>> children;

    std::unique_ptr<CanvasItem> makeLive() const;
    void start();
    void update(float dt);
};
