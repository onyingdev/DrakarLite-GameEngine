#pragma once

#include <memory>
#include <string>
#include <vector>
#include "Core/Scene/Component.h"
#include "Core/Scene/Transform.h"

struct Scene;   // the full type is in Scene.h, which needs this file first
struct EntityObjects;

// what GameObject and CanvasObject have in common.
// Objects are always held by unique_ptr: they never move in memory, so a component can keep a pointer to its owner
struct Object {
    std::string name;
    std::vector<std::unique_ptr<Component>> components;
    std::shared_ptr<Scene> scene;   // nested scene, shared by everyone who points to it
    Scene* inScene = nullptr;       // the scene this object is in. Set by makeLive, so only while playing
    std::shared_ptr<bool> life = std::make_shared<bool>(true);   // gone when the object is, see Ref.h

    virtual ~Object() = default;

    // null if it's another type. Scripts ask this thousands of times per frame, and dynamic_cast is slower
    virtual GameObject*    asGameObject()    { return nullptr; }
    virtual EntityObjects* asEntityObjects() { return nullptr; }

    // adds a new T and returns it, so its values can be set
    template<typename T>
    T* addComponent() {
        auto component = makeComponent<T>();
        component->owner = this;
        T* result = component.get();
        components.push_back(std::move(component));
        return result;
    }

    // the first T on this object, or null
    template<typename T>
    T* getComponent() const {
        for (const auto& component : components)
            if (T* found = dynamic_cast<T*>(component.get())) return found;
        return nullptr;
    }

    // the part of makeLive, start and update that both object types share: components and nested scene
    void copyTo(Object& live) const;
    void startSelf();
    void updateSelf(float dt);
};

struct GameObject : Object {
    Transform3D transform;          // built in
    std::vector<std::unique_ptr<GameObject>> children;

    // what this object is made of, from a .gobj file. Shared by everyone placed from it, so change it once and all change
    // null when there is no file, and always null while playing: makeLive gives each object its own copy of the parts
    // the file never has a place of its own, name and transform come from this object
    std::shared_ptr<GameObject> source;

    // the object this one is placed under: its parent, or the object that holds its nested scene. Null at the top
    // set by makeLive, so only while playing: in the recipe a shared scene can sit under many objects at once
    GameObject* parent = nullptr;

    GameObject* asGameObject() override { return this; }

    // where this object is in the world, parents included. Its position is glm::vec3(worldMatrix()[3])
    // needs parent, so only correct while playing
    glm::mat4 worldMatrix() const;

    std::unique_ptr<GameObject> makeLive(Scene* in = nullptr) const;   // a separate copy to play with, models stay shared
    void start();
    void update(float dt);

    // deletes it at the end of this frame, with its children and its nested scene. Only while playing
    void destroy() { destroyed = true; }
    bool destroyed = false;

    // draws this object, its children and its nested scene. parentWorld = where the parent is in the world
    void draw(const glm::mat4& parentWorld, IShader& shader) const;
};

// placed on the window, but what it shows can be 3D
struct CanvasObject : Object {
    Transform2D transform;          // built in
    std::vector<std::unique_ptr<CanvasObject>> children;

    std::unique_ptr<CanvasObject> makeLive(Scene* in = nullptr) const;
    void start();
    void update(float dt);
};
