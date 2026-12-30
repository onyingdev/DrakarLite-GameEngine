// testing draft file. Following learnopenGL tutorial and Main Engine to test features and then decoupled slowly

#include <iostream>
#include <fstream>   // std::ifstream
#include <sstream>   // std::stringstream
#include <string>    // std::string
#include <vector>
#include <stdexcept>
#include <cmath>     // std::sin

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

//gameobject testing
#include "Core/Scene/World.h"
#include "Components/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"
#include "Components/HealthComponent.h"

//input testing
#include "Core/Services/GLFWKeyboard.h"
#include "Core/Services/GLFWMouse.h"

//script testing
#include "Core/engine.h"
#include "Core/Assets/Scripts/PlayControls.h"
#include "Core/Assets/Scripts/ViewportCamera.h"
#include "scripts/FollowScript.h"
#include "scripts/PlayerScript.h"

//file manager testing
#include <algorithm>   // std::replace
#include <cstdint>
#include <filesystem>
#include <map>
#include <set>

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


// ---------------- file manager prototype

// a named folder. "assets/models/x.gltf" is looked for in the source called "assets"
struct FileSource {
    std::string name;
    std::filesystem::path folder;   // where it really is on disk
    bool writable = false;
};

// everything known about one file
struct FileRecord {
    std::filesystem::path disk;     // the real file
    std::uintmax_t size = 0;
    std::filesystem::file_time_type modified;
    int  reads   = 0;               // times it was asked for
    bool missing = true;            // until a scan finds it
    std::set<std::string> uses;     // files it asked for: Cube.gltf -> Cube.bin, textures
};

// every file goes through here, so the records always know about it
struct FileManager {
    std::vector<FileSource> sources;             // the last one added wins, so a mod can replace a file
    std::map<std::string, FileRecord> records;   // "assets/models/x.gltf" -> its record

    // tells the manager where files live. Once per folder when the engine starts, then call scan
    //   files.addSource("assets", "assets", true);   // true = we may change files in it
    //   files.addSource("assets", "mods/snow");      // a mod: its files replace ours, read-only
    void addSource(const std::string& name, const std::string& folder, bool writable = false) {
        sources.push_back({ clean(name), clean(folder), writable });
    }

    // looks through every source and updates the records. After addSource, or when files changed outside the engine
    // write, move and remove already call it
    //   files.scan();
    void scan() {
        for (auto& [path, record] : records) record.missing = true;

        for (const FileSource& source : sources) {
            std::error_code error;
            std::filesystem::recursive_directory_iterator it(source.folder, error), end;
            for (; !error && it != end; it.increment(error)) {
                std::error_code fileError;   // a file can disappear while we look at it
                if (!it->is_regular_file(fileError)) continue;

                const std::string inside = it->path().lexically_relative(source.folder).generic_string();
                FileRecord& record = records[source.name + "/" + inside];
                record.disk     = it->path();
                record.size     = it->file_size(fileError);
                record.modified = it->last_write_time(fileError);
                record.missing  = false;
            }
            if (error) std::cout << "[Files] cannot look in " << source.folder.string() << ": " << error.message() << "\n";
        }

        // forget deleted files, but keep the ones something asked for: those are worth showing
        std::erase_if(records, [](const auto& entry) { return entry.second.missing && entry.second.reads == 0; });
    }

    // loads a whole file into out, text or binary. False when it isn't there, so always check it
    // user = the file that needs this one, leave it out when no file does
    //   std::string text;
    //   if (!files.read("assets/shaders/basic.fs", text)) return;
    //   files.read("assets/models/Cube/Cube.bin", bytes, "assets/models/Cube/Cube.gltf");
    bool read(const std::string& path, std::string& out, const std::string& user = "") {
        const std::string name = clean(path);

        auto asking = records.find(clean(user));
        if (asking != records.end()) asking->second.uses.insert(name);

        if (!records.contains(name)) scan();   // maybe it's new. Only once: after this it has a record

        FileRecord& record = records[name];
        record.reads++;
        if (record.missing) {
            std::cout << "[Files] not found: " << name << "\n";
            return false;
        }

        std::ifstream file(record.disk, std::ios::binary | std::ios::ate);   // ate = start at the end, to know the size
        if (!file) {
            std::cout << "[Files] cannot open: " << name << "\n";
            return false;
        }
        out.resize((size_t)file.tellg());
        file.seekg(0);
        file.read(out.data(), (std::streamsize)out.size());
        return (bool)file;
    }

