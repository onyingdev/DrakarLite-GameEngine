// where new features are tried out before they move into the engine

#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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
#include "Components/HealthComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"
#include "Core/engine.h"
#include "Core/FileManager.h"
#include "Core/Scene/ComponentTypes.h"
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

//    input.alwaysOn = { "System", "Viewport" };   // the other groups answer only while open and on top
//     input.bind("System", "Quit",      { { "Escape" } });
//     input.bind("System", "Play",      { { "P" } });
//     input.bind("System", "Pause",     { { "O" } });
//     input.bind("System", "PlugPad",   { { "F1" } });

//     // same keys as Gameplay, but only ViewportCamera asks for these, and it only runs while stopped
//     input.bind("Viewport", "Look",    { { "MouseRight", "MouseX" }, { 1.0f, 0.0f } });   // drag
//     input.bind("Viewport", "Look",    { { "MouseRight", "MouseY" }, { 0.0f, 1.0f } });
//     input.bind("Viewport", "Fly",     { { "W" }, {  0.0f,  1.0f } });
//     input.bind("Viewport", "Fly",     { { "S" }, {  0.0f, -1.0f } });
//     input.bind("Viewport", "Fly",     { { "A" }, { -1.0f,  0.0f } });
//     input.bind("Viewport", "Fly",     { { "D" }, {  1.0f,  0.0f } });
//     input.bind("Viewport", "FlyFast", { { "LeftShift" } });

//     input.bind("Gameplay", "Move",    { { "W" }, {  0.0f,  1.0f } });
//     input.bind("Gameplay", "Move",    { { "S" }, {  0.0f, -1.0f } });
//     input.bind("Gameplay", "Move",    { { "A" }, { -1.0f,  0.0f } });
//     input.bind("Gameplay", "Move",    { { "D" }, {  1.0f,  0.0f } });
//     input.bind("Gameplay", "Move",    { { "PadLeftX" }, { 1.0f, 0.0f } });
//     input.bind("Gameplay", "Move",    { { "PadLeftY" }, { 0.0f, 1.0f } });
//     input.bind("Gameplay", "Sprint",  { { "LeftShift" } });
//     input.bind("Gameplay", "Jump",    { { "Space" } });
//     input.bind("Gameplay", "Jump",    { { "PadSouth" } });
//     input.bind("Gameplay", "Grow",    { { "MouseWheel" } });
//     input.bind("Gameplay", "Reset",   { { "LeftCtrl", "R" } });

void testInputFile(InputManager& input) {
    std::cout << "---- input file\n";
    //add source folder from /app/Config
    FileManager files;
    files.addSource("config", "app/Config");   // name, folder sources comes from root
    files.scan();

    ryml::Tree tree;
    if (!loadYaml(files, "config/input.yaml", tree)) {
        std::cout << "[WARNING] No input file detected on /app/Config/input.yaml\n";
        return;
    }
    if (!tree.crootref().has_child("actions")) return;

    // each group: System, Viewport, Gameplay
    for (ryml::ConstNodeRef group : tree.crootref()["actions"].children()) {
        std::string groupName;
        group >> ryml::key(groupName);       // "Gameplay"
        if (!group.is_map()) {
            std::cout << "[Input] " << groupName << " has no actions under it\n";
            continue;
        }

        // each action in that group
        for (ryml::ConstNodeRef action : group.children()) {
            std::string actionName;
            action >> ryml::key(actionName); // "Jump"

            // several lines: Move, Look, Fly, Jump, Reset
            if (action.is_seq()) {
                for (ryml::ConstNodeRef line : action.children()) {
                    if (!line.is_map() || !line.has_child("controls") || !line["controls"].is_seq()) {
                        std::cout << "[Input] " << actionName << ": a line needs controls: [ ]\n";
                        continue;
                    }

                    InputBinding binding;   // direction starts as (1, 0)
                    for (ryml::ConstNodeRef child : line["controls"].children()) {
                        std::string control;
                        child >> control;
                        binding.controls.push_back(control);
                    }
                    if (line.has_child("direction") && line["direction"].num_children() == 2) {
                        line["direction"][0] >> binding.direction.x;
                        line["direction"][1] >> binding.direction.y;
                    }
                    input.bind(groupName, actionName, binding);
                }
                continue;
            }

            // one key: "Quit: Escape"
            if (!action.is_keyval()) continue;
            std::string control;
            action >> control;               // "Escape"
            input.bind(groupName, actionName, { { control } });
        }
    }

    std::cout << "---- \n";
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
    check("the engine's components are in the list", allComponents().makers.contains("Spin") && allComponents().makers.contains("PlayControls"));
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

int main() {
    testFiles();
    testFileChanges();
    //testYaml();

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
    files.scan();

    testSceneFiles();   // has its own FileManager

    auto shader = std::make_unique<GLShader>(files, "assets/shaders/basic.vs", "assets/shaders/basic.fs");
    World& world = engine.world();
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
    testInputFile(input);

    input.alwaysOn = { "System", "Viewport" };   // the other groups answer only while open and on top
    // input.bind("System", "Quit",      { { "Escape" } });
    // input.bind("System", "Play",      { { "P" } });
    // input.bind("System", "Pause",     { { "O" } });
    // input.bind("System", "PlugPad",   { { "F1" } });

    // // same keys as Gameplay, but only ViewportCamera asks for these, and it only runs while stopped
    // input.bind("Viewport", "Look",    { { "MouseRight", "MouseX" }, { 1.0f, 0.0f } });   // drag
    // input.bind("Viewport", "Look",    { { "MouseRight", "MouseY" }, { 0.0f, 1.0f } });
    // input.bind("Viewport", "Fly",     { { "W" }, {  0.0f,  1.0f } });
    // input.bind("Viewport", "Fly",     { { "S" }, {  0.0f, -1.0f } });
    // input.bind("Viewport", "Fly",     { { "A" }, { -1.0f,  0.0f } });
    // input.bind("Viewport", "Fly",     { { "D" }, {  1.0f,  0.0f } });
    // input.bind("Viewport", "FlyFast", { { "LeftShift" } });

    // input.bind("Gameplay", "Move",    { { "W" }, {  0.0f,  1.0f } });
    // input.bind("Gameplay", "Move",    { { "S" }, {  0.0f, -1.0f } });
    // input.bind("Gameplay", "Move",    { { "A" }, { -1.0f,  0.0f } });
    // input.bind("Gameplay", "Move",    { { "D" }, {  1.0f,  0.0f } });
    // input.bind("Gameplay", "Move",    { { "PadLeftX" }, { 1.0f, 0.0f } });
    // input.bind("Gameplay", "Move",    { { "PadLeftY" }, { 0.0f, 1.0f } });
    // input.bind("Gameplay", "Sprint",  { { "LeftShift" } });
    // input.bind("Gameplay", "Jump",    { { "Space" } });
    // input.bind("Gameplay", "Jump",    { { "PadSouth" } });
    // input.bind("Gameplay", "Grow",    { { "MouseWheel" } });
    // input.bind("Gameplay", "Reset",   { { "LeftCtrl", "R" } });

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

        // back to the full window for the next frame. Follows resizing too
        glViewport(0, 0, windowWidth, windowHeight);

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
