// where new features are tried out before they move into the engine

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <tuple>
#include <typeindex>
#include <vector>
#include <omp.h>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <ryml.hpp>
#include <ryml_std.hpp>   // std::string for ryml

#include "Components/CameraComponent.h"
#include "Components/HealthComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"
#include "Core/Components/Script.h"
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

// ---------------- entities (ECS)

// a number, not an object. The data is in the lists below
struct Entity {
    std::uint32_t index      = 0;
    std::uint32_t generation = 0;   // goes up when the index is used again, so an old Entity is noticed. 0 = no entity

    bool operator==(const Entity&) const = default;
};

// lets Entities work on every list without knowing the types
struct IDataList {
    virtual ~IDataList() = default;
    virtual void remove(std::uint32_t index) = 0;
    virtual void reserve(std::size_t amount) = 0;
};

// all the data of one type, packed without holes
template<typename T>
struct DataList : IDataList {
    std::vector<T>      values;
    std::vector<Entity> owners;   // owners[i] has values[i]
    std::vector<int>    places;   // where in values an entity's data is, by its index. -1 = it has none

    // null if the entity has none
    T* find(std::uint32_t index) {
        if (index >= places.size() || places[index] == -1) return nullptr;
        return &values[places[index]];
    }

    void set(Entity entity, const T& value) {
        if (T* old = find(entity.index)) { *old = value; return; }
        if (entity.index >= places.size()) places.resize(entity.index + 1, -1);
        places[entity.index] = (int)values.size();
        values.push_back(value);
        owners.push_back(entity);
    }

    // the last one fills the gap
    void remove(std::uint32_t index) override {
        if (!find(index)) return;
        const int place = places[index];
        values[place] = values.back();
        owners[place] = owners.back();
        places[owners[place].index] = place;
        places[index] = -1;   // after the line above: the removed one can be the last one itself
        values.pop_back();
        owners.pop_back();
    }

    void reserve(std::size_t amount) override {
        values.reserve(amount);
        owners.reserve(amount);
        places.reserve(amount);
    }
};

bool useThreads = true;   // a switch in the Entities panel, to compare

// calls function(0), function(1) ... up to amount, split over all processor cores. Works for any loop
//   parallelFor(1000, [&](int i) { results[i] = slowWork(i); });
// several calls run at the same time, so each one may only write to its own things, like results[i]
// below minimum it uses one thread, because waking the others costs time too. Lower it when every call is slow
template<typename Function>
void parallelFor(int amount, Function function, int minimum = 2000) {
    #pragma omp parallel for if (useThreads && amount >= minimum)
    for (int i = 0; i < amount; i++) function(i);
}

// many simple things that follow the same rules. Each has its own data, stored per type
struct Entities {
    std::vector<std::uint32_t> generations;   // the current one of every index
    std::vector<char> asleep;                 // 1 = sleeping, by index
    std::vector<std::uint32_t> freeIndices;   // to use again
    std::vector<Entity> marked;               // destroyed, removed at the next flush
    std::map<std::type_index, std::unique_ptr<IDataList>> lists;   // one per data type, made when first used
    std::size_t reserved = 0;                 // how many there is room for. tryCreate stops there, create goes on

    template<typename T>
    DataList<T>& data() {
        std::unique_ptr<IDataList>& found = lists[std::type_index(typeid(T))];
        if (!found) {
            found = std::make_unique<DataList<T>>();
            found->reserve(reserved);
        }
        return static_cast<DataList<T>&>(*found);
    }

    // makes room up front, so nothing has to grow while playing. Lists made later get the same room
    void reserve(std::size_t amount) {
        reserved = amount;
        generations.reserve(amount);
        asleep.reserve(amount);
        freeIndices.reserve(amount);
        marked.reserve(amount);
        for (auto& [type, list] : lists) list->reserve(amount);
    }

    bool alive(Entity entity) const {
        return entity.index < generations.size() && generations[entity.index] == entity.generation;
    }

    // sleeping ones too, and destroyed ones until flush: they all take up room
    std::size_t count() const { return generations.size() - freeIndices.size(); }

    // always works: grows when there is no room left
    Entity create() {
        if (freeIndices.empty()) {
            generations.push_back(1);
            asleep.push_back(0);
            return { (std::uint32_t)generations.size() - 1, 1 };
        }
        const std::uint32_t index = freeIndices.back();
        freeIndices.pop_back();
        return { index, generations[index] };
    }

    // never grows: when it's full you get an entity that isn't alive, and add ignores that one
    Entity tryCreate() {
        if (count() >= reserved) return {};
        return create();
    }

    // only marks it: it stays until flush, so this is safe inside each
    void destroy(Entity entity) { marked.push_back(entity); }

