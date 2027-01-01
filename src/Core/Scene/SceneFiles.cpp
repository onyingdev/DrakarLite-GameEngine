#include "Core/Scene/SceneFiles.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <vector>
#include <ryml.hpp>
#include <ryml_std.hpp>   // std::string for ryml

#include "Render/Assets/GLTFLoader.h"
#include "Render/GL/GLmodel.h"
#include "Components/MeshComponent.h"
#include "Core/Scene/ComponentTypes.h"
#include "Core/Yaml.h"

// ----------------- reading values, only used in this file

// files where a part was left out. Saving one would delete that part from the file for good, so save refuses
static std::set<std::string> filesWithMistakes;

// mistakes in a file never stop the engine: it says what is wrong and goes on without that part
// where = the file, then maybe ", " and the object
static void complain(const std::string& where, const std::string& what) {
    filesWithMistakes.insert(where.substr(0, where.find(", ")));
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

static bool convert(ryml::ConstNodeRef node, int& out) {
    float number;
    if (!convert(node, number)) return false;
    out = (int)number;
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
    void add(const std::string& name, int& value) override         { names.push_back(name); readValue(node, name, value, where); }
    void add(const std::string& name, bool& value) override        { names.push_back(name); readValue(node, name, value, where); }
    void add(const std::string& name, std::string& value) override { names.push_back(name); readValue(node, name, value, where); }
    void add(const std::string& name, glm::vec2& value) override   { names.push_back(name); readValue(node, name, value, where); }
    void add(const std::string& name, glm::vec3& value) override   { names.push_back(name); readValue(node, name, value, where); }
};

// ----------------- writing values, only used in this file

// a file or a part of one, line by line without the spaces in front. The list it goes in adds those
using Lines = std::vector<std::string>;

// the shortest text that reads back as exactly the same number
static std::string asText(float value) {
    char buffer[128];
    const auto end = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed).ptr;
    return std::string(buffer, end);
}

static std::string asText(int value)  { return std::to_string(value); }
static std::string asText(bool value) { return value ? "true" : "false"; }

// in quotes when YAML could read it as something else, like "a: b" or "#1"
static std::string asText(const std::string& value) {
    bool plain = !value.empty() && std::isalnum((unsigned char)value.front()) && value.back() != ' '
              && value != "null" && value != "Null" && value != "NULL";
    for (char c : value)
        if (!std::isalnum((unsigned char)c) && std::string("_./- ").find(c) == std::string::npos) plain = false;
    if (plain) return value;

    std::string quoted = "\"";
    for (char c : value) {
        if (c == '"' || c == '\\') quoted += '\\';
        quoted += c;
    }
    return quoted + "\"";
}

template<int N>
static std::string asText(const glm::vec<N, float>& value) {
    std::string list = "[";
    for (int i = 0; i < N; i++) list += (i > 0 ? ", " : "") + asText(value[i]);
    return list + "]";
}

// collects a component's values as text
struct FieldWriter : Fields {
    std::vector<std::string> names;
    std::vector<std::string> values;

    void add(const std::string& name, float& value) override       { names.push_back(name); values.push_back(asText(value)); }
    void add(const std::string& name, int& value) override         { names.push_back(name); values.push_back(asText(value)); }
    void add(const std::string& name, bool& value) override        { names.push_back(name); values.push_back(asText(value)); }
    void add(const std::string& name, std::string& value) override { names.push_back(name); values.push_back(asText(value)); }
    void add(const std::string& name, glm::vec2& value) override   { names.push_back(name); values.push_back(asText(value)); }
    void add(const std::string& name, glm::vec3& value) override   { names.push_back(name); values.push_back(asText(value)); }
};

// "Spin: { speed: 80 }", or just "Spin" when every value is the default
static std::string writeComponent(Component& component) {
    FieldWriter now, standard;
    component.fields(now);
    allComponents().makers[component.typeName]()->fields(standard);

    std::string changed;
    for (size_t i = 0; i < now.values.size(); i++) {
        // looks it up by name: a Collider lists other values for a sphere than for its default box
        const auto same = std::find(standard.names.begin(), standard.names.end(), now.names[i]);
        if (same != standard.names.end() && now.values[i] == standard.values[same - standard.names.begin()]) continue;
        changed += (changed.empty() ? "" : ", ") + now.names[i] + ": " + now.values[i];
    }
    if (changed.empty()) return component.typeName;
    return component.typeName + ": { " + changed + " }";
}

