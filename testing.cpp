// where new features are tried out before they move into the engine

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <omp.h>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <ryml.hpp>
#include <ryml_std.hpp>   // std::string for ryml

#include "Components/CameraComponent.h"
#include "Components/ColliderComponent.h"
#include "Components/HealthComponent.h"
#include "Components/HurtBoxComponent.h"
#include "Components/MeshComponent.h"
#include "Components/RaycastComponent.h"
#include "Components/SpinComponent.h"
#include "Core/engine.h"
#include "Core/Collision.h"
#include "Core/FileManager.h"
#include "Core/Scene/ComponentTypes.h"
#include "Core/Scene/EntityObjects.h"
#include "Core/Scene/SceneFiles.h"
#include "Core/Scene/World.h"
#include "Core/Services/GLFWKeyboard.h"
#include "Core/Services/GLFWMouse.h"
#include "Core/Yaml.h"
#include "Editor/Editor.h"
#include "Editor/Panels/InspectorPanel.h"
#include "Editor/Panels/SceneTreePanel.h"
#include "Editor/Panels/StatsPanel.h"
#include "Render/Assets/GLTFLoader.h"
#include "Render/GL/GLShader.h"
#include "scripts/CubeSpawner.h"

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

void check(const std::string& what, bool ok) {
    std::cout << (ok ? "  ok      " : "  FAILED  ") << what << "\n";
}

// ---------------- file manager tests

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
    FileManager modFiles;   // the mod's maker, who may write in it
    modFiles.addSource("mod", mod.string(), true);
    modFiles.write("mod/shaders/basic.fs", "from the mod");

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
    FileManager modFiles;   // the mod's maker, who may write in it
    modFiles.addSource("mod", (folder / "mod").string(), true);
    modFiles.write("mod/user.txt", "from the mod");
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

// ---------------- YAML files

void testYaml() {
    std::cout << "---- yaml\n";
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "drakar_test_yaml";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    FileManager files;
    files.addSource("test", folder.string(), true);
    files.write("test/good.yaml", "Gameplay:\n  Jump: Space\n");
    files.write("test/broken.yaml", "Gameplay: [ Jump");

    ryml::Tree tree;
    check("a good file loads", loadYaml(files, "test/good.yaml", tree)
                               && tree.crootref().has_child("Gameplay")
                               && tree.crootref()["Gameplay"].has_child("Jump")
                               && tree.crootref()["Gameplay"]["Jump"].val() == "Space");
    check("reading it is recorded", files.records["test/good.yaml"].reads == 1);

    std::cout << "the next two messages are meant to be there:\n";
    check("a broken file is refused, no crash", !loadYaml(files, "test/broken.yaml", tree));
    check("a missing file too", !loadYaml(files, "test/nothing.yaml", tree));

    std::cout << "folder: " << folder.string() << "\n";
    //std::cin.ignore();
    std::filesystem::remove_all(folder);
    std::cout << "----\n";
}

// ---------------- input files

void testInputFiles() {
    std::cout << "---- input files\n";
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "drakar_test_input";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    FileManager files;
    files.addSource("test", folder.string(), true);
    files.write("test/input.yaml", R"(
alwaysOn: [System]
actions:
  System:
    Jump: [PadSouth, PadLeftX]
    Both: PadLeftX+PadLeftY
    Empty:
)");

    InputManager input;
    input.devices.push_back(std::make_unique<FakePad>());

    std::cout << "the next two messages are meant to be there:\n";
    check("the file loads", input.load(files, "test/input.yaml"));
    check("a missing file is refused", !input.load(files, "test/nothing.yaml"));

    check("alwaysOn is read", input.alwaysOn.contains("System"));
    check("[a, b] = any of them", input.actions["Jump"].bindings.size() == 2);
    check("a+b = both together", input.actions["Both"].bindings.size() == 1
                                 && input.actions["Both"].bindings[0].controls.size() == 2);
    check("an action without a key is skipped", !input.actions.contains("Empty"));

    std::filesystem::remove_all(folder);
    std::cout << "----\n";
}

// ---------------- settings, and changing to another scene

// opens another scene from inside the one being played, like a door to the next level
struct SceneOpener : Component {
    World* world = nullptr;
    std::shared_ptr<Scene> to;
    void update(float) override { world->open(to); }
};

void testOpenScene() {
    std::cout << "---- settings and opening scenes\n";
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "drakar_test_settings";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    FileManager files;
    files.addSource("test", folder.string(), true);
    EngineSettings written;
    written.scene = "assets/scenes/other.scn";
    written.window.width = 1000;
    written.save(files, "test/settings.yaml");
    EngineSettings read;
    check("settings come back", read.load(files, "test/settings.yaml") && read.scene == written.scene && read.window.width == 1000);
    files.write("test/old.yaml", "window:\n  width: 900\n");
    EngineSettings old;
    check("a file without a scene starts root.scn", old.load(files, "test/old.yaml") && old.scene == "assets/scenes/root.scn" && old.window.width == 900);
    std::filesystem::remove_all(folder);

    World world;
    auto first  = std::make_shared<Scene>();
    auto second = std::make_shared<Scene>();
    second->name = "second";
    world.root = first;

    world.open(second);
    check("open waits for the next update", world.root == first);
    world.open(nullptr);   // a scene that couldn't be loaded
    world.update(0.0f);
    check("then it's there, still stopped", world.root == second && !world.live);

    first->gameObjects.push_back(std::make_unique<GameObject>());
    auto* opener = first->gameObjects[0]->addComponent<SceneOpener>();
    opener->world = &world;
    opener->to    = second;
    world.root = first;
    world.play();
    world.update(0.0f);
    check("a script can finish its frame first", world.live && world.live->gameObjects.size() == 1);
    world.update(0.0f);
    check("while playing, the new one plays", world.root == second && world.live && world.live->name == "second");
    std::cout << "----\n";
}

