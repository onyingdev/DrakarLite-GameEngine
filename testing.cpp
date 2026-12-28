// where new features are tried out before they move into the engine

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <typeindex>
#include <vector>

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

// a number, not an object. The data is in the pools below
struct Entity {
    std::uint32_t index      = 0;
    std::uint32_t generation = 0;   // goes up when the index is used again, so an old Entity is noticed. 0 = no entity

    bool operator==(const Entity&) const = default;
};

// lets EntityWorld remove an entity from every pool without knowing the types
struct IPool {
    virtual ~IPool() = default;
    virtual void remove(std::uint32_t index) = 0;
};

// all the data of one type, packed without holes
template<typename T>
struct Pool : IPool {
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
};

struct EntityWorld {
    std::vector<std::uint32_t> generations;   // the current one of every index
    std::vector<std::uint32_t> freeIndices;   // to use again
    std::vector<Entity> marked;               // destroyed, removed at the next flush
    std::map<std::type_index, std::unique_ptr<IPool>> pools;   // one per data type, made when first used

    template<typename T>
    Pool<T>& pool() {
        std::unique_ptr<IPool>& found = pools[std::type_index(typeid(T))];
        if (!found) found = std::make_unique<Pool<T>>();
        return static_cast<Pool<T>&>(*found);
    }

    bool alive(Entity entity) const {
        return entity.index < generations.size() && generations[entity.index] == entity.generation;
    }

    int count() const { return (int)(generations.size() - freeIndices.size()); }

    Entity create() {
        if (freeIndices.empty()) {
            generations.push_back(1);
            return { (std::uint32_t)generations.size() - 1, 1 };
        }
        const std::uint32_t index = freeIndices.back();
        freeIndices.pop_back();
        return { index, generations[index] };
    }

    // only marks it: it stays until flush, so this is safe inside each
    void destroy(Entity entity) { marked.push_back(entity); }

    // really removes the marked ones. Once per frame, after the systems
    void flush() {
        for (Entity entity : marked) {
            if (!alive(entity)) continue;   // marked twice
            for (auto& [type, pool] : pools) pool->remove(entity.index);
            generations[entity.index]++;
            freeIndices.push_back(entity.index);
        }
        marked.clear();
    }

    // adding a type it already has replaces the value
    // don't add or remove inside each: the pools would change while we go through them
    template<typename T>
    void add(Entity entity, const T& value) { if (alive(entity)) pool<T>().set(entity, value); }

    template<typename T>
    void remove(Entity entity) { if (alive(entity)) pool<T>().remove(entity.index); }

    // null if it has none. Don't keep the pointer: the next add or remove can move the data
    template<typename T>
    T* get(Entity entity) { return alive(entity) ? pool<T>().find(entity.index) : nullptr; }

