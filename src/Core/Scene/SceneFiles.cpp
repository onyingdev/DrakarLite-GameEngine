#include "Core/Scene/SceneFiles.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <ryml.hpp>
#include <ryml_std.hpp>   // std::string for ryml

#include "Render/Assets/GLTFLoader.h"
#include "Render/GL/GLmodel.h"

// everything it can make by name
#include "Components/CameraComponent.h"
#include "Components/HealthComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"
#include "Core/Assets/Scripts/MouseTurn.h"
#include "Core/Assets/Scripts/PlayControls.h"
#include "Core/Assets/Scripts/ViewportCamera.h"

// ----------------- reading values, only used in this file

// mistakes in a file never stop the engine: it says what is wrong and goes on without that part
static void complain(const std::string& where, const std::string& what) {
    std::cerr << "[Scenes] " << where << ": " << what << "\n";
}

static std::string text(ryml::csubstr s) {
    return s.len > 0 ? std::string(s.str, s.len) : "";
}

// ----- one value from the file into ours. False if it isn't that kind of value, and then ours stays as it was

static bool convert(ryml::ConstNodeRef node, std::string& out) {
    if (!node.has_val()) return false;
    out = text(node.val());
    return true;
}

static bool convert(ryml::ConstNodeRef node, bool& out) {
    std::string word;
    if (!convert(node, word) || (word != "true" && word != "false")) return false;
    out = word == "true";
    return true;
}

static bool convert(ryml::ConstNodeRef node, float& out) {
    std::string word;
    if (!convert(node, word)) return false;
    std::istringstream in(word);
    float number;
    if (!(in >> number) || !(in >> std::ws).eof()) return false;   // eof: "50abc" isn't a number
    out = number;
    return true;
}

// [x, y] or [x, y, z]
template<int N>
static bool convert(ryml::ConstNodeRef node, glm::vec<N, float>& out) {
    if (!node.is_seq() || node.num_children() != N) return false;
    glm::vec<N, float> numbers;
    int i = 0;
    for (ryml::ConstNodeRef child : node.children())
        if (!convert(child, numbers[i++])) return false;
    out = numbers;
    return true;
}

// looks up "name:" and puts its value in out. Not written in the file = out keeps its default
template<typename T>
static void readValue(ryml::ConstNodeRef node, const std::string& name, T& out, const std::string& where) {
    if (!node.is_map()) return;
    ryml::ConstNodeRef value = node.find_child(ryml::to_csubstr(name));
    if (value.invalid() || (value.has_val() && value.val_is_null())) return;
    if (!convert(value, out)) complain(where, "\"" + name + "\" has the wrong kind of value, kept the default");
}

// the lines under "name:", for example under "children:". Empty if it isn't written
static std::vector<ryml::ConstNodeRef> readList(ryml::ConstNodeRef node, const std::string& name, const std::string& where) {
    std::vector<ryml::ConstNodeRef> lines;
    if (!node.is_map()) return lines;
    ryml::ConstNodeRef list = node.find_child(ryml::to_csubstr(name));
    if (list.invalid() || (list.has_val() && list.val_is_null())) return lines;
    if (!list.is_seq()) complain(where, "\"" + name + "\" must be a list, each line starting with -");
    else for (ryml::ConstNodeRef line : list.children()) lines.push_back(line);
    return lines;
}

// catches typing mistakes: "postion" would otherwise just do nothing
static void checkNames(ryml::ConstNodeRef node, const std::vector<std::string>& known, const std::string& where) {
    if (!node.is_map()) {
        complain(where, "expected lines like \"name: value\"");
        return;
    }
    for (ryml::ConstNodeRef child : node.children()) {
        const std::string name = text(child.key());
        if (std::find(known.begin(), known.end(), name) == known.end()) complain(where, "doesn't know \"" + name + "\"");
    }
}

// fills in a component's values from the file
struct FieldReader : Fields {
    ryml::ConstNodeRef node;            // { speed: 50 }
    std::string where;
    std::vector<std::string> names;     // everything the component has, for checkNames

    void add(const std::string& name, float& value) override       { names.push_back(name); readValue(node, name, value, where); }
    void add(const std::string& name, bool& value) override        { names.push_back(name); readValue(node, name, value, where); }
    void add(const std::string& name, std::string& value) override { names.push_back(name); readValue(node, name, value, where); }
};

// ----------------- SceneFiles

SceneFiles::SceneFiles(FileManager& f) : files(f) {
    // without this rapidyaml closes the whole program on a mistake in a file. open() catches these
    ryml::Callbacks callbacks;
    callbacks.set_error_basic([](ryml::csubstr message, const ryml::ErrorDataBasic&, void*) {
        throw std::runtime_error(text(message));
    });
    callbacks.set_error_parse([](ryml::csubstr message, const ryml::ErrorDataParse& error, void*) {
        throw std::runtime_error("line " + std::to_string(error.ymlloc.line) + ": " + text(message));
    });
    callbacks.set_error_visit([](ryml::csubstr message, const ryml::ErrorDataVisit&, void*) {
        throw std::runtime_error(text(message));
    });
    ryml::set_callbacks(callbacks);

    // the engine's own components. Game scripts are added from outside: engine.scenes().types.add<PlayerScript>("Player")
    types.add<CameraComponent>("Camera");
    types.add<HealthComponent>("Health");
    types.add<MeshComponent>("Mesh");
    types.add<SpinComponent>("Spin");
    types.add<MouseTurn>("MouseTurn");
    types.add<PlayControls>("PlayControls");
    types.add<ViewportCamera>("ViewportCamera");
}

