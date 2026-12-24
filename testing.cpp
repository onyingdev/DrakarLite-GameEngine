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
#include "Components/MeshComponent.h"
#include "Components/SpinComponent.h"
#include "Components/HealthComponent.h"

//input testing
#include "Core/InputManager.h"
#include "Core/Services/GLFWKeyboard.h"
#include "Core/Services/GLFWMouse.h"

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

    input.bind("System", "Quit",      { { "Escape" } });
    input.bind("System", "Play",      { { "P" } });
    input.bind("System", "PlugPad",   { { "F1" } });

    input.bind("Gameplay", "Move",    { { "W" }, {  0.0f,  1.0f } });
    input.bind("Gameplay", "Move",    { { "S" }, {  0.0f, -1.0f } });
    input.bind("Gameplay", "Move",    { { "A" }, { -1.0f,  0.0f } });
    input.bind("Gameplay", "Move",    { { "D" }, {  1.0f,  0.0f } });
    input.bind("Gameplay", "Move",    { { "PadLeftX" }, { 1.0f, 0.0f } });
    input.bind("Gameplay", "Move",    { { "PadLeftY" }, { 0.0f, 1.0f } });
    input.bind("Gameplay", "Sprint",  { { "LeftShift" } });
    input.bind("Gameplay", "Jump",    { { "Space" } });
    input.bind("Gameplay", "Jump",    { { "PadSouth" } });
    input.bind("Gameplay", "Turn",    { { "MouseRight", "MouseX" }, { 1.0f, 0.0f } });   // drag
    input.bind("Gameplay", "Turn",    { { "MouseRight", "MouseY" }, { 0.0f, 1.0f } });
    input.bind("Gameplay", "Grow",    { { "MouseWheel" } });
    input.bind("Gameplay", "Reset",   { { "LeftCtrl", "R" } });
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