// ---------------- objects and scenes from files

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

    std::cout << "components that registered themselves:";
    for (const auto& [name, make] : allComponents().makers) std::cout << " " << name;
    std::cout << "\n";
    check("the engine's components are in the list", allComponents().makers.contains("Spin") && allComponents().makers.contains("ViewportCamera"));
    check("the game's scripts too", allComponents().makers.contains("Player") && allComponents().makers.contains("Follow"));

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

    files.write("test/cubes.scn", R"(
entities:
  - name: cubes
    position: [0, 0, -5]
    reserve: 20
    components:
      - Mesh: { model: assets/models/Cube/Cube.gltf }
      - CubeSpawner: { count: 10 }
)");
    auto cubes = scenes.loadScene("test/cubes.scn");
    check("entities load from a scene", cubes && cubes->entityObjects.size() == 1
                                        && cubes->entityObjects[0]->reserve == 20
                                        && cubes->entityObjects[0]->transform.position.z == -5.0f
                                        && cubes->entityObjects[0]->components.size() == 2);
    if (cubes) {
        auto liveCubes = cubes->makeLive();
        liveCubes->start();
        check("playing fills them", liveCubes->entityObjects.size() == 1 && liveCubes->entityObjects[0]->entities.count() == 10);
    }

    // saving, and loading it again as if the engine was restarted
    files.write("test/save.scn", "# stays\nobjects:\n  - name: car\n    object: test/car.gobj\n    components:\n      - Spin\n      - Health: { health: 80 }\n");
    auto before = scenes.loadScene("test/save.scn");
    std::string text;
    check("nothing changed = nothing written", scenes.save() && files.read("test/save.scn", text) && text.find("- Spin\n") != std::string::npos);
    if (before && before->gameObjects.size() == 1) {
        GameObject& car = *before->gameObjects[0];
        car.name = "it's \"new\": #1";
        car.transform.position = glm::vec3(0.1f, -2.0f, 1000000.0f);
        car.getComponent<SpinComponent>()->speed = 12.5f;
        check("it saves", scenes.save());

        SceneFiles again(files);
        auto after = again.loadScene("test/save.scn");
        check("everything comes back", after && after->gameObjects.size() == 1
                                       && after->gameObjects[0]->name == car.name
                                       && after->gameObjects[0]->source
                                       && after->gameObjects[0]->transform.position == car.transform.position
                                       && after->gameObjects[0]->getComponent<SpinComponent>()->speed == 12.5f
                                       && after->gameObjects[0]->getComponent<HealthComponent>()->health == 80.0f);
        check("the comment on top stays", files.read("test/save.scn", text) && text.starts_with("# stays\n"));

        std::cout << "one [Scenes] message that it's not saved is meant to be here:\n";
        files.write("test/save.scn", text + "# by hand\n");
        car.name = "other";
        check("changes made outside the engine are never overwritten", !scenes.save());
    }

    std::cout << "[Scenes], [Yaml] and [Files] messages from here on are meant to be there:\n";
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

// ---------------- entities

void testEntities() {
    std::cout << "---- entities\n";
    EntityObjects object;
    Entities& entities = object.entities;
    const Entity a = entities.create();
    const Entity b = entities.create();
    const Entity c = entities.create();
    for (Entity entity : { a, b, c }) entities.add(entity, Place{ .position = glm::vec3((float)entity.index) });
    entities.add(a, Velocity{ glm::vec3(1.0f) });
    entities.add(c, Velocity{ glm::vec3(2.0f) });

    check("get finds the data", entities.get<Place>(b) && entities.get<Place>(b)->position.x == 1.0f);
    check("no data of that type = null", !entities.get<Velocity>(b));
    check("an empty Entity is never alive", !entities.alive(Entity{}));

    int both = 0;
    entities.each<Place, Velocity>([&](Entity entity, Place&, Velocity&) { if (entity == a || entity == c) both++; else both = -100; });
    check("each only visits entities with both", both == 2);

    object.update(0.5f);
    check("update moves a and c, not b", entities.get<Place>(a)->position.x == 0.5f
                                             && entities.get<Place>(b)->position.x == 1.0f
                                             && entities.get<Place>(c)->position.x == 3.0f);

    entities.destroy(a);
    entities.destroy(a);   // twice must not matter
    check("destroy waits for flush", entities.alive(a) && entities.get<Place>(a));
    entities.flush();
    check("after flush it's gone", !entities.alive(a) && !entities.get<Place>(a) && entities.count() == 2);
    check("the list has no hole", entities.data<Place>().values.size() == 2 && entities.data<Velocity>().values.size() == 1);
    check("the others kept their data", entities.get<Place>(b)->position.x == 1.0f && entities.get<Place>(c)->position.x == 3.0f);

    const Entity d = entities.create();
    entities.add(d, Place{});
    check("the number is used again", d.index == a.index && d.generation != a.generation);
    check("the old Entity doesn't reach the new one", !entities.get<Place>(a) && entities.get<Place>(d));

    entities.remove<Velocity>(c);
    check("remove takes only that type", !entities.get<Velocity>(c) && entities.get<Place>(c));

    // sleep and wake
    auto visited = [&](Entity wanted) {
        bool found = false;
        entities.each<Place>([&](Entity entity, Place&) { if (entity == wanted) found = true; });
        return found;
    };
    entities.sleep(b);
    check("a sleeping one is skipped", !visited(b) && visited(c));
    check("it's still alive and keeps its data", entities.alive(b) && entities.get<Place>(b)->position.x == 1.0f);
    entities.wake(b);
    check("awake again", visited(b));

    entities.sleep(b);
    entities.destroy(b);
    entities.flush();
    const Entity e = entities.create();
    entities.add(e, Place{});
    check("a used number starts awake", e.index == b.index && visited(e));

    // reserve and tryCreate
    Entities small;
    check("without reserve tryCreate gives nothing", !small.alive(small.tryCreate()));
    small.reserve(2);
    const Entity first  = small.tryCreate();
    const Entity second = small.tryCreate();
    const Entity third  = small.tryCreate();
    check("tryCreate stops when it's full", small.alive(first) && small.alive(second) && !small.alive(third));
    small.add(third, Place{});
    check("add ignores the one that didn't fit", small.data<Place>().values.empty());
    check("a new list gets the reserved room", small.data<Place>().values.capacity() >= 2);
    small.destroy(first);
    check("destroy makes room only after flush", !small.alive(small.tryCreate()));
    small.flush();
    check("now it fits", small.alive(small.tryCreate()));
    check("create grows past the reserved room", small.alive(small.create()) && small.count() == 3);

    // several threads. minimum 1, so it really uses them for this few
    std::vector<int> squares(100);
    parallelFor(100, [&](int i) { squares[i] = i * i; }, 1);
    bool squaresRight = true;
    for (int i = 0; i < 100; i++) if (squares[i] != i * i) squaresRight = false;
    check("parallelFor works for any loop", squaresRight);

    // everyone visited once, sleepers not at all
    Entities many;
    for (int i = 0; i < 10000; i++) {
        const Entity entity = many.create();
        many.add(entity, Place{});
        if (i % 10 == 0) many.sleep(entity);
    }
    many.eachParallel<Place>([](Entity, Place& place) { place.position.x += 1.0f; });
    bool allRight = true;
    for (const Entity entity : many.data<Place>().owners)
        if (many.get<Place>(entity)->position.x != (entity.index % 10 == 0 ? 0.0f : 1.0f)) allRight = false;
    check("eachParallel visits everyone awake exactly once", allRight);

    // what play does
    EntityObjects recipe;
    recipe.reserve = 20;
    recipe.addComponent<CubeSpawner>()->count = 10;
    auto live = recipe.makeLive();
    live->start();
    check("playing fills the copy, not the recipe", live->entities.count() == 10 && recipe.entities.count() == 0);
    check("the copy has the reserved room", live->entities.reserved == 20);
    check("the script is on the copy", live->getComponent<CubeSpawner>()->pool() == live.get());
    std::cout << "----\n";
}