    // saves a file, new or existing. Makes the folders too. For scenes, settings and save games
    //   files.write("assets/scenes/level1.scene", text);
    // writes a second file first, then swaps it in. So a crash halfway never leaves a broken file
    bool write(const std::string& path, const std::string& bytes) {
        const std::string name = clean(path);
        const std::filesystem::path disk = writePath(name);
        if (disk.empty()) {
            std::cout << "[Files] not allowed to write: " << name << "\n";
            return false;
        }

        std::error_code error;
        std::filesystem::create_directories(disk.parent_path(), error);

        std::filesystem::path temp = disk;
        temp += ".tmp";
        std::ofstream file(temp, std::ios::binary);
        file.write(bytes.data(), (std::streamsize)bytes.size());
        file.close();   // before the swap: Windows can't rename an open file
        if (file) std::filesystem::rename(temp, disk, error);
        if (!file || error) {
            std::cout << "[Files] cannot write: " << name << "\n";
            std::filesystem::remove(temp, error);
            return false;
        }
        scan();
        return true;
    }

    // moves or renames one file. Never replaces another file. For the files panel
    //   files.move("assets/car.png", "assets/textures/car.png");   // move
    //   files.move("assets/car.png", "assets/taxi.png");           // rename
    bool move(const std::string& from, const std::string& to) {
        const std::string oldName = clean(from);
        const std::string newName = clean(to);
        const std::filesystem::path disk = writePath(newName);
        if (!canChange(oldName) || disk.empty()) {
            std::cout << "[Files] not allowed to move: " << oldName << " -> " << newName << "\n";
            return false;
        }

        // on Windows note.txt and Note.txt are the same file, changing only the capitals is fine
        const std::filesystem::path oldDisk = records[oldName].disk;
        std::error_code error;
        const bool taken = exists(newName) || std::filesystem::exists(disk, error);
        if (taken && !std::filesystem::equivalent(oldDisk, disk, error)) {
            std::cout << "[Files] already exists: " << newName << "\n";
            return false;
        }

        std::filesystem::create_directories(disk.parent_path(), error);
        std::filesystem::rename(oldDisk, disk, error);
        if (error) {
            std::cout << "[Files] cannot move: " << oldName << ": " << error.message() << "\n";
            return false;
        }

        // these files still have the old path written inside them
        for (const std::string& user : usedBy(oldName))
            std::cout << "[Files] " << user << " still points to " << oldName << "\n";

        const FileRecord old = records[oldName];
        records.erase(oldName);
        scan();
        records[newName].reads = old.reads;
        records[newName].uses  = old.uses;
        return true;
    }

    // deletes one file, for good. The editor should ask first, and can show usedBy in the question
    //   files.remove("assets/old.png");
    bool remove(const std::string& path) {
        const std::string name = clean(path);
        std::error_code error;
        if (!canChange(name) || !std::filesystem::remove(records[name].disk, error)) {
            std::cout << "[Files] cannot remove: " << name << "\n";
            return false;
        }
        records.erase(name);
        scan();   // an older source can have the same file, then that one is back
        return true;
    }

    // is the file there? Only looks in the records, so it's quick and doesn't count as a read
    //   if (files.exists("user/save1.yaml")) showContinueButton();
    bool exists(const std::string& path) const {
        auto it = records.find(clean(path));
        return it != records.end() && !it->second.missing;
    }

    // what is directly in a folder, to draw a files panel. Folders inside it end with /
    //   for (const std::string& path : files.list("assets/models")) ...   // "assets/models/Cube/"
    std::vector<std::string> list(const std::string& folder) const {
        std::string start = clean(folder);
        if (!start.ends_with("/")) start += "/";

        std::vector<std::string> found;
        for (const auto& [path, record] : records) {
            if (record.missing || !path.starts_with(start)) continue;
            const size_t slash = path.find('/', start.size());
            const std::string child = slash == std::string::npos ? path : path.substr(0, slash + 1);
            if (found.empty() || found.back() != child) found.push_back(child);   // records are sorted, repeats sit together
        }
        return found;
    }

