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

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}


void processInput(GLFWwindow *window)
{
    if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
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

// ------------------------------ GameObject proposal (testing with plain structs)
// Root scene -> items -> nested scenes. A nested scene is a link to its source, not a copy.

struct Transform3D {
    glm::vec3 position{0.0f};   // relative to the parent
    glm::vec3 rotation{0.0f};   // degrees
    glm::vec3 scale{1.0f};

    glm::mat4 matrix() const {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
        m = glm::rotate(m, glm::radians(rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
        m = glm::rotate(m, glm::radians(rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
        m = glm::rotate(m, glm::radians(rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
        return glm::scale(m, scale);
    }
};

struct Transform2D {
    glm::vec2 position{0.0f};   // top-left corner, 0..1 of the parent's box (the window if no parent)
    glm::vec2 size{100.0f};     // pixels, so shapes don't stretch with the window
    float rotation = 0.0f;      // degrees
};

// base of every component. draw does nothing here, the types that show something override it
struct Component {
    virtual ~Component() = default;

    // world = where to draw. The item passes it in, so the same component works on a GameItem and a CanvasItem
    virtual void draw(const glm::mat4& /*world*/, GLShader& /*shader*/) const {}
};

struct MeshComponent : Component {
    const GLModel* model = nullptr;   // shared and locked, the component doesn't own it

    void draw(const glm::mat4& world, GLShader& shader) const override {
        if (!model) return;
        shader.setMat4("model", world);
        model->Draw();
    }
};

struct Scene;

// what GameItem and CanvasItem have in common. Items own their components, so they can be moved but not copied
struct Item {
    std::string name;
    std::vector<std::unique_ptr<Component>> components;
    std::shared_ptr<Scene> scene;   // nested scene, shared by everyone who points to it
};

struct GameItem : Item {
    Transform3D transform;          // built in
    std::vector<GameItem> children;
};

// placed on the window, but what it shows can be 3D
struct CanvasItem : Item {
    Transform2D transform;          // built in
    std::vector<CanvasItem> children;
};

struct Scene {
    std::string name;
    std::vector<GameItem> gameItems;
    std::vector<CanvasItem> canvasItems;
};

// one per running game. The root is a normal scene, it's the root only because the world points to it
struct World {
    std::shared_ptr<Scene> root;
};

// TODO: a scene that contains itself would never stop drawing, refuse it when adding
void drawItem(const GameItem& item, const glm::mat4& parent, GLShader& shader)
{
    glm::mat4 world = parent * item.transform.matrix();

    for (const auto& component : item.components)
        component->draw(world, shader);

    for (const GameItem& child : item.children)
        drawItem(child, world, shader);

    if (item.scene) {
        for (const GameItem& child : item.scene->gameItems)
            drawItem(child, world, shader);
    }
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



    // ---------------- scene test: one car scene, placed twice
    auto car = std::make_shared<Scene>();
    car->name = "car";

    GameItem body;
    body.name = "body";
    auto bodyMesh = std::make_unique<MeshComponent>();
    bodyMesh->model = model.get();
    body.components.push_back(std::move(bodyMesh));
    car->gameItems.push_back(std::move(body));

    World world;
    world.root = std::make_shared<Scene>();
    world.root->name = "root";

    GameItem carA;
    carA.name = "carA";
    carA.transform.position.x = -2.0f;
    carA.scene = car;
    world.root->gameItems.push_back(std::move(carA));

    GameItem carB;
    carB.name = "carB";
    carB.transform.position.x = 2.0f;
    carB.scene = car;
    world.root->gameItems.push_back(std::move(carB));

    // the same car again, this time in a box on the window
    CanvasItem carBox;
    carBox.name = "carBox";
    carBox.transform.position = glm::vec2(0.53f, 0.53f);   // top-right corner
    carBox.transform.size = glm::vec2(200.0f);
    carBox.scene = car;
    world.root->canvasItems.push_back(std::move(carBox));

    // a canvas item with a 3D component directly on it, no scene needed
    CanvasItem meshBox;
    meshBox.name = "meshBox";
    meshBox.transform.position = glm::vec2(0.02f, 0.03f);   // top-left corner
    meshBox.transform.size = glm::vec2(150.0f);
    auto boxMesh = std::make_unique<MeshComponent>();
    boxMesh->model = model.get();
    meshBox.components.push_back(std::move(boxMesh));
    world.root->canvasItems.push_back(std::move(meshBox));


    while(!glfwWindowShouldClose(window))
    {
        processInput(window);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        shader->use();

        glm::mat4 projection = glm::perspective(glm::radians(45.0f), 800.0f / 600.0f, 0.1f, 100.0f);
        glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 1.0f, 10.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        float time = (float)glfwGetTime();
        car->gameItems[0].transform.rotation.y = time * 50.0f;     // edit the source: both cars spin
        world.root->gameItems[0].transform.position.y = std::sin(time);   // edit one placement: only carA bobs


        shader->setMat4("projection", projection);
        shader->setMat4("view", view);
        shader->setInt("texture_diffuse", 0);

        for (const GameItem& item : world.root->gameItems)
            drawItem(item, glm::mat4(1.0f), *shader);

        // canvas goes last, on top of the world. Each box is a small window with its own camera
        // for now only the 3D items of top-level boxes: 2D items need a 2D shader
        int windowWidth, windowHeight;
        glfwGetFramebufferSize(window, &windowWidth, &windowHeight);

        for (const CanvasItem& item : world.root->canvasItems) {
            int w = (int)item.transform.size.x;
            int h = (int)item.transform.size.y;
            int x = (int)(item.transform.position.x * windowWidth);
            int y = windowHeight - (int)(item.transform.position.y * windowHeight) - h;   // OpenGL counts y from the bottom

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

            for (const auto& component : item.components)
                component->draw(glm::mat4(1.0f), *shader);

            if (item.scene) {
                for (const GameItem& child : item.scene->gameItems)
                    drawItem(child, glm::mat4(1.0f), *shader);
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