// ---------------- collisions

// world must not be playing. It's empty again afterwards
void testCollisions(World& world) {
    std::cout << "---- collisions\n";
    auto nearly = [](glm::vec3 a, glm::vec3 b) { return glm::length(a - b) < 0.01f; };

    // how far a has to move to get out of b
    auto out = [](const ColliderShape& a, glm::vec3 at, const ColliderShape& b, const ShapePose& there) {
        const Contact contact = a.collide(b, { .position = at }, there);
        return -contact.normal * contact.penetration;
    };

    // ----- shapes. b is in the middle of the world, unless it says something else
    const BoxShape box;         // 1 wide
    const SphereShape ball;     // also 1 wide
    check("box out of box, the shortest way", nearly(out(box, glm::vec3(0.2f, 0.9f, 0.0f), box, {}), glm::vec3(0.0f, 0.1f, 0.0f)));
    check("sphere out of box", nearly(out(ball, glm::vec3(0.8f, 0.0f, 0.0f), box, {}), glm::vec3(0.2f, 0.0f, 0.0f)));
    check("box out of sphere", nearly(out(box, glm::vec3(0.8f, 0.0f, 0.0f), ball, {}), glm::vec3(0.2f, 0.0f, 0.0f)));
    check("a sphere deep inside a box gets out", nearly(out(ball, glm::vec3(0.4f, 0.0f, 0.0f), box, {}), glm::vec3(0.6f, 0.0f, 0.0f)));
    check("sphere out of sphere", nearly(out(ball, glm::vec3(0.8f, 0.0f, 0.0f), ball, {}), glm::vec3(0.2f, 0.0f, 0.0f)));
    check("a sphere passes a box's corner", !ball.collide(box, { .position = glm::vec3(0.9f, 0.9f, 0.0f) }, {}).hit);
    check("nothing touches = no contact", !box.collide(box, { .position = glm::vec3(3.0f, 0.0f, 0.0f) }, {}).hit);

    // ----- turned boxes. At 45 degrees a box 1 wide reaches 0.707 to its corners
    const OBBShape turning;
    Transform3D turn;
    turn.rotation.y = 45.0f;
    const ShapePose turned{ .axes = glm::mat3_cast(turn.orientation()) };
    check("box out of a turned box's corner", nearly(out(box, glm::vec3(1.1f, 0.0f, 0.0f), turning, turned), glm::vec3(0.107f, 0.0f, 0.0f)));
    const Contact corner = turning.collide(box, turned, { .position = glm::vec3(1.1f, 0.0f, 0.0f) });
    check("the turned box looks the other way", nearly(corner.normal * corner.penetration, glm::vec3(0.107f, 0.0f, 0.0f)));
    check("two boxes turned the same way", !turning.collide(turning, { .position = glm::vec3(0.8f, 0.0f, 0.8f), .axes = turned.axes }, turned).hit);
    check("a box that never turns ignores it", !box.collide(box, { .position = glm::vec3(1.1f, 0.0f, 0.0f) }, turned).hit);
    check("sphere out of a turned box's side", nearly(out(ball, glm::vec3(0.6f, 0.0f, 0.6f), turning, turned), glm::vec3(0.107f, 0.0f, 0.107f)));

    // ----- planes
    PlaneShape ground;
    check("one sided: passes from behind", !box.collide(ground, { .position = glm::vec3(0.0f, -0.2f, 0.0f) }, {}).hit);
    check("one sided: stopped at the front", nearly(out(box, glm::vec3(0.0f, 0.2f, 0.0f), ground, {}), glm::vec3(0.0f, 0.3f, 0.0f)));
    ground.oneSided = false;
    check("infinite plane: back up from below", nearly(out(box, glm::vec3(100.0f, -2.0f, 0.0f), ground, {}), glm::vec3(0.0f, 2.5f, 0.0f)));
    PlaneShape sheet(glm::vec3(0.0f, 2.0f, 0.0f), false);
    sheet.halfExtents = glm::vec2(5.0f, 1.0f);
    sheet.oneSided    = false;
    check("on a sheet", box.collide(sheet, { .position = glm::vec3(4.0f, 0.2f, 0.0f) }, {}).hit);
    check("past its edges", !box.collide(sheet, { .position = glm::vec3(6.0f, 0.2f, 0.0f) }, {}).hit && !box.collide(sheet, { .position = glm::vec3(0.0f, 0.2f, 2.0f) }, {}).hit);
    check("two sided: out on its own side", nearly(out(box, glm::vec3(0.0f, -0.2f, 0.0f), sheet, {}), glm::vec3(0.0f, -0.3f, 0.0f)));
    check("a box against a slanted plane, out of its corner", nearly(out(turning, glm::vec3(0.0f), PlaneShape(glm::vec3(1.0f, 0.0f, 1.0f)), {}), glm::vec3(0.5f, 0.0f, 0.5f)));

    // ----- every copy has a shape of its own
    auto original = makeComponent<ColliderComponent>();
    original->shape = std::make_unique<SphereShape>(2.0f);
    auto copied = original->copy(*original);
    static_cast<SphereShape&>(*original->shape).radius = 3.0f;
    const auto* copiedBall = dynamic_cast<const SphereShape*>(static_cast<const ColliderComponent&>(*copied).shape.get());
    check("a copied collider keeps its shape", copiedBall && copiedBall->radius == 2.0f);

    // ----- the component, in a small level: ground, a wall inside a moved parent, and a ramp up towards -X
    auto level = std::make_shared<Scene>();
    auto add = [](std::vector<std::unique_ptr<GameObject>>& objects, const std::string& name, const ColliderShape& shape, glm::vec3 position) {
        auto object = std::make_unique<GameObject>();
        object->name = name;
        object->transform.position = position;
        object->addComponent<ColliderComponent>()->shape = shape.copy();
        objects.push_back(std::move(object));
        return objects.back().get();
    };
    add(level->gameObjects, "ground", ground, glm::vec3(0.0f));

    auto house = std::make_unique<GameObject>();
    house->transform.position = glm::vec3(1.0f, 0.0f, 0.0f);
    add(house->children, "wall", box, glm::vec3(2.0f, 1.0f, 0.0f))->transform.scale = glm::vec3(0.2f, 2.0f, 100.0f);   // from x 2.9 to 3.1
    level->gameObjects.push_back(std::move(house));

    PlaneShape rampShape(glm::vec3(0.0f, 1.0f, 0.0f), false);
    rampShape.halfExtents = glm::vec2(10.0f);
    GameObject* ramp = add(level->gameObjects, "ramp", rampShape, glm::vec3(-20.0f, 2.0f, 0.0f));
    ramp->transform.rotation.z = -26.57f;

    add(level->gameObjects, "sphere", ball, glm::vec3(0.0f, 3.0f, 0.0f));
    add(level->gameObjects, "box", box, glm::vec3(0.0f, 3.0f, 0.0f));

    for (const std::string shape : { "sphere", "box" }) {
        world.root = level;
        world.play();   // fresh copies, so both start at the same place
        const std::string other = shape == "sphere" ? "box" : "sphere";
        world.live->find(other)->transform.position = glm::vec3(0.0f, 50.0f, 0.0f);   // out of the way

        GameObject* walker = world.live->find(shape);
        auto* collider = walker->getComponent<ColliderComponent>();
        glm::vec3& position = walker->transform.position;
        float fall = 0.0f;
        auto walk = [&](glm::vec3 speed, int frames) {
            for (int i = 0; i < frames; i++) {
                fall -= 9.81f / 60.0f;
                collider->move((speed + glm::vec3(0.0f, fall, 0.0f)) / 60.0f);
                if (collider->onGround) fall = 0.0f;
            }
        };

        walk(glm::vec3(0.0f), 120);
        check(shape + " lands on the ground", collider->onGround && nearly(position, glm::vec3(0.0f, 0.5f, 0.0f)));
        walk(glm::vec3(3.0f, 0.0f, 3.0f), 120);
        check(shape + " stops at a wall and slides along it", std::abs(position.x - 2.4f) < 0.01f && position.z > 5.0f);
        collider->move(glm::vec3(20.0f, 0.0f, 0.0f));
        check(shape + " can't jump through it, however fast", std::abs(position.x - 2.4f) < 0.01f);
        collider->move(glm::vec3(0.0f, 0.1f, 0.0f));
        check(shape + " leaves the ground", !collider->onGround && position.y > 0.55f);

        position = glm::vec3(-20.0f, 4.0f, 0.0f);
        fall = 0.0f;
        walk(glm::vec3(0.0f), 120);
        const glm::vec3 before = position;
        walk(glm::vec3(0.0f), 120);
        check(shape + " stands still on a ramp", collider->onGround && nearly(position, before));
        walk(glm::vec3(-3.0f, 0.0f, 0.0f), 120);
        check(shape + " walks up a ramp", position.y > before.y + 2.5f);
        world.stop();
    }
    world.root.reset();
    std::cout << "----\n";
}