    // each skips a sleeping one, so it isn't updated or drawn, but it keeps its data. Safe inside each
    // remember which ones you put to sleep: each can't find them to wake them up
    void sleep(Entity entity) { if (alive(entity)) asleep[entity.index] = 1; }
    void wake(Entity entity)  { if (alive(entity)) asleep[entity.index] = 0; }

    // really removes the marked ones. Once per frame, after the systems
    void flush() {
        for (Entity entity : marked) {
            if (!alive(entity)) continue;   // marked twice
            for (auto& [type, list] : lists) list->remove(entity.index);
            generations[entity.index]++;
            asleep[entity.index] = 0;       // the next one with this index starts awake
            freeIndices.push_back(entity.index);
        }
        marked.clear();
    }

    // adding a type it already has replaces the value
    // don't create, add or remove inside each: the lists would change while we go through them
    template<typename T>
    void add(Entity entity, const T& value) { if (alive(entity)) data<T>().set(entity, value); }

    template<typename T>
    void remove(Entity entity) { if (alive(entity)) data<T>().remove(entity.index); }

    // null if it has none. Don't keep the pointer: the next add or remove can move the data
    template<typename T>
    T* get(Entity entity) { return alive(entity) ? data<T>().find(entity.index) : nullptr; }

    // calls the function for every entity that is awake and has all these types. Fastest with the rarest type first
    //   entities.each<Velocity, Place>([&](Entity entity, Velocity& velocity, Place& place) { ... });
    template<typename First, typename... Others, typename Function>
    void each(Function function) { eachImpl<First, Others...>(function, false); }

    // the same with parallelFor, in no particular order
    // the function may only change the data it is given: no create, add, destroy or sleep, and no counting in a shared variable
    template<typename First, typename... Others, typename Function>
    void eachParallel(Function function) { eachImpl<First, Others...>(function, true); }

    // ----- inside, only each and eachParallel need these

    template<typename First, typename... Others, typename Function>
    void eachImpl(Function function, bool parallel) {
        DataList<First>& first = data<First>();
        std::tuple<DataList<Others>&...> others(data<Others>()...);   // looked up once, not per entity

        auto visit = [&](int i) {
            const Entity entity = first.owners[i];
            if (asleep[entity.index]) return;
            callIfComplete(function, entity, &first.values[i], std::get<DataList<Others>&>(others).find(entity.index)...);
        };

        const int amount = (int)first.values.size();
        if (parallel) {
            parallelFor(amount, visit);
        } else {
            for (int i = 0; i < amount; i++) visit(i);
        }
    }

    // a null means the entity doesn't have that type, then it's left out
    template<typename Function, typename... Data>
    static void callIfComplete(Function& function, Entity entity, Data*... found) {
        if ((found && ...)) function(entity, *found...);
    }
};

// ---------------- entities: the data

// one mesh drawn many times with one call. Only for this test: the engine's IModel can only draw one at a time
// takes the first mesh of the file, enough for the cube
struct InstancedModel {
    GLuint  vao = 0, vertices = 0, indices = 0, matrices = 0, texture = 0;
    GLsizei indexCount = 0;

    explicit InstancedModel(const ModelData& data) {
        if (data.meshes.empty()) return;   // the loader already said why
        const MeshData& mesh = data.meshes[0];
        indexCount = (GLsizei)mesh.indices.size();

        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &vertices);
        glBindBuffer(GL_ARRAY_BUFFER, vertices);
        glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(Vertex), mesh.vertices.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &indices);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(unsigned int), mesh.indices.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Position));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));
        glBindVertexArray(0);

        glGenBuffers(1, &matrices);

        if (mesh.textureIndices.empty()) return;
        const TextureData& image = data.textures[mesh.textureIndices[0]];
        if (image.pixels.empty() || image.channels < 3) return;
        const bool alpha = image.channels == 4;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, alpha ? GL_SRGB8_ALPHA8 : GL_SRGB8, image.width, image.height, 0,
                     alpha ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, image.pixels.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    ~InstancedModel() {
        glDeleteTextures(1, &texture);   // OpenGL ignores a 0
        glDeleteBuffers(1, &matrices);
        glDeleteBuffers(1, &indices);
        glDeleteBuffers(1, &vertices);
        glDeleteVertexArrays(1, &vao);
    }

    InstancedModel(const InstancedModel&) = delete;
    InstancedModel& operator=(const InstancedModel&) = delete;

    // one copy per matrix
    void draw(const std::vector<glm::mat4>& places) const {
        if (!vao || places.empty()) return;
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, matrices);
        glBufferData(GL_SHADER_STORAGE_BUFFER, places.size() * sizeof(glm::mat4), places.data(), GL_STREAM_DRAW);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, matrices);   // binding = 0 in instanced.vs

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glBindVertexArray(vao);
        glDrawElementsInstanced(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr, (GLsizei)places.size());
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
};

