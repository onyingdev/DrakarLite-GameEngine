// testing draft file. Following learnopenGL tutorial and Main Engine to test features and then decoupled slowly

#include <iostream>
#include <fstream>   // std::ifstream
#include <sstream>   // std::stringstream
#include <string>    // std::string
#include <vector>
#include <stdexcept>
#include <cmath>     // std::sin
#include <filesystem>
#include <algorithm>  // std::find
#include <functional>
#include <map>
#include <set>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
//using namespace std;

//model testing
#include <memory>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "Render/Assets/GLTFLoader.h"
#include "Render/GL/GLmodel.h"
#include "Render/GL/GLShader.h"

//file manager testing
#include "Core/FileManager.h"

//gameobject testing
#include "Core/Scene/World.h"
#include "Components/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"
#include "Components/HealthComponent.h"

//input testing
#include "Core/Services/GLFWKeyboard.h"
#include "Core/Services/GLFWMouse.h"

//scene file testing
#include <ryml.hpp>
#include <ryml_std.hpp>   // std::string for ryml

//script testing
#include "Core/engine.h"
#include "Core/Assets/Scripts/PlayControls.h"
#include "Core/Assets/Scripts/ViewportCamera.h"
#include "scripts/FollowScript.h"
#include "scripts/PlayerScript.h"

//editor testing
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include "Editor/Editor.h"
#include "Editor/Panels/InspectorPanel.h"
#include "Editor/Panels/SceneTreePanel.h"
#include "Editor/Panels/StatsPanel.h"

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}


// a pretend gamepad with no GLFW in it, to test that any device fits. Turns its stick in a circle while plugged in
struct FakePad : IInputDevice {
    bool  plugged = false;
    float angle   = 0.0f;

    void  update() override { angle += 0.02f; }
    bool  connected() const override { return plugged; }
    float value(const std::string& control) const override {
        if (control == "PadLeftX") return std::cos(angle);
        if (control == "PadLeftY") return std::sin(angle);
        return 0.0f;
    }
    // named by position: South is A on Xbox and Cross on PlayStation
    bool has(const std::string& control) const override {
        return control == "PadLeftX" || control == "PadLeftY" || control == "PadSouth";
    }
};


// ---------------- file manager tests

void check(const std::string& what, bool ok) {
    std::cout << (ok ? "  ok      " : "  FAILED  ") << what << "\n";
}

void testFiles() {
    std::cout << "---- file manager\n";
    const std::string cube   = "assets/models/Cube/Cube.gltf";
    const std::string shader = "assets/shaders/basic.fs";
    std::string bytes;

    FileManager files;
    files.addSource("assets", "assets");
    files.scan();
    std::cout << files.records.size() << " files found. In the Cube folder:\n";
    for (const std::string& path : files.list("assets/models/Cube"))
        std::cout << "  " << path << " (" << files.records[path].size << " bytes)\n";

    check("knows files nobody read yet", files.exists(cube) && files.records[cube].reads == 0);
    check("list shows folders", !files.list("assets").empty() && files.list("assets").front() == "assets/models/");

    // the loader asks for the .bin and the textures by itself
    check("loads the Cube", gltf::Load(files, cube).valid);
    std::cout << "Cube.gltf uses:\n";
    for (const std::string& path : files.records[cube].uses) std::cout << "  " << path << "\n";

    check("the .gltf uses 3 files", files.records[cube].uses.size() == 3);
    check("Cube.bin is complete", files.read("assets/models/Cube/Cube.bin", bytes) && bytes.size() == 1800);
    const std::vector<std::string> users = files.usedBy("assets/models/Cube/Cube.bin");
    check("Cube.bin is used by the .gltf", users.size() == 1 && users[0] == cube);

    check("Windows style path finds the same file", files.exists("assets\\models\\911\\..\\Cube\\Cube.gltf"));
    check("list accepts it too", files.list("assets\\models\\Cube\\") == files.list("assets/models/Cube"));
    check("a source folder accepts it too", [] {
        FileManager other;
        other.addSource("models", ".\\assets\\models\\");
        other.scan();
        return other.exists("models/Cube/Cube.gltf");
    }());
    bool onlyForward = true;
    for (const auto& [path, record] : files.records)
        if (path.find('\\') != std::string::npos) onlyForward = false;
    check("no \\ in any record", onlyForward);
    check("wrong capitals are refused, on Windows too", !files.read("assets/models/cube/cube.gltf", bytes));
    check("a missing file stays in the records", files.records["assets/models/cube/cube.gltf"].missing);

    // a second folder with the same name replaces files, like a mod
    const std::filesystem::path mod = std::filesystem::temp_directory_path() / "drakar_test_mod";
    std::filesystem::create_directories(mod / "shaders");
    std::ofstream(mod / "shaders" / "basic.fs") << "from the mod";

    files.addSource("assets", mod.string());
    files.scan();
    check("the mod's file wins", files.read(shader, bytes) && bytes == "from the mod");
    check("the other files stay", files.exists(cube));

    files.sources.pop_back();
    files.scan();
    check("without the mod, ours is back", files.read(shader, bytes) && bytes != "from the mod");

    std::filesystem::remove_all(mod);
    std::cout << "----\n";
}