// ---------------- hurt boxes

// counts what it's told
struct TriggerCounter : Component {
    int entered = 0, stayed = 0, left = 0;
    void onTriggerEnter(HurtBoxComponent&) override { entered++; }
    void onTriggerStay(HurtBoxComponent&) override  { stayed++; }
    void onTriggerExit(HurtBoxComponent&) override  { left++; }
};

void testHurtBoxes() {
    std::cout << "---- hurt boxes\n";
    Scene level;
    auto add = [&](glm::vec3 position) {
        auto object = std::make_unique<GameObject>();
        object->transform.position = position;
        object->addComponent<HurtBoxComponent>();
        object->addComponent<TriggerCounter>();
        level.gameObjects.push_back(std::move(object));
        return level.gameObjects.back().get();
    };
    GameObject* player = add(glm::vec3(5.0f, 0.0f, 0.0f));
    GameObject* coin   = add(glm::vec3(0.0f));
    auto* playerBox = player->getComponent<HurtBoxComponent>();
    auto* coinBox   = coin->getComponent<HurtBoxComponent>();
    auto* told      = player->getComponent<TriggerCounter>();
    auto* coinTold  = coin->getComponent<TriggerCounter>();

    updateHurtBoxes(level);
    check("far away = nothing", told->entered == 0 && playerBox->touching.empty());
    player->transform.position.x = 0.8f;
    updateHurtBoxes(level);
    check("both are told when they touch", told->entered == 1 && coinTold->entered == 1 && told->stayed == 0);
    updateHurtBoxes(level);
    updateHurtBoxes(level);
    check("then they stay", told->entered == 1 && told->stayed == 2 && playerBox->touching.size() == 1);
    player->transform.position.x = 5.0f;
    updateHurtBoxes(level);
    updateHurtBoxes(level);
    check("leaving is told once", told->left == 1 && coinTold->left == 1 && playerBox->touching.empty());

    player->transform.position.x = 0.0f;
    coinBox->layer = 2;
    playerBox->mask = 1;   // doesn't look for 2
    updateHurtBoxes(level);
    check("the mask leaves it out", told->entered == 1 && coinTold->entered == 1);
    playerBox->mask = 1 + 2;
    updateHurtBoxes(level);
    check("the mask lets it in", told->entered == 2 && coinTold->entered == 2);

    level.gameObjects.pop_back();   // the coin
    check("a deleted one is forgotten", playerBox->touching.empty());
    updateHurtBoxes(level);
    check("and doesn't count as leaving", told->left == 1);
    std::cout << "----\n";
}