// relative to the pool, so the entities follow when the pool moves
struct Place {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};   // not angles like Transform3D: nobody types these in, and it's faster
    glm::vec3 scale{1.0f};
};
struct Velocity { glm::vec3 value{0.0f}; };                            // units per second
struct Spin     { glm::vec3 axis{0.0f, 1.0f, 0.0f}; float speed = 0.0f; };   // degrees per second. axis has length 1

// ---------------- entities: the systems

void moveSystem(Entities& entities, float dt) {
    entities.eachParallel<Velocity, Place>([&](Entity, Velocity& velocity, Place& place) {
        place.position += velocity.value * dt;
    });
}

void spinSystem(Entities& entities, float dt) {
    entities.eachParallel<Spin, Place>([&](Entity, Spin& spin, Place& place) {
        place.rotation = glm::normalize(glm::angleAxis(glm::radians(spin.speed * dt), spin.axis) * place.rotation);
    });
}

// ---------------- entities: the pool

// the look of a whole pool. Later the engine's Mesh component should do this
struct InstancedMesh : Component {
    const InstancedModel* model = nullptr;   // shared, the component doesn't own it
};

// an object like GameObject and CanvasObject. Its components and scripts are shared by all its entities
// a script on it runs once for the pool, not once per entity
struct EntityPool : Object {
    Transform3D transform;
    std::size_t reserve = 0;   // how many entities to make room for. The room itself is only made in makeLive
    Entities entities;         // only while playing, a recipe has none

    std::unique_ptr<EntityPool> makeLive() const {
        auto live = std::make_unique<EntityPool>();
        copyTo(*live);
        live->transform = transform;
        live->reserve   = reserve;
        live->entities.reserve(reserve);
        return live;
    }

    void start() { startSelf(); }

    void update(float dt) {
        updateSelf(dt);   // the scripts give the orders, then the systems do the work
        moveSystem(entities, dt);
        spinSystem(entities, dt);
        entities.flush();
    }

    // everything with one draw call
    void draw(const glm::mat4& parentWorld) {
        const auto* mesh = getComponent<InstancedMesh>();
        if (!mesh || !mesh->model) return;

        const glm::mat4 world = parentWorld * transform.matrix();

        // first list the ones that are awake, so every thread knows where its matrices go
        std::vector<const Place*> places;
        places.reserve(entities.count());
        entities.each<Place>([&](Entity, Place& place) { places.push_back(&place); });

        std::vector<glm::mat4> matrices(places.size());
        parallelFor((int)places.size(), [&](int i) {
            const Place& place = *places[i];
            const glm::mat4 matrix = world * glm::translate(glm::mat4(1.0f), place.position) * glm::mat4_cast(place.rotation);
            matrices[i] = glm::scale(matrix, place.scale);
        });
        mesh->model->draw(matrices);
    }
};

// ---------------- entities: the demo

// the cubes fly around in this box, with the pool in the middle
const glm::vec3 boxHalf(35.0f, 20.0f, 25.0f);

// sits on a pool: makes its cubes and hands each one its own values
struct CubeSpawner : Script {
    float count = 10000.0f;         // a float because Fields has no int yet
    std::mt19937 random;            // the same cubes on every play
    std::vector<Entity> sleeping;   // to wake them again

    void fields(Fields& f) override { f.add("count", count); }

    EntityPool* pool() const { return dynamic_cast<EntityPool*>(owner); }

    void handOut(Entity cube) {
        std::uniform_real_distribution<float> range(-1.0f, 1.0f);

        // one line each: inside glm::vec3( , , ) the compiler may pick the order, so Windows and Linux could differ
        glm::vec3 position, velocity, axis;
        for (int a = 0; a < 3; a++) position[a] = range(random) * boxHalf[a];
        for (int a = 0; a < 3; a++) velocity[a] = range(random) * 5.0f;
        for (int a = 0; a < 3; a++) axis[a]     = range(random);
        axis.y += 2.0f;   // never zero, so it can be normalized

        Entities& entities = pool()->entities;
        entities.add(cube, Place{ .position = position, .scale = glm::vec3(0.2f) });
        entities.add(cube, Velocity{ velocity });
        if (cube.index % 2 == 0) entities.add(cube, Spin{ glm::normalize(axis), 90.0f });   // only half of them spin
    }

    void start() override {
        for (int i = 0; i < (int)count; i++) handOut(pool()->entities.create());
    }

