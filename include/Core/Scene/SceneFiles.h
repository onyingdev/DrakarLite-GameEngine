#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>
#include "Core/FileManager.h"
#include "Core/Scene/ComponentTypes.h"
#include "Core/Scene/Scene.h"
#include "Render/API/IModel.h"

// rapidyaml's types, only named here. SceneFiles.cpp is the only file that includes it
namespace c4::yml { class ConstNodeRef; class Tree; }

// loads .gobj and .scn files. Asking for the same file twice gives the same one back, so it's shared, never copied
// a mistake in a file never stops the engine: it says what is wrong and goes on without that part
struct SceneFiles {
    FileManager& files;
    ComponentTypes types;                                         // the engine's own are in it, a game adds its scripts
    std::map<std::string, std::shared_ptr<GameObject>> objects;   // everything loaded so far, by path
    std::map<std::string, std::shared_ptr<Scene>> scenes;
    std::map<std::string, std::unique_ptr<IModel>> models;        // clear it before the window closes, they live on the graphics card
    std::set<std::string> loading;                                // files we are in the middle of, to notice one that contains itself

    explicit SceneFiles(FileManager& files);

    // null if the file isn't there or can't be read. user = the file that asks for this one, so files.usedBy knows
    //   auto car = scenes.loadObject("assets/objects/car.gobj");
    std::shared_ptr<GameObject> loadObject(const std::string& file, const std::string& user = "");

    // the same for a scene
    //   world.root = scenes.loadScene("assets/scenes/root.scn");
    std::shared_ptr<Scene> loadScene(const std::string& file, const std::string& user = "");

    // one model per file, however many objects show it. Null if it can't be loaded
    //   mesh->model = scenes.loadModel("assets/models/Cube/Cube.gltf", "assets/objects/car.gobj");
    const IModel* loadModel(const std::string& file, const std::string& user);

    // ----- inside, only the functions above need these

    // reads the file into tree and adds it to loading. False if that didn't work
    bool open(const std::string& path, c4::yml::Tree& tree);

    std::unique_ptr<GameObject>   readObject(c4::yml::ConstNodeRef node, const std::string& path);
    std::unique_ptr<CanvasObject> readCanvas(c4::yml::ConstNodeRef node, const std::string& path);

    // what both object types have: a nested scene and components
    void readShared(c4::yml::ConstNodeRef node, Object& object, const std::string& path, const std::string& where);
};