// adds "name:" with the items under it, each starting with -. spaced = with empty lines between them
static void addList(Lines& out, const std::string& name, const std::vector<Lines>& items, bool spaced = false) {
    if (items.empty()) return;
    if (spaced) out.push_back("");
    out.push_back(name + ":");
    for (size_t i = 0; i < items.size(); i++) {
        if (spaced && i > 0) out.push_back("");
        for (size_t line = 0; line < items[i].size(); line++)
            out.push_back((line == 0 ? "  - " : "    ") + items[i][line]);
    }
}

// the file something was loaded from. Empty if it was made in code
template<typename T>
static std::string pathOf(const std::map<std::string, std::shared_ptr<T>>& loaded, const std::shared_ptr<T>& wanted) {
    for (const auto& [path, one] : loaded)
        if (one == wanted) return path;
    std::cerr << "[Scenes] \"" << wanted->name << "\" doesn't come from a file, so it can't be saved\n";
    return "";
}

// what every object type has, the other half of readShared
static void writeShared(Lines& out, const Object& object, const SceneFiles& loaded) {
    if (object.scene) {
        const std::string path = pathOf(loaded.scenes, object.scene);
        if (!path.empty()) out.push_back("scene: " + asText(path));
    }

    std::vector<Lines> components;
    for (const auto& component : object.components) {
        if (allComponents().makers.contains(component->typeName)) components.push_back({ writeComponent(*component) });
        else std::cerr << "[Scenes] " << object.name << ": a component without REGISTER_COMPONENT can't be saved\n";
    }
    addList(out, "components", components);
}

static void writePlace(Lines& out, const Transform3D& place) {
    const Transform3D none;
    if (place.position != none.position) out.push_back("position: " + asText(place.position));
    if (place.rotation != none.rotation) out.push_back("rotation: " + asText(place.rotation));
    if (place.scale    != none.scale)    out.push_back("scale: "    + asText(place.scale));
}

static Lines writeObject(const GameObject& object, const SceneFiles& loaded) {
    Lines out = { "name: " + asText(object.name) };
    if (object.source) {
        const std::string path = pathOf(loaded.objects, object.source);
        if (!path.empty()) out.push_back("object: " + asText(path));
    }
    writePlace(out, object.transform);
    writeShared(out, object, loaded);

    std::vector<Lines> children;
    for (const auto& child : object.children) children.push_back(writeObject(*child, loaded));
    addList(out, "children", children);
    return out;
}

static Lines writeCanvas(const CanvasObject& object, const SceneFiles& loaded) {
    const Transform2D none;
    Lines out = { "name: " + asText(object.name) };
    if (object.transform.position != none.position) out.push_back("position: " + asText(object.transform.position));
    if (object.transform.size     != none.size)     out.push_back("size: "     + asText(object.transform.size));
    if (object.transform.rotation != none.rotation) out.push_back("rotation: " + asText(object.transform.rotation));
    writeShared(out, object, loaded);

    std::vector<Lines> children;
    for (const auto& child : object.children) children.push_back(writeCanvas(*child, loaded));
    addList(out, "children", children);
    return out;
}

static Lines writeEntities(const EntityObjects& object, const SceneFiles& loaded) {
    Lines out = { "name: " + asText(object.name) };
    writePlace(out, object.transform);
    if (object.reserve != 0) out.push_back("reserve: " + asText(object.reserve));
    writeShared(out, object, loaded);
    return out;
}

static Lines writeScene(const Scene& scene, const SceneFiles& loaded) {
    std::vector<Lines> objects, canvas, entities;
    for (const auto& object : scene.gameObjects)   objects.push_back(writeObject(*object, loaded));
    for (const auto& object : scene.canvasObjects) canvas.push_back(writeCanvas(*object, loaded));
    for (const auto& object : scene.entityObjects) entities.push_back(writeEntities(*object, loaded));

    Lines out = { "name: " + asText(scene.name) };
    addList(out, "objects", objects, true);
    addList(out, "canvas", canvas, true);
    addList(out, "entities", entities, true);
    return out;
}

static std::string join(const Lines& lines) {
    std::string all;
    for (const std::string& line : lines) all += line + "\n";
    return all;
}

// ----------------- SceneFiles

SceneFiles::SceneFiles(FileManager& f) : files(f) {}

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
    remember(path, join(writeObject(*object, *this)));
    return object;
}

std::shared_ptr<Scene> SceneFiles::loadScene(const std::string& file, const std::string& user) {
    const std::string path = FileManager::clean(file);
    if (!user.empty()) files.records[user].uses.insert(path);
    if (scenes.contains(path)) return scenes[path];

    ryml::Tree tree;
    if (!open(path, tree)) return nullptr;
    ryml::ConstNodeRef node = tree.crootref();
    checkNames(node, { "name", "objects", "canvas", "entities" }, path);

    auto scene = std::make_shared<Scene>();
    scene->name = std::filesystem::path(path).stem().string();
    readValue(node, "name", scene->name, path);
    for (ryml::ConstNodeRef line : readList(node, "objects", path)) scene->gameObjects.push_back(readObject(line, path));
    for (ryml::ConstNodeRef line : readList(node, "canvas", path))  scene->canvasObjects.push_back(readCanvas(line, path));
    for (ryml::ConstNodeRef line : readList(node, "entities", path)) scene->entityObjects.push_back(readEntities(line, path));
    loading.erase(path);

    scenes[path] = scene;
    remember(path, join(writeScene(*scene, *this)));
    return scene;
}