// ---------------- raycasts

// counts what it's told
struct RayCounter : Component {
    int entered = 0, left = 0;
    void onRayEnter(RaycastComponent&) override { entered++; }
    void onRayExit(RaycastComponent&, GameObject&) override { left++; }
};

void testRaycasts() {
    std::cout << "---- raycasts\n";
    const glm::vec3 right(1.0f, 0.0f, 0.0f), up(0.0f, 1.0f, 0.0f), down(0.0f, -1.0f, 0.0f);
    auto almost = [](float a, float b) { return std::abs(a - b) < 0.001f; };
    auto same = [](glm::vec3 a, glm::vec3 b) { return glm::length(a - b) < 0.001f; };

    // one shape at 0, 0, 0
    const ShapePose here;
    ShapePose turned;   // 45 degrees, so an edge points at the ray
    turned.axes = glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(45.0f), glm::vec3(0.0f, 0.0f, 1.0f)));
    const BoxShape box;
    const OBBShape obb;
    const SphereShape ball;
    RayHit hit = box.raycast(glm::vec3(-5.0f, 0.2f, 0.0f), right, here);
    check("ray hits a box", hit.hit && almost(hit.distance, 4.5f) && same(hit.normal, -right));
    check("passes above it", !box.raycast(glm::vec3(-5.0f, 0.6f, 0.0f), right, here).hit);
    check("nothing behind it", !box.raycast(glm::vec3(-5.0f, 0.0f, 0.0f), -right, here).hit);
    hit = obb.raycast(glm::vec3(-5.0f, 0.2f, 0.0f), right, turned);
    check("ray hits a turned box", hit.hit && almost(hit.distance, 5.0f - std::sqrt(0.5f) + 0.2f) && almost(hit.normal.y, std::sqrt(0.5f)));
    hit = ball.raycast(glm::vec3(-5.0f, 0.3f, 0.0f), right, here);
    check("ray hits a sphere", hit.hit && almost(hit.distance, 4.6f) && same(hit.normal, glm::vec3(-0.8f, 0.6f, 0.0f)));
    check("passes above it", !ball.raycast(glm::vec3(-5.0f, 0.6f, 0.0f), right, here).hit);
    check("starting inside doesn't count", !box.raycast(glm::vec3(0.1f), right, here).hit && !obb.raycast(glm::vec3(0.1f), right, turned).hit
                                        && !ball.raycast(glm::vec3(0.1f), right, here).hit);

    PlaneShape plane;
    hit = plane.raycast(glm::vec3(100.0f, 3.0f, 0.0f), down, here);
    check("ray hits the ground", hit.hit && almost(hit.distance, 3.0f) && same(hit.normal, up));
    check("not from behind", !plane.raycast(glm::vec3(0.0f, -3.0f, 0.0f), up, here).hit);
    plane.oneSided = false;
    hit = plane.raycast(glm::vec3(0.0f, -3.0f, 0.0f), up, here);
    check("unless it has two sides", hit.hit && same(hit.normal, down));
    plane.infinite = false;
    check("a sheet has edges", plane.raycast(glm::vec3(4.0f, 3.0f, 0.0f), down, here).hit && !plane.raycast(glm::vec3(6.0f, 3.0f, 0.0f), down, here).hit);

    // a level: the player at 0 looks right, at a wall at 5 and a coin at 3
    Scene level;
    auto add = [&](glm::vec3 position) {
        level.gameObjects.push_back(std::make_unique<GameObject>());
        level.gameObjects.back()->transform.position = position;
        return level.gameObjects.back().get();
    };
    GameObject* player = add(glm::vec3(0.0f));
    player->transform.scale = glm::vec3(1.0f, 0.1f, 1.0f);
    player->addComponent<ColliderComponent>();
    auto* told = player->addComponent<RayCounter>();
    auto* ray  = player->addComponent<RaycastComponent>();
    ray->direction = glm::vec3(2.0f, 0.0f, 0.0f);   // the length doesn't matter
    GameObject* wall = add(glm::vec3(5.0f, 0.0f, 0.0f));
    auto* wallSolid = wall->addComponent<ColliderComponent>();
    GameObject* coin = add(glm::vec3(3.0f, 0.0f, 0.0f));
    coin->addComponent<HurtBoxComponent>();

    updateRaycasts(level);
    check("sees the wall, not the coin or itself", ray->hit.object == wall && almost(ray->hit.distance, 4.5f) && same(ray->hit.point, glm::vec3(4.5f, 0.0f, 0.0f)));
    updateRaycasts(level);
    check("told once", told->entered == 1 && told->left == 0);
    ray->hurtBoxes = true;
    updateRaycasts(level);
    check("sees the coin when asked to", ray->hit.object == coin && told->entered == 2 && told->left == 1);
    coin->transform.position.y = 2.0f;
    ray->distance = 4.0f;
    updateRaycasts(level);
    check("doesn't reach the wall", !ray->hit.object && told->left == 2);
    ray->distance = 100.0f;
    wallSolid->layer = 2;
    ray->mask = 1;
    updateRaycasts(level);
    check("the mask leaves it out", !ray->hit.object);
    ray->mask = 2;
    updateRaycasts(level);
    check("the mask lets it in", ray->hit.object == wall);

    const std::unique_ptr<GameObject> copied = player->makeLive();
    check("a copy keeps the values, but hits nothing yet", copied->getComponent<RaycastComponent>()->mask == 2 && !copied->getComponent<RaycastComponent>()->hit.object);
    level.gameObjects.erase(level.gameObjects.begin() + 1);   // the wall
    check("a deleted one is forgotten", !ray->hit.object && !ray->hit.shape);
    check("no direction = no hit", !raycast(level, glm::vec3(0.0f), glm::vec3(0.0f)).object);

    coin->transform.position.y = 0.0f;
    ray->mask = -1;
    updateRaycasts(level);
    level.gameObjects.erase(level.gameObjects.begin());       // the player, and its ray
    check("a deleted ray is forgotten too", coin->getComponent<HurtBoxComponent>()->seenBy.empty());
    std::cout << "----\n";
}