    // which files need this one, to warn before a move or remove. Only knows files read since the start
    //   files.usedBy("assets/models/Cube/Cube.bin");   // { "assets/models/Cube/Cube.gltf" }
    std::vector<std::string> usedBy(const std::string& path) const {
        const std::string name = clean(path);
        std::vector<std::string> found;
        for (const auto& [user, record] : records)
            if (record.uses.contains(name)) found.push_back(user);
        return found;
    }

    // ----- inside, only the functions above need these

    // where a file goes on disk. Empty when no writable source has that name, so ../ can't leave the folder
    //   writePath("assets/a.png")   // the real path, ready to open
    std::filesystem::path writePath(const std::string& name) const {
        for (size_t i = sources.size(); i-- > 0; ) {   // the last one added wins
            const std::string start = sources[i].name + "/";
            if (sources[i].writable && name.starts_with(start) && name.size() > start.size())
                return sources[i].folder.generic_string() + "/" + name.substr(start.size());
        }
        return {};
    }

    // asked by move and remove before they touch anything
    // false for a missing file, and for one that comes from a read-only source like a mod
    bool canChange(const std::string& name) const {
        std::error_code error;
        return exists(name) && std::filesystem::equivalent(records.at(name).disk, writePath(name), error);
    }

    // Windows accepts / and \, Linux only /. So everything becomes / before it's looked up or opened
    // every function calls it first, so callers can write a path either way
    // one spelling per file: "assets\\models/../x.png" -> "assets/x.png"
    static std::string clean(const std::string& path) {
        std::string s = path;
        std::replace(s.begin(), s.end(), '\\', '/');   // Linux doesn't see \ as a separator
        return std::filesystem::path(s).lexically_normal().generic_string();
    }
};

void check(const std::string& what, bool ok) {
    std::cout << (ok ? "  ok      " : "  FAILED  ") << what << "\n";
}

// reads the Cube's files the way the loader will. The real loader and shader still open files themselves until the split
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

    // read the .gltf, then every file it names
    std::string text;
    check("reads the .gltf", files.read(cube, text));
    size_t at = 0;
    while ((at = text.find("\"uri\"", at)) != std::string::npos) {
        const size_t start = text.find('"', at + 5) + 1;
        const size_t end   = text.find('"', start);
        files.read("assets/models/Cube/" + text.substr(start, end - start), bytes, cube);
        at = end;
    }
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
    //TODO: we need to improve this path and variables. A better architecture would be a global VFS
    //a VFS that you call file_name.type and it returns it. Not matter where it is (as long as the folder is registered), 
    //no need for writing path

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

    ModelData data = gltf::Load("assets/models/Cube/Cube.gltf");
    auto model = std::make_unique<GLModel>(data);