// only touches its own folder in the system's temporary folder
void testFileChanges() {
    std::cout << "---- file manager: write, move, remove\n";
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "drakar_test_files";
    std::filesystem::remove_all(folder);   // left over from a test that stopped halfway
    std::filesystem::create_directories(folder / "project");
    std::filesystem::create_directories(folder / "mod");
    std::string bytes;

    FileManager files;
    files.addSource("test", (folder / "project").string(), true);
    files.addSource("locked", (folder / "mod").string());
    files.scan();

    const std::string binary("a\r\nb\0c", 6);   // line ends and a zero must come back untouched
    check("write makes the folders too", files.write("test\\notes\\deep\\a.txt", binary));
    check("reads back the same bytes", files.read("test/notes/deep/a.txt", bytes) && bytes == binary);
    check("write replaces", files.write("test/notes/deep/a.txt", "new") && files.read("test/notes/deep/a.txt", bytes) && bytes == "new");
    check("no .tmp left behind", files.list("test/notes/deep").size() == 1);
    check("a read-only source refuses", !files.write("locked/a.txt", "x"));
    check("../ can't leave the folder", !files.write("test/../../outside.txt", "x"));

    // user.txt needs a.txt, then a.txt moves away
    files.write("test/user.txt", "needs a.txt");
    files.read("test/notes/deep/a.txt", bytes, "test/user.txt");
    check("move", files.move("test/notes/deep/a.txt", "test/moved/b.txt"));
    check("the new path works", files.read("test/moved/b.txt", bytes) && bytes == "new");
    check("the old path is gone", !files.exists("test/notes/deep/a.txt"));
    check("still knows who needs the old path", files.usedBy("test/notes/deep/a.txt").size() == 1);
    check("changing only capitals works", files.move("test/moved/b.txt", "test/moved/B.txt")
                                          && files.exists("test/moved/B.txt") && !files.exists("test/moved/b.txt"));
    check("move never replaces a file", !files.move("test/moved/B.txt", "test/user.txt")
                                        && files.read("test/user.txt", bytes) && bytes == "needs a.txt");

    // a mod replaces user.txt: we may look at the mod's file, not change it
    std::ofstream(folder / "mod" / "user.txt") << "from the mod";
    files.addSource("test", (folder / "mod").string());
    files.scan();
    check("the mod's file can't be moved", !files.move("test/user.txt", "test/other.txt"));
    check("the mod's file can't be removed", !files.remove("test/user.txt") && files.read("test/user.txt", bytes) && bytes == "from the mod");
    files.sources.pop_back();
    files.scan();

    check("remove", files.remove("test/user.txt") && !files.exists("test/user.txt"));
    check("removing it twice is refused", !files.remove("test/user.txt"));

    std::filesystem::remove_all(folder);
    std::cout << "----\n";
}


// ---------------- objects and scenes from files

// the names files use for components: "Spin" -> makes a SpinComponent
struct ComponentTypes {
    std::map<std::string, std::function<std::unique_ptr<Component>()>> makers;

    //   types.add<SpinComponent>("Spin");
    template<typename T>
    void add(const std::string& name) {
        makers[name] = [] { return std::make_unique<T>(); };
    }
};

// mistakes in a file never stop the engine: it says what is wrong and goes on without that part
void complain(const std::string& where, const std::string& what) {
    std::cerr << "[Scenes] " << where << ": " << what << "\n";
}