// ---------------- collision speed

// from the original engine (v0), only to compare with
namespace v0 {
    struct SatResult {
        bool      hit         = false;
        glm::vec3 normal{0.0f};        // A -> B (MTV direction)
        float     penetration = 0.0f;
        int       type        = 0;     // 0 = A face, 1 = B face, 2 = edge-edge
        int       aIndex      = -1;    // A face/edge axis (0..2), or -1
        int       bIndex      = -1;    // B face/edge axis (0..2), or -1
    };

    static SatResult satBoxesEx(const glm::vec3& ca, const glm::vec3 ax[3], const glm::vec3& ha,
                                const glm::vec3& cb, const glm::vec3 bx[3], const glm::vec3& hb) {
        const glm::vec3 t = cb - ca;            // A center -> B center
        SatResult r;
        bool separated = false;

        // Penetration along (possibly unnormalized) axis L. Returns false on a degenerate axis or
        // on a separating axis (sets `separated`). Writes the oriented (A->B) unit axis + depth.
        auto axisPen = [&](glm::vec3 L, glm::vec3& outAxis, float& outPen) -> bool {
            const float len = glm::length(L);
            if (len < 1e-6f) return false;      // degenerate (parallel edges) — covered by face axes
            L /= len;
            const float ra = ha.x*std::abs(glm::dot(ax[0],L)) + ha.y*std::abs(glm::dot(ax[1],L)) + ha.z*std::abs(glm::dot(ax[2],L));
            const float rb = hb.x*std::abs(glm::dot(bx[0],L)) + hb.y*std::abs(glm::dot(bx[1],L)) + hb.z*std::abs(glm::dot(bx[2],L));
            const float pen = (ra + rb) - std::abs(glm::dot(t, L));
            if (pen < 0.0f) { separated = true; return false; }
            outAxis = (glm::dot(t, L) < 0.0f) ? -L : L;
            outPen  = pen;
            return true;
        };

        // Faces first.
        float faceMin = std::numeric_limits<float>::max();
        glm::vec3 faceAxis(0.0f); int faceType = 0, faceA = -1, faceB = -1;
        for (int i = 0; i < 3 && !separated; ++i) { glm::vec3 L; float p; if (axisPen(ax[i], L, p) && p < faceMin) { faceMin = p; faceAxis = L; faceType = 0; faceA = i; faceB = -1; } }
        for (int i = 0; i < 3 && !separated; ++i) { glm::vec3 L; float p; if (axisPen(bx[i], L, p) && p < faceMin) { faceMin = p; faceAxis = L; faceType = 1; faceA = -1; faceB = i; } }
        if (separated) return r;                 // hit stays false

        // Then edges.
        float edgeMin = std::numeric_limits<float>::max();
        glm::vec3 edgeAxis(0.0f); int edgeA = -1, edgeB = -1;
        for (int i = 0; i < 3 && !separated; ++i)
            for (int j = 0; j < 3 && !separated; ++j) { glm::vec3 L; float p; if (axisPen(glm::cross(ax[i], bx[j]), L, p) && p < edgeMin) { edgeMin = p; edgeAxis = L; edgeA = i; edgeB = j; } }
        if (separated) return r;

        r.hit = true;
        // Bias: edge only wins if clearly shallower than the best face (relative + absolute slack).
        constexpr float kRelTol = 0.95f, kAbsTol = 0.005f;
        if (edgeMin < faceMin * kRelTol - kAbsTol) {
            r.normal = edgeAxis; r.penetration = edgeMin; r.type = 2; r.aIndex = edgeA; r.bIndex = edgeB;
        } else {
            r.normal = faceAxis; r.penetration = faceMin; r.type = faceType; r.aIndex = faceA; r.bIndex = faceB;
        }
        return r;
    }

    // its grid: every collider is written down in the squares it covers, so you only look in the squares around you
    struct UniformGrid {
        float cellSize = 2.0f;
        std::unordered_map<uint64_t, std::vector<int>> cells;

        static uint64_t key(int x, int y, int z) {
            const uint64_t ux = uint64_t(uint32_t(x + (1 << 20))) & 0x1FFFFFull;
            const uint64_t uy = uint64_t(uint32_t(y + (1 << 20))) & 0x1FFFFFull;
            const uint64_t uz = uint64_t(uint32_t(z + (1 << 20))) & 0x1FFFFFull;
            return ux | (uy << 21) | (uz << 42);
        }
        int cellCoord(float v) const { return int(std::floor(v / cellSize)); }

        void insert(int idx, const glm::vec3& mn, const glm::vec3& mx) {
            for (int x = cellCoord(mn.x); x <= cellCoord(mx.x); ++x)
                for (int y = cellCoord(mn.y); y <= cellCoord(mx.y); ++y)
                    for (int z = cellCoord(mn.z); z <= cellCoord(mx.z); ++z)
                        cells[key(x, y, z)].push_back(idx);
        }
        void query(const glm::vec3& mn, const glm::vec3& mx, std::vector<int>& out) const {
            for (int x = cellCoord(mn.x); x <= cellCoord(mx.x); ++x)
                for (int y = cellCoord(mn.y); y <= cellCoord(mx.y); ++y)
                    for (int z = cellCoord(mn.z); z <= cellCoord(mx.z); ++z) {
                        auto it = cells.find(key(x, y, z));
                        if (it != cells.end()) out.insert(out.end(), it->second.begin(), it->second.end());
                    }
        }
    };
}