    void tick(float /*dt*/) override {
        Entities& entities = pool()->entities;

        if (input().pressed("MoreCubes"))
            for (int i = 0; i < 1000; i++) handOut(entities.create());

        // the same, but stops when the reserved room is full
        if (input().pressed("TryMoreCubes")) {
            for (int i = 0; i < 1000; i++) {
                const Entity cube = entities.tryCreate();
                if (!entities.alive(cube)) break;
                handOut(cube);
            }
        }

        int left = 1000;
        if (input().pressed("FewerCubes"))
            entities.each<Place>([&](Entity cube, Place&) { if (left-- > 0) entities.destroy(cube); });

        left = 1000;
        if (input().pressed("SleepCubes")) {
            entities.each<Place>([&](Entity cube, Place&) {
                if (left-- <= 0) return;
                entities.sleep(cube);
                sleeping.push_back(cube);
            });
        }
        if (input().pressed("WakeCubes")) {
            for (Entity cube : sleeping) entities.wake(cube);
            sleeping.clear();
        }

        // turns around at the walls of the box
        entities.eachParallel<Velocity, Place>([&](Entity, Velocity& velocity, Place& place) {
            for (int a = 0; a < 3; a++)
                if (std::abs(place.position[a]) > boxHalf[a] && place.position[a] * velocity.value[a] > 0.0f)   // outside and still leaving
                    velocity.value[a] = -velocity.value[a];
        });
    }
};

void testEntities() {
    std::cout << "---- entities\n";
    Entities entities;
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

    moveSystem(entities, 0.5f);
    check("moveSystem moves a and c, not b", entities.get<Place>(a)->position.x == 0.5f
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

    // the pool, what play does
    EntityPool recipe;
    recipe.reserve = 20;
    recipe.addComponent<CubeSpawner>()->count = 10.0f;
    auto live = recipe.makeLive();
    live->start();
    check("playing fills the copy, not the recipe", live->entities.count() == 10 && recipe.entities.count() == 0);
    check("the copy has the reserved room", live->entities.reserved == 20);
    check("the script is on the copy", live->getComponent<CubeSpawner>()->pool() == live.get());
    std::cout << "----\n";
}

int main() {
    testFiles();
    testFileChanges();
    //testYaml();
    testInputFiles();
    testEntities();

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
    // later a scene holds its pools and loads them from its file. Here we do by hand what it would do
    auto instancedShader = std::make_unique<GLShader>(files, "assets/shaders/instanced.vs", "assets/shaders/basic.fs");
    auto cubeModel = std::make_unique<InstancedModel>(gltf::Load(files, "assets/models/Cube/Cube.gltf"));
    double updateTime = 0.0, drawTime = 0.0;   // ms, smoothed so they can be read

    EntityPool cubes;   // the recipe
    cubes.name = "cubes";
    cubes.transform.position = glm::vec3(0.0f, 0.0f, -45.0f);   // behind the cars
    cubes.reserve = 12000;
    cubes.addComponent<InstancedMesh>()->model = cubeModel.get();
    cubes.addComponent<CubeSpawner>();
    std::unique_ptr<EntityPool> liveCubes;   // only while playing

    input.bind("Gameplay", "MoreCubes", { { "C" } });
    input.bind("Gameplay", "FewerCubes", { { "X" } });
    input.bind("Gameplay", "TryMoreCubes", { { "T" } });
    input.bind("Gameplay", "SleepCubes", { { "Z" } });
    input.bind("Gameplay", "WakeCubes", { { "V" } });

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

        // entities exist only while playing
        if (world.live && !liveCubes) {
            liveCubes = cubes.makeLive();
            liveCubes->start();
        }
        if (!world.live) liveCubes.reset();

        double started = glfwGetTime();
        if (liveCubes) liveCubes->update(world.paused ? 0.0f : dt);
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
        instancedShader->use();
        instancedShader->setMat4("projection", projection);
        instancedShader->setMat4("view", view);
        instancedShader->setInt("texture_diffuse", 0);
        if (liveCubes) liveCubes->draw(glm::mat4(1.0f));
        shader->use();   // the canvas goes on with the normal one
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
        if (liveCubes) {
            const Entities& entities = liveCubes->entities;
            const int asleep = (int)std::count(entities.asleep.begin(), entities.asleep.end(), 1);
            ImGui::Text("%d entities, %d asleep, room for %d", (int)entities.count(), asleep, (int)entities.reserved);
        }
        ImGui::Text("update: %.2f ms", updateTime);
        ImGui::Text("draw: %.2f ms (processor only)", drawTime);
        ImGui::Checkbox("use all threads", &useThreads);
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
    cubeModel.reset();
    instancedShader.reset();
    shader.reset();

    glfwTerminate();
    return 0;
}