bool SceneFiles::save() {
    bool good = true;
    for (const auto& [path, object] : objects)
        if (object && !saveFile(path, join(writeObject(*object, *this)))) good = false;
    for (const auto& [path, scene] : scenes)
        if (scene && !saveFile(path, join(writeScene(*scene, *this)))) good = false;
    return good;
}

void SceneFiles::remember(const std::string& path, const std::string& written) {
    SavedFile& file = saved[path];
    files.read(path, file.disk);
    file.written = written;
}

bool SceneFiles::saveFile(const std::string& path, const std::string& written) {
    SavedFile& before = saved[path];
    if (written == before.written) return true;   // nothing changed

    std::string disk;
    if (files.read(path, disk) && disk != before.disk) {
        std::cerr << "[Scenes] " << path << ": not saved, the file was changed outside the engine. Saving would undo that\n";
        return false;
    }
    if (filesWithMistakes.contains(path)) {
        std::cerr << "[Scenes] " << path << ": not saved, a part of it couldn't be read and would be lost. Fix the messages from loading first\n";
        return false;
    }
    if (!files.canChange(path)) {
        std::cerr << "[Scenes] " << path << ": not saved, it's read-only or it's gone\n";
        return false;
    }

    // the comments at the top of the file stay
    size_t end = 0;
    while (end < disk.size() && (disk[end] == '#' || disk[end] == '\r' || disk[end] == '\n')) {
        const size_t next = disk.find('\n', end);
        end = next == std::string::npos ? disk.size() : next + 1;
    }
    std::string text = disk.substr(0, end);

    // the same line endings as before, so git doesn't see every line as changed
    const bool windowsLines = disk.find("\r\n") != std::string::npos;
    for (char c : written) {
        if (c == '\n' && windowsLines) text += '\r';
        text += c;
    }

    if (!files.write(path, text)) return false;   // it already says why
    before = { text, written };
    std::cout << "[Scenes] saved " << path << "\n";
    return true;
}

const IModel* SceneFiles::loadModel(const std::string& file, const std::string& user) {
    const std::string path = FileManager::clean(file);
    if (!user.empty()) files.records[user].uses.insert(path);
    if (!models.contains(path)) {
        ModelData data = gltf::Load(files, path);
        if (data.valid) models[path] = std::make_unique<GLModel>(data, textureFilter, faceCulling);
        else            models[path] = nullptr;   // remembered too, so it isn't tried again for every object
    }
    return models[path].get();
}

bool SceneFiles::open(const std::string& path, ryml::Tree& tree) {
    if (loading.contains(path)) {
        complain(path, "contains itself, left out the second time");
        return false;
    }
    if (!loadYaml(files, path, tree)) return false;   // it already says why
    filesWithMistakes.erase(path);   // a fresh start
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
    if (!file.empty() && !object->source) complain(where, "left out \"" + file + "\"");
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

std::unique_ptr<EntityObjects> SceneFiles::readEntities(ryml::ConstNodeRef node, const std::string& path) {
    auto object = std::make_unique<EntityObjects>();
    readValue(node, "name", object->name, path);
    const std::string where = object->name.empty() ? path : path + ", " + object->name;
    checkNames(node, { "name", "position", "rotation", "scale", "reserve", "components" }, where);

    readValue(node, "position", object->transform.position, where);
    readValue(node, "rotation", object->transform.rotation, where);
    readValue(node, "scale",    object->transform.scale, where);
    readValue(node, "reserve",  object->reserve, where);

    readShared(node, *object, path, where);
    return object;
}

void SceneFiles::readShared(ryml::ConstNodeRef node, Object& object, const std::string& path, const std::string& where) {
    std::string file;
    if (!object.asEntityObjects()) readValue(node, "scene", file, where);   // those can't hold one
    if (!file.empty()) object.scene = loadScene(file, path);
    if (!file.empty() && !object.scene) complain(where, "left out \"" + file + "\"");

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
        if (!allComponents().makers.contains(type)) {
            complain(where, "there is no component called \"" + type + "\"");
            continue;
        }

        std::unique_ptr<Component> component = allComponents().makers[type]();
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