// which version is faster? Only means something in a Release build
void testCollisionSpeed(World& world) {
    std::cout << "---- collision speed\n";
#ifndef __OPTIMIZE__
    std::cout << "  this build isn't optimised, so don't trust these numbers. Use the one in build-release\n";
#endif
    // the fastest of 5 tries in milliseconds: the others were only slowed down by something else on the computer
    auto fastest = [](auto work) {
        double best = 1000000.0;
        for (int i = 0; i < 5; i++) {
            const auto begin = std::chrono::steady_clock::now();
            work();
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
        }
        return best;
    };

    std::srand(1);   // the same "random" numbers every time
    auto random = [](float from, float to) { return from + (to - from) * (float)std::rand() / (float)RAND_MAX; };
    struct Placed {
        std::unique_ptr<ColliderShape> shape;
        ShapePose pose;
        Bounds bounds;
    };
    auto place = [&](std::unique_ptr<ColliderShape> shape, float room) {
        Transform3D turn;
        turn.rotation = glm::vec3(random(-180.0f, 180.0f), random(-180.0f, 180.0f), random(-180.0f, 180.0f));
        Placed placed;
        placed.shape = std::move(shape);
        placed.pose.position = glm::vec3(random(-room, room), random(-1.0f, 1.0f), random(-room, room));
        placed.pose.axes = glm::mat3_cast(turn.orientation());
        placed.bounds = placed.shape->worldBounds(placed.pose);
        return placed;
    };
    auto randomSize = [&] { return glm::vec3(random(0.2f, 0.8f), random(0.2f, 0.8f), random(0.2f, 0.8f)); };

    // ----- 1. the maths of two turned boxes, close enough that about half of them touch
    std::vector<Placed> boxes;
    for (int i = 0; i < 400; i++) boxes.push_back(place(std::make_unique<OBBShape>(randomSize()), 0.8f));
    int hitsNow = 0, hitsV0 = 0;
    const double boxesNow = fastest([&] {
        hitsNow = 0;
        for (const Placed& a : boxes)
            for (const Placed& b : boxes) hitsNow += a.shape->collide(*b.shape, a.pose, b.pose).hit;
    });
    const double boxesV0 = fastest([&] {
        hitsV0 = 0;
        for (const Placed& a : boxes)
            for (const Placed& b : boxes)
                hitsV0 += v0::satBoxesEx(a.pose.position, &a.pose.axes[0], static_cast<const OBBShape&>(*a.shape).halfExtents,
                                         b.pose.position, &b.pose.axes[0], static_cast<const OBBShape&>(*b.shape).halfExtents).hit;
    });
    std::cout << "  160000 pairs of turned boxes, " << hitsNow << " touch\n"
              << "      v0 " << boxesV0 << " ms, Lite " << boxesNow << " ms\n";
    check("both find the same ones", std::abs(hitsNow - hitsV0) <= 5);   // one that only just touches may round differently

    // ----- 2. finding what 100 objects touch in a level. More colliders = a bigger level, not a fuller one
    for (int count : { 100, 1000, 5000 }) {
        const float room = std::sqrt((float)count) * 1.5f;
        std::vector<Placed> solids, movers;
        for (int i = 0; i < count; i++) {
            if (i % 3 == 0)      solids.push_back(place(std::make_unique<BoxShape>(randomSize()), room));
            else if (i % 3 == 1) solids.push_back(place(std::make_unique<OBBShape>(randomSize()), room));
            else                 solids.push_back(place(std::make_unique<SphereShape>(random(0.2f, 0.8f)), room));
        }
        for (int i = 0; i < 100; i++) movers.push_back(place(std::make_unique<SphereShape>(0.5f), room));

        int hitsAll = 0, hitsBounds = 0, hitsGrid = 0;
        const double all = fastest([&] {
            hitsAll = 0;
            for (const Placed& me : movers)
                for (const Placed& solid : solids) hitsAll += me.shape->collide(*solid.shape, me.pose, solid.pose).hit;
        });
        const double bounds = fastest([&] {
            hitsBounds = 0;
            for (const Placed& me : movers)
                for (const Placed& solid : solids)
                    if (me.bounds.touches(solid.bounds)) hitsBounds += me.shape->collide(*solid.shape, me.pose, solid.pose).hit;
        });
        v0::UniformGrid grid;
        const double fill = fastest([&] {
            grid.cells.clear();
            for (int i = 0; i < count; i++) grid.insert(i, solids[i].bounds.min, solids[i].bounds.max);
        });
        std::vector<int> nearby;
        const double look = fastest([&] {
            hitsGrid = 0;
            for (const Placed& me : movers) {
                nearby.clear();
                grid.query(me.bounds.min, me.bounds.max, nearby);
                std::sort(nearby.begin(), nearby.end());   // one that covers two squares is in here twice
                nearby.erase(std::unique(nearby.begin(), nearby.end()), nearby.end());
                for (int i : nearby) hitsGrid += me.shape->collide(*solids[i].shape, me.pose, solids[i].pose).hit;
            }
        });
        std::cout << "  " << count << " colliders, 100 objects looking\n"
                  << "      every collider " << all << " ms, bounds first " << bounds << " ms, v0's grid " << look << " ms + " << fill << " ms to fill it\n";
        check("all three find the same", hitsAll == hitsBounds && hitsAll == hitsGrid);
    }

    // ----- 3. the real thing: one move() and one round of hurt boxes, in a level of 1000 objects
    auto level = std::make_shared<Scene>();
    for (int i = 0; i < 1000; i++) {
        auto object = std::make_unique<GameObject>();
        object->transform.position = glm::vec3(random(-50.0f, 50.0f), 0.0f, random(-50.0f, 50.0f));
        object->addComponent<ColliderComponent>();
        object->addComponent<HurtBoxComponent>();
        level->gameObjects.push_back(std::move(object));
    }
    world.root = level;
    world.play();
    auto* collider = world.live->gameObjects[0]->getComponent<ColliderComponent>();
    const double moving   = fastest([&] { collider->move(glm::vec3(0.05f, 0.0f, 0.0f)); });
    const double hurting  = fastest([&] { updateHurtBoxes(*world.live); });
    std::cout << "  1000 objects: one move() " << moving << " ms, all hurt boxes " << hurting << " ms\n";
    world.stop();
    world.root.reset();
    std::cout << "----\n";
}

