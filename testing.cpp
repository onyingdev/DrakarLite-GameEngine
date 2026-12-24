// testing draft file. Following learnopenGL tutorial and Main Engine to test features and then decoupled slowly

#include <iostream>
#include <fstream>   // std::ifstream
#include <sstream>   // std::stringstream
#include <string>    // std::string
#include <vector>
#include <stdexcept>
#include <cmath>     // std::sin
#include <unordered_map>
#include <unordered_set>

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
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"
#include "Components/HealthComponent.h"

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}


//  input test 
// devices (what is touched) -> InputManager (what it means) -> the game asks by action name

// our own names for everything a player can touch. No library numbers here
enum class Control {
    // keyboard
    W, A, S, D, P, R, Space, Escape, F1, LeftShift, LeftCtrl,
    // mouse buttons, and how far it moved since the last frame (pixels, up and right are positive)
    MouseLeft, MouseRight, MouseX, MouseY, MouseWheel,
    // gamepad, named by position: South is A on Xbox and Cross on PlayStation
    PadSouth, PadLeftX, PadLeftY
};

// ---------- devices: one struct per device and library. Only the GLFW ones know GLFW

struct IInputDevice {
    virtual ~IInputDevice() = default;
    virtual void  update() = 0;                       // once per frame
    virtual float value(Control control) const = 0;   // buttons 0 or 1, sticks -1..1, mouse movement in pixels. 0 = not touched, or not on this device
    virtual bool  connected() const { return true; }
};

struct GLFWKeyboard : IInputDevice {
    GLFWwindow* window;
    std::unordered_map<Control, float> values;

    const std::vector<std::pair<Control, int>> keys = {
        { Control::W, GLFW_KEY_W }, { Control::A, GLFW_KEY_A }, { Control::S, GLFW_KEY_S }, { Control::D, GLFW_KEY_D },
        { Control::P, GLFW_KEY_P }, { Control::R, GLFW_KEY_R },
        { Control::Space, GLFW_KEY_SPACE }, { Control::Escape, GLFW_KEY_ESCAPE }, { Control::F1, GLFW_KEY_F1 },
        { Control::LeftShift, GLFW_KEY_LEFT_SHIFT }, { Control::LeftCtrl, GLFW_KEY_LEFT_CONTROL },
    };

    GLFWKeyboard(GLFWwindow* w) : window(w) {
        // a tap shorter than one frame still shows as down once, instead of being missed
        glfwSetInputMode(window, GLFW_STICKY_KEYS, GLFW_TRUE);
    }

    void update() override {
        for (const auto& [control, key] : keys)
            values[control] = glfwGetKey(window, key) == GLFW_PRESS ? 1.0f : 0.0f;
    }

    float value(Control control) const override {
        auto found = values.find(control);
        return found != values.end() ? found->second : 0.0f;
    }
};

struct GLFWMouse : IInputDevice {
    GLFWwindow* window;
    std::unordered_map<Control, float> values;
    double lastX = 0.0, lastY = 0.0;
    float  wheel = 0.0f;   // gathered by the callback until the next update

    GLFWMouse(GLFWwindow* w) : window(w) {
        glfwSetInputMode(window, GLFW_STICKY_MOUSE_BUTTONS, GLFW_TRUE);
        glfwGetCursorPos(window, &lastX, &lastY);   // so the first frame isn't a big jump

        // GLFW can't be asked for the wheel, it only tells us when it turns
        glfwSetWindowUserPointer(window, this);
        glfwSetScrollCallback(window, [](GLFWwindow* w, double, double y) {
            static_cast<GLFWMouse*>(glfwGetWindowUserPointer(w))->wheel += (float)y;
        });
    }

    void update() override {
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        values[Control::MouseX] = (float)(x - lastX);
        values[Control::MouseY] = (float)(lastY - y);   // GLFW counts y downwards
        lastX = x;
        lastY = y;

        values[Control::MouseWheel] = wheel;
        wheel = 0.0f;

        values[Control::MouseLeft]  = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT)  == GLFW_PRESS ? 1.0f : 0.0f;
        values[Control::MouseRight] = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS ? 1.0f : 0.0f;
    }

    float value(Control control) const override {
        auto found = values.find(control);
        return found != values.end() ? found->second : 0.0f;
    }
};

// a pretend gamepad with no GLFW in it, to test that any device fits. Turns its stick in a circle while plugged in
struct FakePad : IInputDevice {
    bool  plugged = false;
    float angle   = 0.0f;

    void  update() override { angle += 0.02f; }
    bool  connected() const override { return plugged; }
    float value(Control control) const override {
        if (control == Control::PadLeftX) return std::cos(angle);
        if (control == Control::PadLeftY) return std::sin(angle);
        return 0.0f;
    }
};

// ---------- actions

struct InputBinding {
    std::vector<Control> controls;          // all needed together, usually just one. The last one gives the value
    glm::vec2 direction{1.0f, 0.0f};        // which way it pushes the action
};

