#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>
#include "Core/FileManager.h"
#include "Core/Scene/Scene.h"
#include "Render/API/IModel.h"
#include "Render/API/RenderSettings.h"

// rapidyaml's types, only named here. SceneFiles.cpp is the only file that includes it
namespace c4::yml { class ConstNodeRef; class Tree; }

// one loaded file, to know at saving if something changed
struct SavedFile {
    std::string disk;      // the text in the file. Different later = someone else changed it
    std::string written;   // what we would write for it. Different later = changed in the editor
};

// loads and saves .gobj and .scn files. Asking for the same file twice gives the same one back, so it's shared, never copied
// a mistake in a file never stops the engine: it says what is wrong and goes on without that part
struct SceneFiles {
    FileManager& files;
    std::map<std::string, std::shared_ptr<GameObject>> objects;   // everything loaded so far, by path
    std::map<std::string, std::shared_ptr<Scene>> scenes;
    std::map<std::string, std::unique_ptr<IModel>> models;        // clear it before the window closes, they live on the graphics card
    std::set<std::string> loading;                                // files we are in the middle of, to notice one that contains itself
    TextureFilter textureFilter = TextureFilter::Trilinear;       // for the models loaded from now on. The engine sets it from the settings
    bool faceCulling = false;                                     // the same
    std::map<std::string, SavedFile> saved;                       // by path, as they were at the last load or save

    explicit SceneFiles(FileManager& files);

    // null if the file isn't there or can't be read. user = the file that asks for this one, so files.usedBy knows
    //   auto car = scenes.loadObject("assets/objects/car.gobj");
    std::shared_ptr<GameObject> loadObject(const std::string& file, const std::string& user = "");

    // the same for a scene
    //   world.root = scenes.loadScene("assets/scenes/root.scn");
    std::shared_ptr<Scene> loadScene(const std::string& file, const std::string& user = "");

    // one model per file, however many objects show it. Null if it can't be loaded
    //   mesh->model = scenes.loadModel("assets/models/Cube/Cube.gltf", "assets/objects/car.gobj");
    const IModel* loadModel(const std::string& file, const std::string& user = "");

    // writes every loaded scene and object file that changed, the others aren't touched. False if one couldn't be saved
    // it saves the recipe, so nothing that happened while playing. Only values that aren't the default are written
    // the comment lines at the top of a file stay, the other comments are lost
    //   if (!scenes.save()) ...   // it already says why
    bool save();

    // ----- inside, only the functions above need these

    void remember(const std::string& path, const std::string& written);
    bool saveFile(const std::string& path, const std::string& written);

    // reads the file into tree and adds it to loading. False if that didn't work
    bool open(const std::string& path, c4::yml::Tree& tree);

    std::unique_ptr<GameObject>   readObject(c4::yml::ConstNodeRef node, const std::string& path);
    std::unique_ptr<CanvasObject> readCanvas(c4::yml::ConstNodeRef node, const std::string& path);
    std::unique_ptr<EntityObjects> readEntities(c4::yml::ConstNodeRef node, const std::string& path);

    // what the object types share: components, and a nested scene except for EntityObjects
    void readShared(c4::yml::ConstNodeRef node, Object& object, const std::string& path, const std::string& where);
};