int main() {
    testFiles();
    testFileChanges();
    //testYaml();
    testInputFiles();
    testOpenScene();
    testEntities();
    testHurtBoxes();
    testRaycasts();

    // ---------------- window
    if (!glfwInit()) {
        std::cout << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);   // OpenGL 4.6
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 600, "DrakarLite", nullptr, nullptr);
    if (!window) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(0);   // no vsync, so the Stats panel shows the real speed

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
    glEnable(GL_DEPTH_TEST);

    // scripts reach the managers and the world through the engine. init() isn't called, so it opens no window
    Engine engine;
    FileManager& files = engine.files();
    files.addSource("assets", "assets", true);
    files.addSource("config", "app/Config");
    files.scan();

    testSceneFiles();   // has its own FileManager

    auto shader = std::make_unique<GLShader>(files, "assets/shaders/basic.vs", "assets/shaders/basic.fs");
    World& world = engine.world();
    testCollisions(world);   // needs the engine: colliders look for each other in its world
    testCollisionSpeed(world);
    InputManager& input = engine.input();

    // ---------------- scene test
    SceneFiles& scenes = engine.scenes();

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

    input.load(files, "config/engine_input.yaml");
    input.load(files, "config/input.yaml");

    // only here, so not in the files: the engine has no pad yet
    input.bind("System",   "PlugPad",     { { "F1" } });
    input.bind("Gameplay", "MoveForward", { { "PadLeftY" } });   // a stick goes both ways: pulled back is negative
    input.bind("Gameplay", "MoveRight",   { { "PadLeftX" } });
    input.bind("Gameplay", "Jump",        { { "PadSouth" } });

    // ---------------- entity test
    // root.scn has the cubes, the scene does the rest
    double updateTime = 0.0, drawTime = 0.0;   // ms, smoothed so they can be read
    bool useThreads = true;                    // a switch in the panel, to compare

    // std::cout << "P = play / stop, O = pause, ESC = quit. While playing, the right cube:\n"
    //           << "WASD = move, SHIFT = faster, SPACE = jump, wheel = size,\n"
    //           << "CTRL+R = back to the start, F1 = plug the pretend gamepad in / out\n"
    //           << "The left cube follows the right one and jumps along\n"
    //           << "While stopped: WASD = fly, SHIFT = faster, right mouse drag = look around\n";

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

    // ---------------- every frame
    float lastTime = (float)glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        // the bottom layer follows the game, same as in Engine::frame
        if (world.live) input.open("Gameplay");
        else            input.close("Gameplay");
        if (world.paused) input.open("Pause");
        else              input.close("Pause");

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

        double started = glfwGetTime();
        world.update(dt);   // the scripts and the entities do the rest
        updateTime += ((glfwGetTime() - started) * 1000.0 - updateTime) * 0.05;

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
        const glm::mat4 projection = eye.camera->projection(800.0f / 600.0f);
        const glm::mat4 view       = eye.camera->view(eye.world);
        shader->setMat4("projection", projection);
        shader->setMat4("view", view);
        shader->setInt("texture_diffuse", 0);

        for (const auto& object : scene.gameObjects)
            object->draw(glm::mat4(1.0f), *shader);

        started = glfwGetTime();
        for (const auto& object : scene.entityObjects)
            object->draw(glm::mat4(1.0f), *shader);
        drawTime += ((glfwGetTime() - started) * 1000.0 - drawTime) * 0.05;

        // canvas goes last, on top of the world. Each box is a small window with its own camera
        // for now only the 3D objects of top-level boxes: 2D objects need a 2D shader
        int windowWidth, windowHeight;
        glfwGetFramebufferSize(window, &windowWidth, &windowHeight);

        for (const auto& object : scene.canvasObjects) {
            int w = (int)object->transform.size.x;
            int h = (int)object->transform.size.y;
            int x = (int)(object->transform.position.x * windowWidth);
            int y = windowHeight - (int)(object->transform.position.y * windowHeight) - h;   // OpenGL counts y from the bottom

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
                for (const auto& child : object->scene->entityObjects)
                    child->draw(glm::mat4(1.0f), *shader);
            }
        }

        // back to the full window for the next frame. Follows resizing too
        glViewport(0, 0, windowWidth, windowHeight);

        // the editor goes over everything
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        editor.draw();
        ImGui::Begin("Entities");
        for (const auto& object : world.active().entityObjects) {   // not scene: the toolbar can stop the game, and then it is gone
            const Entities& entities = object->entities;
            const int asleep = (int)std::count(entities.asleep.begin(), entities.asleep.end(), 1);
            ImGui::Text("%s: %d, %d asleep, room for %d", object->name.c_str(), (int)entities.count(), asleep, object->reserve);
        }
        ImGui::Text("update: %.2f ms", updateTime);
        ImGui::Text("draw: %.2f ms (processor only)", drawTime);
        if (ImGui::Checkbox("use all threads", &useThreads))
            omp_set_num_threads(useThreads ? omp_get_num_procs() : 1);
        ImGui::SameLine();
        ImGui::Text("(%d)", omp_get_max_threads());
        ImGui::Text("while playing:");
        ImGui::Text("C = 1000 more, T = 1000 more if there is room");
        ImGui::Text("X = 1000 fewer, Z = 1000 to sleep, V = wake all");
        ImGui::End();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // panels dragged out of the main window
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        glfwMakeContextCurrent(window);   // the detached windows took it

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // ---------------- close
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    // these live on the graphics card, so they go before the window
    scenes.models.clear();
    shader.reset();

    glfwTerminate();
    return 0;
}