struct InputAction {
    std::string group;                      // can be switched on and off together
    std::vector<InputBinding> bindings;     // any of them works
    glm::vec2 value{0.0f};
    bool   down      = false;
    bool   wasDown   = false;               // last frame
    double pressTime = -1000.0;             // when it last went down, for consume
};

struct InputManager {
    std::vector<std::unique_ptr<IInputDevice>> devices;
    std::unordered_map<std::string, InputAction> actions;
    std::unordered_set<std::string> groupsOff;
    std::unordered_set<std::string> warned;   // unknown names already reported
    double now = 0.0;
    double bufferTime = 0.15;                 // seconds a press waits for consume

    // an action has one group: give the same thing in another group its own name
    void bind(const std::string& group, const std::string& name, const InputBinding& binding) {
        actions[name].group = group;
        actions[name].bindings.push_back(binding);
    }

    void setGroup(const std::string& group, bool on) {
        if (on) groupsOff.erase(group);
        else    groupsOff.insert(group);
    }

    // once per frame, after the window has polled its events
    void update(double time) {
        now = time;
        for (const auto& device : devices) device->update();

        for (auto& [name, action] : actions) {
            glm::vec2 push{0.0f};       // keys and sticks
            glm::vec2 distance{0.0f};   // mouse movement

            for (const InputBinding& binding : action.bindings) {
                float value = 0.0f;
                for (Control control : binding.controls) {
                    value = strongest(control);
                    if (value == 0.0f) break;   // one is missing, so the whole binding is
                }

                const Control last = binding.controls.back();
                if (last == Control::MouseX || last == Control::MouseY || last == Control::MouseWheel)
                    distance += value * binding.direction;
                else
                    push += value * binding.direction;
            }

            // W + D together must not be faster than W alone
            if (glm::length(push) > 1.0f) push = glm::normalize(push);

            action.value   = push + distance;
            action.wasDown = action.down;
            action.down    = glm::length(action.value) > 0.5f;   // a stick counts as pressed from half way

            if (action.down && !action.wasDown && !groupsOff.count(action.group))
                action.pressTime = now;
        }
    }

    // ----- what the game asks

    bool held(const std::string& name)     { InputAction* a = find(name); return a && a->down; }
    bool pressed(const std::string& name)  { InputAction* a = find(name); return a && a->down && !a->wasDown; }
    bool released(const std::string& name) { InputAction* a = find(name); return a && !a->down && a->wasDown; }

    glm::vec2 direction(const std::string& name) { InputAction* a = find(name); return a ? a->value : glm::vec2(0.0f); }

    // true once per press, also a moment after it. So a jump pressed just before landing still counts
    bool consume(const std::string& name) {
        InputAction* a = find(name);
        if (!a || now - a->pressTime > bufferTime) return false;
        a->pressTime = -1000.0;
        return true;
    }

    // ----- inside

    // the device pushing this control the hardest wins, unplugged ones don't count
    float strongest(Control control) const {
        float best = 0.0f;
        for (const auto& device : devices) {
            if (!device->connected()) continue;
            const float value = device->value(control);
            if (std::abs(value) > std::abs(best)) best = value;
        }
        return best;
    }