std::shared_ptr<GameObject> SceneFiles::loadObject(const std::string& file, const std::string& user) {
    const std::string path = FileManager::clean(file);
    if (!user.empty()) files.records[user].uses.insert(path);
    if (objects.contains(path)) return objects[path];

    ryml::Tree tree;
    if (!open(path, tree)) return nullptr;
    std::shared_ptr<GameObject> object = readObject(tree.crootref(), path);
    loading.erase(path);

    // each placed object has its own place, so one in the file would only move things twice
    const Transform3D none;
    if (object->transform.matrix() != none.matrix()) {
        complain(path, "position, rotation and scale belong where the object is placed, ignored here");
        object->transform = none;
    }
    if (object->name.empty()) object->name = std::filesystem::path(path).stem().string();
    objects[path] = object;
    return object;
}

std::shared_ptr<Scene> SceneFiles::loadScene(const std::string& file, const std::string& user) {
    const std::string path = FileManager::clean(file);
    if (!user.empty()) files.records[user].uses.insert(path);
    if (scenes.contains(path)) return scenes[path];

    ryml::Tree tree;
    if (!open(path, tree)) return nullptr;
    ryml::ConstNodeRef node = tree.crootref();
    checkNames(node, { "name", "objects", "canvas" }, path);

    auto scene = std::make_shared<Scene>();
    scene->name = std::filesystem::path(path).stem().string();
    readValue(node, "name", scene->name, path);
    for (ryml::ConstNodeRef line : readList(node, "objects", path)) scene->gameObjects.push_back(readObject(line, path));
    for (ryml::ConstNodeRef line : readList(node, "canvas", path))  scene->canvasObjects.push_back(readCanvas(line, path));
    loading.erase(path);

    scenes[path] = scene;
    return scene;
}

const IModel* SceneFiles::loadModel(const std::string& file, const std::string& user) {
    const std::string path = FileManager::clean(file);
    files.records[user].uses.insert(path);
    if (!models.contains(path)) {
        ModelData data = gltf::Load(files, path);
        if (data.valid) models[path] = std::make_unique<GLModel>(data);
        else            models[path] = nullptr;   // remembered too, so it isn't tried again for every object
    }
    return models[path].get();
}

bool SceneFiles::open(const std::string& path, ryml::Tree& tree) {
    if (loading.contains(path)) {
        complain(path, "contains itself, left out the second time");
        return false;
    }
    std::string bytes;
    if (!files.read(path, bytes)) return false;   // it already says why

    try {
        ryml::parse_in_arena(ryml::to_csubstr(path), ryml::to_csubstr(bytes), &tree);
    } catch (const std::exception& error) {
        complain(path, error.what());
        return false;
    }
    loading.insert(path);
    return true;
}

std::unique_ptr<GameObject> SceneFiles::readObject(ryml::ConstNodeRef node, const std::string& path) {
    auto object = std::make_unique<GameObject>();
    readValue(node, "name", object->name, path);
    const std::string where = object->name.empty() ? path : path + ", " + object->name;
    checkNames(node, { "name", "object", "scene", "position", "rotation", "scale", "components", "children" }, where);

    readValue(node, "position", object->transform.position, where);
    readValue(node, "rotation", object->transform.rotation, where);
    readValue(node, "scale",    object->transform.scale, where);

    std::string file;
    readValue(node, "object", file, where);
    if (!file.empty()) object->source = loadObject(file, path);
    if (object->source && object->name.empty()) object->name = object->source->name;

    readShared(node, *object, path, where);
    for (ryml::ConstNodeRef line : readList(node, "children", where)) object->children.push_back(readObject(line, path));
    return object;
}

std::unique_ptr<CanvasObject> SceneFiles::readCanvas(ryml::ConstNodeRef node, const std::string& path) {
    auto object = std::make_unique<CanvasObject>();
    readValue(node, "name", object->name, path);
    const std::string where = object->name.empty() ? path : path + ", " + object->name;
    checkNames(node, { "name", "scene", "position", "size", "rotation", "components", "children" }, where);

    readValue(node, "position", object->transform.position, where);
    readValue(node, "size",     object->transform.size, where);
    readValue(node, "rotation", object->transform.rotation, where);

    readShared(node, *object, path, where);
    for (ryml::ConstNodeRef line : readList(node, "children", where)) object->children.push_back(readCanvas(line, path));
    return object;
}

void SceneFiles::readShared(ryml::ConstNodeRef node, Object& object, const std::string& path, const std::string& where) {
    std::string file;
    readValue(node, "scene", file, where);
    if (!file.empty()) object.scene = loadScene(file, path);

    for (ryml::ConstNodeRef line : readList(node, "components", where)) {
        // "- Spin: { speed: 50 }", or just "- Spin" to keep every default
        ryml::ConstNodeRef values = line;
        std::string type;
        if (line.is_map() && line.num_children() == 1) {
            values = line.first_child();
            type = text(values.key());
        } else if (!convert(line, type)) {
            complain(where, "a component must look like \"- Spin: { speed: 50 }\"");
            continue;
        }
        if (!types.makers.contains(type)) {
            complain(where, "there is no component called \"" + type + "\"");
            continue;
        }

        std::unique_ptr<Component> component = types.makers[type]();
        component->owner = &object;

        FieldReader reader;
        reader.node = values;
        reader.where = where + ", " + type;
        component->fields(reader);
        if (values.is_map()) checkNames(values, reader.names, reader.where);
        else if (values.is_seq() || (values.has_key() && !values.val_is_null()))
            complain(reader.where, "values must look like { speed: 50 }");

        if (auto* mesh = dynamic_cast<MeshComponent*>(component.get()))
            if (!mesh->modelPath.empty()) mesh->model = loadModel(mesh->modelPath, path);

        object.components.push_back(std::move(component));
    }
}