std::string text(ryml::csubstr s) {
    return s.len > 0 ? std::string(s.str, s.len) : "";
}

// ----- one value from the file into ours. False if it isn't that kind of value, and then ours stays as it was

bool convert(ryml::ConstNodeRef node, std::string& out) {
    if (!node.has_val()) return false;
    out = text(node.val());
    return true;
}

bool convert(ryml::ConstNodeRef node, bool& out) {
    std::string word;
    if (!convert(node, word) || (word != "true" && word != "false")) return false;
    out = word == "true";
    return true;
}

bool convert(ryml::ConstNodeRef node, float& out) {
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
bool convert(ryml::ConstNodeRef node, glm::vec<N, float>& out) {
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
void readValue(ryml::ConstNodeRef node, const std::string& name, T& out, const std::string& where) {
    if (!node.is_map()) return;
    ryml::ConstNodeRef value = node.find_child(ryml::to_csubstr(name));
    if (value.invalid() || (value.has_val() && value.val_is_null())) return;
    if (!convert(value, out)) complain(where, "\"" + name + "\" has the wrong kind of value, kept the default");
}

// the lines under "name:", for example under "children:". Empty if it isn't written
std::vector<ryml::ConstNodeRef> readList(ryml::ConstNodeRef node, const std::string& name, const std::string& where) {
    std::vector<ryml::ConstNodeRef> lines;
    if (!node.is_map()) return lines;
    ryml::ConstNodeRef list = node.find_child(ryml::to_csubstr(name));
    if (list.invalid() || (list.has_val() && list.val_is_null())) return lines;
    if (!list.is_seq()) complain(where, "\"" + name + "\" must be a list, each line starting with -");
    else for (ryml::ConstNodeRef line : list.children()) lines.push_back(line);
    return lines;
}

// catches typing mistakes: "postion" would otherwise just do nothing
void checkNames(ryml::ConstNodeRef node, const std::vector<std::string>& known, const std::string& where) {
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

// loads .gobj and .scn files. Asking for the same file twice gives the same one back, so it's shared, never copied
struct SceneFiles {
    FileManager& files;
    ComponentTypes types;
    std::map<std::string, std::shared_ptr<GameObject>> objects;   // everything loaded so far, by path
    std::map<std::string, std::shared_ptr<Scene>> scenes;
    std::map<std::string, std::unique_ptr<IModel>> models;        // clear it before the window closes, they live on the graphics card
    std::set<std::string> loading;                                // files we are in the middle of, to notice one that contains itself

    explicit SceneFiles(FileManager& f) : files(f) {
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
    }

    // null if the file isn't there or can't be read. user = the file that asks for this one, so files.usedBy knows
    //   auto car = scenes.loadObject("assets/objects/car.gobj");
    std::shared_ptr<GameObject> loadObject(const std::string& file, const std::string& user = "") {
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

    //   world.root = scenes.loadScene("assets/scenes/root.scn");
    std::shared_ptr<Scene> loadScene(const std::string& file, const std::string& user = "") {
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

    // one model per file, however many objects show it
    const IModel* loadModel(const std::string& file, const std::string& user) {
        const std::string path = FileManager::clean(file);
        files.records[user].uses.insert(path);
        if (!models.contains(path)) {
            ModelData data = gltf::Load(files, path);
            if (data.valid) models[path] = std::make_unique<GLModel>(data);
            else            models[path] = nullptr;   // remembered too, so it isn't tried again for every object
        }
        return models[path].get();
    }

    // ----- inside, only the functions above need these

    // reads the file into tree and adds it to loading. False if that didn't work
    bool open(const std::string& path, ryml::Tree& tree) {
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

    std::unique_ptr<GameObject> readObject(ryml::ConstNodeRef node, const std::string& path) {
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

    std::unique_ptr<CanvasObject> readCanvas(ryml::ConstNodeRef node, const std::string& path) {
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

    // what both object types have: a nested scene and components
    void readShared(ryml::ConstNodeRef node, Object& object, const std::string& path, const std::string& where) {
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
};

void addComponentTypes(ComponentTypes& types) {
    types.add<CameraComponent>("Camera");
    types.add<HealthComponent>("Health");
    types.add<MeshComponent>("Mesh");
    types.add<SpinComponent>("Spin");
    types.add<PlayControls>("PlayControls");
    types.add<ViewportCamera>("ViewportCamera");
    types.add<FollowScript>("Follow");
    types.add<PlayerScript>("Player");
}

// needs the window, because models go to the graphics card. Its files go in the system's temporary folder
void testSceneFiles() {
    std::cout << "---- objects and scenes\n";
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "drakar_test_scenes";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    FileManager files;
    files.addSource("assets", "assets");
    files.addSource("test", folder.string(), true);
    files.scan();
    SceneFiles scenes(files);
    addComponentTypes(scenes.types);

    files.write("test/car.gobj", R"(
components:
  - Mesh: { model: assets/models/Cube/Cube.gltf }
  - Spin
  - Health: { health: 80 }
children:
  - name: lamp
    position: [0, 1, 2]
)");
    files.write("test/level.scn", R"(
objects:
  - name: carA
    object: test/car.gobj
    position: [-2, 0, 0]
    components:
      - Camera: { fov: 60, main: true }
  - name: carB
    object: test\car.gobj
canvas:
  - name: box
    size: [200, 100]
)");

    auto level = scenes.loadScene("test/level.scn");
    check("the scene loads", level && level->gameObjects.size() == 2 && level->canvasObjects.size() == 1);
    if (!level || level->gameObjects.size() != 2 || level->canvasObjects.size() != 1) return;   // nothing left to look at

    GameObject& carA = *level->gameObjects[0];
    GameObject& carB = *level->gameObjects[1];
    check("name and position", carA.name == "carA" && carA.transform.position == glm::vec3(-2.0f, 0.0f, 0.0f));
    check("not written = the default", carB.transform.scale == glm::vec3(1.0f) && level->name == "level");
    check("canvas size", level->canvasObjects[0]->transform.size == glm::vec2(200.0f, 100.0f));
    check("both cars share one car.gobj", carA.source && carA.source == carB.source);
    check("loading it again gives the same one", scenes.loadObject("test/car.gobj") == carA.source);
    check("the scene is known to use car.gobj", files.usedBy("test/car.gobj") == std::vector<std::string>{ "test/level.scn" });

    if (carA.source) {
        auto* health = carA.source->getComponent<HealthComponent>();
        auto* mesh   = carA.source->getComponent<MeshComponent>();
        check("the car has its components", health && health->health == 80.0f && mesh && mesh->model);

        // what play does
        auto live = level->makeLive();
        GameObject* liveA = live->find("carA");
        GameObject* liveB = live->find("carB");
        auto* healthA = liveA->getComponent<HealthComponent>();
        auto* healthB = liveB->getComponent<HealthComponent>();
        check("playing: file parts and extras on one object", healthA && liveA->getComponent<CameraComponent>());
        check("the extra is only on carA", !liveB->getComponent<CameraComponent>());
        check("the lamp belongs to carA", liveA->children.size() == 1 && liveA->children[0]->parent == liveA);
        if (healthA && healthB && health) {
            healthA->health = 5.0f;
            check("damage to carA stays on carA", healthB->health == 80.0f && health->health == 80.0f);
        }
    }

    std::cout << "[Scenes] and [Files] messages from here on are meant to be there:\n";
    files.write("test/broken.scn", "objects: [ { name: carA }");
    check("a broken file gives nothing, no crash", !scenes.loadScene("test/broken.scn"));
    check("a missing file too", !scenes.loadObject("test/nothing.gobj"));

    files.write("test/typos.gobj", R"(
postion: [1, 2, 3]
components:
  - Spinn: { speed: 5 }
  - Spin: { speed: fast }
  - Health: { heatlh: 5 }
)");
    auto typos = scenes.loadObject("test/typos.gobj");
    check("typing mistakes are skipped", typos && typos->components.size() == 2
                                         && typos->getComponent<SpinComponent>()->speed == 50.0f);

    files.write("test/loop.gobj", "children:\n  - name: again\n    object: test/loop.gobj\n");
    auto loop = scenes.loadObject("test/loop.gobj");
    check("a file inside itself stops", loop && loop->children.size() == 1 && !loop->children[0]->source);

    std::filesystem::remove_all(folder);
    std::cout << "----\n";
}


float vertices[] = {
        0.5f,  0.5f, 0.0f,  // top right
        0.5f, -0.5f, 0.0f,  // bottom right
    -0.5f, -0.5f, 0.0f,  // bottom left
    -0.5f,  0.5f, 0.0f   // top left 
};
unsigned int indices[] = {  // note that we start from 0!
    0, 1, 3,  // first Triangle
    1, 2, 3   // second Triangle
};

//pass path, kinds (in order) and shaders holder as parameters
unsigned int buildProgram(const std::vector<std::string>& paths,
                          const std::vector<GLenum>& kinds)
{
    std::vector<unsigned int> shaders;   // local now, the caller never needs the parts

    // compile each shader
    for (size_t i = 0; i < paths.size(); i++) {
        std::ifstream file(paths[i]);
        if (!file.is_open()) {
            std::cout << "Cannot open " << paths[i] << "\n";
            exit(1); // for now
        }
        std::stringstream text;
        text << file.rdbuf();
        std::string code = text.str();
        const char* src = code.c_str();

        unsigned int shader = glCreateShader(kinds[i]);
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        int ok; char log[512];
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            glGetShaderInfoLog(shader, 512, nullptr, log);
            std::cout << paths[i] << ":\n" << log;
            exit(1);
        }
        shaders.push_back(shader);
    }

    // link them into one program
    unsigned int program = glCreateProgram();
    for (unsigned int s : shaders) glAttachShader(program, s);
    glLinkProgram(program);

    int ok; char log[512];
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(program, 512, nullptr, log);
        std::cout << "Link failed:\n" << log;
        exit(1);
    }

    // the parts live inside the program now
    for (unsigned int s : shaders) glDeleteShader(s);

    return program;
}

int main() {
    testFiles();
    testFileChanges();

    // --------------- init

    if (!glfwInit()) {
        std::cout << "Failed to initialize GLFW" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4); //working with OpenGL 4.6 decouple this
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    //glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); //MAC OS, out of scope
    //
    GLFWwindow* window = glfwCreateWindow(800, 600, "DrakarLite", NULL, NULL);
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(0);   // no vsync, so the Stats panel shows the real speed


    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    glViewport(0, 0, 800, 600);
    glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);


    //testing model loader

    glEnable(GL_DEPTH_TEST);

    // scripts reach the managers and the world through the engine. init() isn't called, so it opens no window
    Engine engine;
    FileManager& files = engine.files();
    files.addSource("assets", "assets", true);
    files.scan();

    testSceneFiles();   // has its own FileManager


// -------------------- shaders

    // std::vector<std::string> paths = { "assets/shaders/basic.vs", "assets/shaders/basic.fs" };
    // std::vector<GLenum> kinds      = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER }; //add more if using more types

    // unsigned int shaderProgram = buildProgram(paths, kinds);

    auto shader = std::make_unique<GLShader>(files, "assets/shaders/basic.vs", "assets/shaders/basic.fs");

// ----------------- set up vertex and buffers data


    // unsigned int VBO, VAO, EBO;
    // glGenVertexArrays(1, &VAO);
    // glGenBuffers(1, &VBO);
    // glGenBuffers(1, &EBO);
    // // bind the Vertex Array Object first, then bind and set vertex buffer(s), and then configure vertex attributes(s).
    // glBindVertexArray(VAO);

    // glBindBuffer(GL_ARRAY_BUFFER, VBO);
    // glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    // glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    // glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    // glEnableVertexAttribArray(0);

    // // note that this is allowed, the call to glVertexAttribPointer registered VBO as the vertex attribute's bound vertex buffer object so afterwards we can safely unbind
    // glBindBuffer(GL_ARRAY_BUFFER, 0); 

    // // remember: do NOT unbind the EBO while a VAO is active as the bound element buffer object IS stored in the VAO; keep the EBO bound.
    // //glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    // // You can unbind the VAO afterwards so other VAO calls won't accidentally modify this VAO, but this rarely happens. Modifying other
    // // VAOs requires a call to glBindVertexArray anyways so we generally don't unbind VAOs (nor VBOs) when it's not directly necessary.
    // glBindVertexArray(0); 



    World& world = engine.world();
    InputManager& input = engine.input();

    // ---------------- scene test: everything comes from files now
    SceneFiles scenes(files);
    addComponentTypes(scenes.types);

    world.root = scenes.loadScene("assets/scenes/root.scn");
    auto tools = scenes.loadScene("assets/scenes/tools.scn");
    if (!world.root || !tools || !findCamera(*tools).camera) {
        std::cerr << "root.scn and tools.scn must load, and tools.scn needs a camera\n";
        scenes.models.clear();
        shader.reset();
        glfwTerminate();
        return -1;
    }
    world.tools = tools->makeLive();   // engine scripts always run, so they need their own copy right away
    world.tools->start();

    // ---------------- input test
    input.devices.push_back(std::make_unique<GLFWKeyboard>(window));

    // GLFWWindow passes the wheel on in the engine. There is no GLFWWindow here, so do it by hand
    auto mouse = std::make_unique<GLFWMouse>(window);
    glfwSetWindowUserPointer(window, mouse.get());
    glfwSetScrollCallback(window, [](GLFWwindow* w, double, double y) {
        static_cast<GLFWMouse*>(glfwGetWindowUserPointer(w))->wheel += (float)y;
    });
    input.devices.push_back(std::move(mouse));

    auto fakePad = std::make_unique<FakePad>();
    FakePad* pad = fakePad.get();   // only to plug it in and out below
    input.devices.push_back(std::move(fakePad));

    input.alwaysOn = { "System", "Viewport" };   // the other groups answer only while open and on top
    input.bind("System", "Quit",      { { "Escape" } });
    input.bind("System", "Play",      { { "P" } });
    input.bind("System", "Pause",     { { "O" } });
    input.bind("System", "PlugPad",   { { "F1" } });

    // same keys as Gameplay, but only ViewportCamera asks for these, and it only runs while stopped
    input.bind("Viewport", "Look",    { { "MouseRight", "MouseX" }, { 1.0f, 0.0f } });   // drag
    input.bind("Viewport", "Look",    { { "MouseRight", "MouseY" }, { 0.0f, 1.0f } });
    input.bind("Viewport", "Fly",     { { "W" }, {  0.0f,  1.0f } });
    input.bind("Viewport", "Fly",     { { "S" }, {  0.0f, -1.0f } });
    input.bind("Viewport", "Fly",     { { "A" }, { -1.0f,  0.0f } });
    input.bind("Viewport", "Fly",     { { "D" }, {  1.0f,  0.0f } });
    input.bind("Viewport", "FlyFast", { { "LeftShift" } });

    input.bind("Gameplay", "Move",    { { "W" }, {  0.0f,  1.0f } });
    input.bind("Gameplay", "Move",    { { "S" }, {  0.0f, -1.0f } });
    input.bind("Gameplay", "Move",    { { "A" }, { -1.0f,  0.0f } });
    input.bind("Gameplay", "Move",    { { "D" }, {  1.0f,  0.0f } });
    input.bind("Gameplay", "Move",    { { "PadLeftX" }, { 1.0f, 0.0f } });
    input.bind("Gameplay", "Move",    { { "PadLeftY" }, { 0.0f, 1.0f } });
    input.bind("Gameplay", "Sprint",  { { "LeftShift" } });
    input.bind("Gameplay", "Jump",    { { "Space" } });
    input.bind("Gameplay", "Jump",    { { "PadSouth" } });
    input.bind("Gameplay", "Grow",    { { "MouseWheel" } });
    input.bind("Gameplay", "Reset",   { { "LeftCtrl", "R" } });

    std::cout << "P = play / stop, O = pause, ESC = quit. While playing, the right cube:\n"
              << "WASD = move, SHIFT = faster, SPACE = jump, wheel = size,\n"
              << "CTRL+R = back to the start, F1 = plug the pretend gamepad in / out\n"
              << "The left cube follows the right one and jumps along\n"
              << "While stopped: WASD = fly, SHIFT = faster, right mouse drag = look around\n";

    // ---------------- editor test
    // after our own scroll callback: ImGui passes the wheel on to the callback that was there before
    // in the engine GLFWWindow has the glfw lines and OpenGLRenderer the opengl3 lines
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 460");

    Editor& editor = engine.editor();
    editor.addPanel<StatsPanel>();
    editor.addPanel<SceneTreePanel>();
    editor.addPanel<InspectorPanel>();

    float lastTime  = (float)glfwGetTime();

    while(!glfwWindowShouldClose(window))
    {
        // the bottom layer follows the game, same as in Engine::frame
        if (world.live) input.open("Gameplay");
        else            input.close("Gameplay");

        input.update(glfwGetTime());
        if (input.pressed("Quit")) glfwSetWindowShouldClose(window, true);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        shader->use();

        float time = (float)glfwGetTime();
        float dt   = time - lastTime;
        lastTime   = time;

        if (input.pressed("PlugPad")) {
            pad->plugged = !pad->plugged;
            std::cout << "pretend gamepad " << (pad->plugged ? "plugged in" : "unplugged") << "\n";
        }

        world.update(dt);   // the scripts do the rest

        // on play, damage carA only: carB and the file must stay at 100
        // the names can be changed in the inspector and the files, so they may not be found
        GameObject* liveA = world.live ? world.live->find("carA") : nullptr;
        GameObject* liveB = world.live ? world.live->find("carB") : nullptr;
        auto car = scenes.loadObject("assets/objects/car.gobj");   // already loaded, so this only looks it up
        if (input.pressed("Play") && liveA && liveB && car) {
            auto* healthA = liveA->getComponent<HealthComponent>();
            auto* healthB = liveB->getComponent<HealthComponent>();
            auto* recipe  = car->getComponent<HealthComponent>();
            if (healthA && healthB && recipe) {
                healthA->health -= 25.0f;
                std::cout << "carA " << healthA->health << ", carB " << healthB->health
                          << ", car.gobj " << recipe->health << "\n";
            }
        }

        Scene& scene = world.active();

        // playing: the game's camera. Stopped: the editor's
        FoundCamera eye = findCamera(world.live ? *world.live : *world.tools);
        if (!eye.camera) eye = findCamera(*world.tools);   // the game's scene has none
        shader->setMat4("projection", eye.camera->projection(800.0f / 600.0f));
        shader->setMat4("view", eye.camera->view(eye.world));
        shader->setInt("texture_diffuse", 0);

        for (const auto& object : scene.gameObjects)
            object->draw(glm::mat4(1.0f), *shader);

        // canvas goes last, on top of the world. Each box is a small window with its own camera
        // for now only the 3D objects of top-level boxes: 2D objects need a 2D shader
        int windowWidth, windowHeight;
        glfwGetFramebufferSize(window, &windowWidth, &windowHeight);

        for (const auto& object : scene.canvasObjects) {
            int w = (int)object->transform.size.x;
            int h = (int)object->transform.size.y;
            int x = (int)(object->transform.position.x * windowWidth);
            int y = windowHeight - (int)(object->transform.position.y * windowHeight) - h;   // OpenGL counts y from the bottom

            // clear only this box, so the world can't cover it
            //this clears a section of the screen
            //glViewport(x, y, w, h);
            // glScissor(x, y, w, h);
            // glEnable(GL_SCISSOR_TEST);
            // glClearColor(0.1f, 0.1f, 0.1f, 1.0f); 
            // glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            // glDisable(GL_SCISSOR_TEST);

            // clear only this box's depth, so the world can't cover it
            glViewport(x, y, w, h);
            glScissor(x, y, w, h);
            glEnable(GL_SCISSOR_TEST);
            glClear(GL_DEPTH_BUFFER_BIT);
            glDisable(GL_SCISSOR_TEST);

            shader->setMat4("projection", glm::perspective(glm::radians(45.0f), (float)w / h, 0.1f, 100.0f));
            shader->setMat4("view", glm::lookAt(glm::vec3(0.0f, 1.0f, 5.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f)));

            for (const auto& component : object->components)
                component->draw(glm::mat4(1.0f), *shader);

            if (object->scene) {
                for (const auto& child : object->scene->gameObjects)
                    child->draw(glm::mat4(1.0f), *shader);
            }
        }

        // back to the full window for the next frame
        glViewport(0, 0, windowWidth, windowHeight);
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);

        // the editor goes over everything
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        editor.draw();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // panels dragged out of the main window
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        glfwMakeContextCurrent(window);   // the detached windows took it

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    //glDeleteVertexArrays(1, &VAO);
    //glDeleteBuffers(1, &VBO);
   // glDeleteBuffers(1, &EBO);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    scenes.models.clear(); //cleaning model data
    shader.reset();

    glfwTerminate();
    return 0;
}