    // null when the action doesn't exist or its group is off
    InputAction* find(const std::string& name) {
        auto found = actions.find(name);
        if (found == actions.end()) {
            if (warned.insert(name).second) std::cerr << "[Input] no action called \"" << name << "\"\n";
            return nullptr;
        }
        return groupsOff.count(found->second.group) ? nullptr : &found->second;
    }
};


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



    // ---------------- scene test: one car scene (the recipe), placed three times
    auto car = std::make_shared<Scene>();
    car->name = "car";

    auto body = std::make_unique<GameItem>();
    body->name = "body";
    body->addComponent<MeshComponent>()->model = model.get();
    body->addComponent<SpinComponent>();
    body->addComponent<HealthComponent>();
    car->gameItems.push_back(std::move(body));

    World world;
    world.root = std::make_shared<Scene>();
    world.root->name = "root";

    auto carA = std::make_unique<GameItem>();
    carA->name = "carA";
    carA->transform.position.x = -2.0f;
    carA->scene = car;
    world.root->gameItems.push_back(std::move(carA));

    auto carB = std::make_unique<GameItem>();
    carB->name = "carB";
    carB->transform.position.x = 2.0f;
    carB->scene = car;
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

    // ---------------- input test
    InputManager input;
    input.devices.push_back(std::make_unique<GLFWKeyboard>(window));
    input.devices.push_back(std::make_unique<GLFWMouse>(window));

    auto fakePad = std::make_unique<FakePad>();
    FakePad* pad = fakePad.get();   // only to plug it in and out below
    input.devices.push_back(std::move(fakePad));

    input.bind("System", "Quit",      { { Control::Escape } });
    input.bind("System", "Play",      { { Control::P } });
    input.bind("System", "PlugPad",   { { Control::F1 } });

    input.bind("Gameplay", "Move",    { { Control::W }, {  0.0f,  1.0f } });
    input.bind("Gameplay", "Move",    { { Control::S }, {  0.0f, -1.0f } });
    input.bind("Gameplay", "Move",    { { Control::A }, { -1.0f,  0.0f } });
    input.bind("Gameplay", "Move",    { { Control::D }, {  1.0f,  0.0f } });
    input.bind("Gameplay", "Move",    { { Control::PadLeftX }, { 1.0f, 0.0f } });
    input.bind("Gameplay", "Move",    { { Control::PadLeftY }, { 0.0f, 1.0f } });
    input.bind("Gameplay", "Sprint",  { { Control::LeftShift } });
    input.bind("Gameplay", "Jump",    { { Control::Space } });
    input.bind("Gameplay", "Jump",    { { Control::PadSouth } });
    input.bind("Gameplay", "Turn",    { { Control::MouseRight, Control::MouseX }, { 1.0f, 0.0f } });   // drag
    input.bind("Gameplay", "Turn",    { { Control::MouseRight, Control::MouseY }, { 0.0f, 1.0f } });
    input.bind("Gameplay", "Grow",    { { Control::MouseWheel } });
    input.bind("Gameplay", "Reset",   { { Control::LeftCtrl, Control::R } });
    input.setGroup("Gameplay", false);   // on while playing

    std::cout << "P = play / stop, ESC = quit. While playing, the right cube:\n"
              << "WASD = move, SHIFT = faster, SPACE = jump, right mouse drag = turn, wheel = size,\n"
              << "CTRL+R = back to the start, F1 = plug the pretend gamepad in / out\n";

    float jumpSpeed = 0.0f;
    float jumpHeight = 0.0f;
    float lastTime  = (float)glfwGetTime();

    while(!glfwWindowShouldClose(window))
    {
        input.update(glfwGetTime());
        if (input.pressed("Quit")) glfwSetWindowShouldClose(window, true);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        shader->use();

        glm::mat4 projection = glm::perspective(glm::radians(45.0f), 800.0f / 600.0f, 0.1f, 100.0f);
        glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 1.0f, 10.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        float time = (float)glfwGetTime();
        float dt   = time - lastTime;
        lastTime   = time;

        if (input.pressed("PlugPad")) {
            pad->plugged = !pad->plugged;
            std::cout << "pretend gamepad " << (pad->plugged ? "plugged in" : "unplugged") << "\n";
        }

        if (input.pressed("Play")) {
            if (world.live) {
                world.stop();
            } else {
                world.play();

                // damage carA only: carB and the recipe must stay at 100
                auto* healthA = world.live->gameItems[0]->scene->gameItems[0]->getComponent<HealthComponent>();
                auto* healthB = world.live->gameItems[1]->scene->gameItems[0]->getComponent<HealthComponent>();
                auto* recipe  = car->gameItems[0]->getComponent<HealthComponent>();
                healthA->health -= 25.0f;
                std::cout << "carA " << healthA->health << ", carB " << healthB->health
                          << ", recipe " << recipe->health << "\n";

                jumpSpeed  = 0.0f;
                jumpHeight = 0.0f;
            }
            input.setGroup("Gameplay", world.live != nullptr);
        }

        if (world.live) {
            world.live->update(dt);   // every car spins, through its own SpinComponent
            world.live->gameItems[0]->transform.position.y = std::sin(time);   // only carA bobs

            // carB is the player. This block becomes a Script later
            Transform3D& player = world.live->gameItems[1]->transform;

            player.position.y -= jumpHeight;   // walk on the ground, the jump is added back below

            const float speed = input.held("Sprint") ? 6.0f : 3.0f;
            const glm::vec2 move = input.direction("Move");
            player.position.x += move.x * speed * dt;
            player.position.z -= move.y * speed * dt;   // forward is -Z

            // no dt here: the mouse already gives a distance, not a speed
            const glm::vec2 turn = input.direction("Turn");
            player.rotation.y += turn.x * 0.5f;
            player.rotation.x -= turn.y * 0.5f;
            player.scale = glm::clamp(player.scale + input.direction("Grow").x * 0.1f, 0.2f, 3.0f);

            if (input.pressed("Reset")) player = Transform3D{ .position = glm::vec3(2.0f, 0.0f, 0.0f) };

            // on the ground: a press from just before landing still counts
            if (jumpHeight <= 0.0f && input.consume("Jump")) jumpSpeed = 5.0f;
            jumpSpeed  -= 12.0f * dt;   // gravity
            jumpHeight += jumpSpeed * dt;
            if (jumpHeight <= 0.0f) {
                jumpHeight = 0.0f;
                jumpSpeed  = 0.0f;
            }
            player.position.y += jumpHeight;
        }

        Scene& scene = world.active();

        shader->setMat4("projection", projection);
        shader->setMat4("view", view);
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
