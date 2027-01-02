#pragma once

#include <memory>
#include "Components/HurtBoxComponent.h"
#include "Components/RaycastComponent.h"
#include "Core/Scene/Scene.h"

// one per running game. The root is a normal scene, it's the root only because the world points to it
struct World {
    std::shared_ptr<Scene> root;   // the recipe: what the file holds. Playing never changes it
    std::shared_ptr<Scene> live;   // the cake: made from root when play starts, empty when stopped
    std::shared_ptr<Scene> tools;  // engine scripts: always running, never drawn. From a file: loadScene(path)->makeLive()
    std::shared_ptr<Scene> next;   // waits here until the next update, see open
    bool paused = false;           // time stands still, but scripts still run, so a pause menu can react

    // playing hides the mouse and keeps it in the game. Every play starts with true, a script with a menu can change it
    //   world().lockCursor = false;
    bool lockCursor = true;

    void play() {
        paused = false;
        lockCursor = true;   // before start, so a script can already change it there
        live = root->makeLive();
        live->start();
    }

    void stop() {
        paused = false;
        live.reset();
    }

    // changes to another scene. If the game was playing, the new one starts playing too
    // not right away but at the next update, so a script can call it without deleting itself halfway. Null does nothing
    //   world().open(Engine::instance().scenes().loadScene("assets/scenes/level2.scn"));
    void open(std::shared_ptr<Scene> scene) {
        if (scene) next = std::move(scene);
    }

    void update(float dt) {
        if (next) {
            const std::shared_ptr<Scene> old = live;   // kept until the new one exists, so they can't get the same address: the editor compares it
            stop();
            root = std::move(next);
            if (old) play();
        }

        if (tools) {   // first, so it can start or stop the game safely
            tools->update(dt);
            tools->flush();
        }

        const std::shared_ptr<Scene> playing = live;   // kept until the end, so a script can call stop or play without deleting itself
        if (playing) playing->update(paused ? 0.0f : dt);
        if (playing && playing == live && !paused) {   // last, when everything has moved
            updateRaycasts(*playing);
            updateHurtBoxes(*playing);
        }
        if (playing && playing == live) playing->flush();
    }

    // what to draw right now
    Scene& active() { return live ? *live : *root; }
};