    // calls the function for every entity that has all these types. Fastest with the rarest type first
    //   entities.each<Velocity, Place>([&](Entity entity, Velocity& velocity, Place& place) { ... });
    template<typename First, typename... Others, typename Function>
    void each(Function function) {
        // this inner function only gives the pools a name, so they are looked up once and not per entity
        [&](Pool<First>& first, Pool<Others>&... others) {
            for (std::size_t i = 0; i < first.values.size(); i++) {
                const Entity entity = first.owners[i];
                if ((others.find(entity.index) && ...))
                    function(entity, first.values[i], *others.find(entity.index)...);
            }
        }(pool<First>(), pool<Others>()...);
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

// always in the world: entities have no parent
struct Place {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};   // not angles like Transform3D: nobody types these in, and it's faster
    glm::vec3 scale{1.0f};
};
struct Velocity { glm::vec3 value{0.0f}; };                            // units per second
struct Spin     { glm::vec3 axis{0.0f, 1.0f, 0.0f}; float speed = 0.0f; };   // degrees per second. axis has length 1
struct Model    { const InstancedModel* model = nullptr; };            // shared, the entity doesn't own it

// ---------------- entities: the systems

void moveSystem(EntityWorld& entities, float dt) {
    entities.each<Velocity, Place>([&](Entity, Velocity& velocity, Place& place) {
        place.position += velocity.value * dt;
    });
}

void spinSystem(EntityWorld& entities, float dt) {
    entities.each<Spin, Place>([&](Entity, Spin& spin, Place& place) {
        place.rotation = glm::normalize(glm::angleAxis(glm::radians(spin.speed * dt), spin.axis) * place.rotation);
    });
}

// one list of matrices per model, then one draw call per model
void drawSystem(EntityWorld& entities) {
    std::map<const InstancedModel*, std::vector<glm::mat4>> lists;
    entities.each<Model, Place>([&](Entity, Model& model, Place& place) {
        glm::mat4 matrix = glm::translate(glm::mat4(1.0f), place.position) * glm::mat4_cast(place.rotation);
        lists[model.model].push_back(glm::scale(matrix, place.scale));
    });
    for (const auto& [model, matrices] : lists)
        if (model) model->draw(matrices);
}

// ---------------- entities: the demo

// the cubes fly around in this box, behind the cars
const glm::vec3 boxMiddle(0.0f, 0.0f, -45.0f);
const glm::vec3 boxHalf(35.0f, 20.0f, 25.0f);

void spawnCubes(EntityWorld& entities, const InstancedModel* model, int amount) {
    static std::mt19937 random;   // the same cubes on every run
    std::uniform_real_distribution<float> range(-1.0f, 1.0f);

    for (int i = 0; i < amount; i++) {
        // one line each: inside glm::vec3( , , ) the compiler may pick the order, so Windows and Linux could differ
        glm::vec3 position, velocity, axis;
        for (int a = 0; a < 3; a++) position[a] = boxMiddle[a] + range(random) * boxHalf[a];
        for (int a = 0; a < 3; a++) velocity[a] = range(random) * 5.0f;
        for (int a = 0; a < 3; a++) axis[a]     = range(random);
        axis.y += 2.0f;   // never zero, so it can be normalized

        const Entity cube = entities.create();
        entities.add(cube, Place{ .position = position, .scale = glm::vec3(0.2f) });
        entities.add(cube, Velocity{ velocity });
        entities.add(cube, Model{ model });
        if (i % 2 == 0) entities.add(cube, Spin{ glm::normalize(axis), 90.0f });   // only half of them spin
    }
}

// turns around at the walls of the box
void bounceSystem(EntityWorld& entities) {
    entities.each<Velocity, Place>([&](Entity, Velocity& velocity, Place& place) {
        const glm::vec3 fromMiddle = place.position - boxMiddle;
        for (int a = 0; a < 3; a++)
            if (std::abs(fromMiddle[a]) > boxHalf[a] && fromMiddle[a] * velocity.value[a] > 0.0f)   // outside and still leaving
                velocity.value[a] = -velocity.value[a];
    });
}

void testEntities() {
    std::cout << "---- entities\n";
    EntityWorld entities;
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
    check("the list has no hole", entities.pool<Place>().values.size() == 2 && entities.pool<Velocity>().values.size() == 1);
    check("the others kept their data", entities.get<Place>(b)->position.x == 1.0f && entities.get<Place>(c)->position.x == 3.0f);

    const Entity d = entities.create();
    entities.add(d, Place{});
    check("the number is used again", d.index == a.index && d.generation != a.generation);
    check("the old Entity doesn't reach the new one", !entities.get<Place>(a) && entities.get<Place>(d));

    entities.remove<Velocity>(c);
    check("remove takes only that type", !entities.get<Velocity>(c) && entities.get<Place>(c));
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
    // later World holds the entities, and a CubeSpawner component makes the cubes
    EntityWorld entities;
    auto instancedShader = std::make_unique<GLShader>(files, "assets/shaders/instanced.vs", "assets/shaders/basic.fs");
    auto cubeModel = std::make_unique<InstancedModel>(gltf::Load(files, "assets/models/Cube/Cube.gltf"));
    bool wasPlaying = false;
    double systemsTime = 0.0, drawTime = 0.0;   // ms, smoothed so they can be read

    input.bind("Gameplay", "MoreCubes", { { "C" } });
    input.bind("Gameplay", "FewerCubes", { { "X" } });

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
        const bool playing = world.live != nullptr;
        if (playing && !wasPlaying) spawnCubes(entities, cubeModel.get(), 10000);
        if (!playing && wasPlaying) entities = EntityWorld{};
        wasPlaying = playing;

        if (input.pressed("MoreCubes")) spawnCubes(entities, cubeModel.get(), 1000);
        if (input.pressed("FewerCubes")) {
            int left = 1000;
            entities.each<Velocity>([&](Entity cube, Velocity&) { if (left-- > 0) entities.destroy(cube); });
        }

        double started = glfwGetTime();
        const float entityDt = world.paused ? 0.0f : dt;
        moveSystem(entities, entityDt);
        bounceSystem(entities);
        spinSystem(entities, entityDt);
        entities.flush();
        systemsTime += ((glfwGetTime() - started) * 1000.0 - systemsTime) * 0.05;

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
        drawSystem(entities);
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
        ImGui::Text("%d entities", entities.count());
        ImGui::Text("systems: %.2f ms", systemsTime);
        ImGui::Text("draw: %.2f ms (processor only)", drawTime);
        ImGui::Text("while playing: C = 1000 more, X = 1000 fewer");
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
