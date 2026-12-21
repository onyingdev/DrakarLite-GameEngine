// testing draft file. Following learnopenGL tutorial and Main Engine to test features and then decoupled slowly

#include <iostream>
#include <fstream>   // std::ifstream
#include <sstream>   // std::stringstream
#include <string>    // std::string
#include <vector>
#include <stdexcept>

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

    std::vector<std::string> paths = { "assets/shaders/basic.vs", "assets/shaders/basic.fs" };
    std::vector<GLenum> kinds      = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER }; //add more if using more types

    unsigned int shaderProgram = buildProgram(paths, kinds);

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



    while(!glfwWindowShouldClose(window))
    {
        processInput(window);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(shaderProgram);

        //spinning
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), 800.0f / 600.0f, 0.1f, 100.0f);
        glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 1.0f, 3.0f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 modelMatrix = glm::rotate(glm::mat4(1.0f), (float)glfwGetTime(), glm::vec3(0.0f, 1.0f, 0.0f));

        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMatrix));
        glUniform1i(glGetUniformLocation(shaderProgram, "texture_diffuse"), 0);

        model->Draw();

        //draw
        glUseProgram(shaderProgram);
        //glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    //glDeleteVertexArrays(1, &VAO);
    //glDeleteBuffers(1, &VBO);
   // glDeleteBuffers(1, &EBO);
    glDeleteProgram(shaderProgram);

    glfwTerminate();
    return 0;
}