// -------------------- shaders

    // std::vector<std::string> paths = { "assets/shaders/basic.vs", "assets/shaders/basic.fs" };
    // std::vector<GLenum> kinds      = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER }; //add more if using more types

    // unsigned int shaderProgram = buildProgram(paths, kinds);

    auto shader = std::make_unique<GLShader>("assets/shaders/basic.vs", "assets/shaders/basic.fs");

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



    // scripts reach the input and the world through the engine. init() isn't called, so it opens no window
    Engine engine;
    World& world = engine.world();
    InputManager& input = engine.input();

    // ---------------- scene test: one car scene (the recipe), placed three times
    auto car = std::make_shared<Scene>();
    car->name = "car";

    auto body = std::make_unique<GameItem>();
    body->name = "body";
    body->addComponent<MeshComponent>()->model = model.get();
    body->addComponent<SpinComponent>();
    body->addComponent<HealthComponent>();
    car->gameItems.push_back(std::move(body));

    world.root = std::make_shared<Scene>();
    world.root->name = "root";

    // the game's camera, used while playing
    auto camera = std::make_unique<GameItem>();
    camera->name = "camera";
    camera->transform.position = glm::vec3(0.0f, 1.0f, 10.0f);
    camera->transform.rotation.x = -5.7f;   // slightly down, towards the middle
    camera->addComponent<CameraComponent>()->main = true;
    world.root->gameItems.push_back(std::move(camera));

    auto carA = std::make_unique<GameItem>();
    carA->name = "carA";
    carA->transform.position.x = -2.0f;
    carA->scene = car;
    carA->addComponent<FollowScript>()->target = "carB";
    world.root->gameItems.push_back(std::move(carA));

    auto carB = std::make_unique<GameItem>();
    carB->name = "carB";
    carB->transform.position.x = 2.0f;
    carB->scene = car;
    carB->addComponent<PlayerScript>();
    world.root->gameItems.push_back(std::move(carB));

    // the same car again, this time in a box on the window
    auto carBox = std::make_unique<CanvasItem>();
    carBox->name = "carBox";
    carBox->transform.position = glm::vec2(0.53f, 0.53f);
    carBox->transform.size = glm::vec2(200.0f);
    carBox->scene = car;
    world.root->canvasItems.push_back(std::move(carBox));

    // a canvas item with a 3D component directly on it, no scene needed
    auto meshBox = std::make_unique<CanvasItem>();
    meshBox->name = "meshBox";
    meshBox->transform.position = glm::vec2(0.02f, 0.03f);   // top-left corner
    meshBox->transform.size = glm::vec2(150.0f);
    meshBox->addComponent<MeshComponent>()->model = model.get();
    world.root->canvasItems.push_back(std::move(meshBox));

    // the engine scripts sit on items too, in their own scene
    auto playControls = std::make_unique<GameItem>();
    playControls->name = "playControls";
    playControls->addComponent<PlayControls>();

    // the editor's camera, used while stopped. Starts at the same place as the game's
    auto viewport = std::make_unique<GameItem>();
    viewport->name = "viewport";
    viewport->transform.position = glm::vec3(0.0f, 1.0f, 10.0f);
    viewport->transform.rotation.x = -5.7f;
    viewport->addComponent<CameraComponent>();
    viewport->addComponent<ViewportCamera>();

    world.tools = std::make_shared<Scene>();
    world.tools->name = "tools";
    world.tools->gameItems.push_back(std::move(playControls));
    world.tools->gameItems.push_back(std::move(viewport));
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

        // on play, damage carA only: carB and the recipe must stay at 100
        if (input.pressed("Play") && world.live) {
            auto* healthA = world.live->find("carA")->scene->find("body")->getComponent<HealthComponent>();
            auto* healthB = world.live->find("carB")->scene->find("body")->getComponent<HealthComponent>();
            auto* recipe  = car->find("body")->getComponent<HealthComponent>();
            healthA->health -= 25.0f;
            std::cout << "carA " << healthA->health << ", carB " << healthB->health
                      << ", recipe " << recipe->health << "\n";
        }

        Scene& scene = world.active();

        // playing: the game's camera. Stopped: the editor's
        const FoundCamera eye = findCamera(world.live ? *world.live : *world.tools);
        shader->setMat4("projection", eye.camera->projection(800.0f / 600.0f));
        shader->setMat4("view", eye.camera->view(eye.world));
        shader->setInt("texture_diffuse", 0);

        for (const auto& item : scene.gameItems)
            item->draw(glm::mat4(1.0f), *shader);

        // canvas goes last, on top of the world. Each box is a small window with its own camera
        // for now only the 3D items of top-level boxes: 2D items need a 2D shader
        int windowWidth, windowHeight;
        glfwGetFramebufferSize(window, &windowWidth, &windowHeight);

        for (const auto& item : scene.canvasItems) {
            int w = (int)item->transform.size.x;
            int h = (int)item->transform.size.y;
            int x = (int)(item->transform.position.x * windowWidth);
            int y = windowHeight - (int)(item->transform.position.y * windowHeight) - h;   // OpenGL counts y from the bottom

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

            for (const auto& component : item->components)
                component->draw(glm::mat4(1.0f), *shader);

            if (item->scene) {
                for (const auto& child : item->scene->gameItems)
                    child->draw(glm::mat4(1.0f), *shader);
            }
        }

        // back to the full window for the next frame
        glViewport(0, 0, windowWidth, windowHeight);
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    //glDeleteVertexArrays(1, &VAO);
    //glDeleteBuffers(1, &VBO);
   // glDeleteBuffers(1, &EBO);
    model.reset(); //cleaning model data
    shader.reset();

    glfwTerminate();
    return 0;
}
