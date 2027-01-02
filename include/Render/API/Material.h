#pragma once

#include <map>
#include <memory>
#include <string>
#include <variant>
#include <glm/glm.hpp>
#include "Core/FileManager.h"
#include "Render/API/IShader.h"
#include "Render/API/RenderSettings.h"

// a value for a shader's uniform. Numbers are floats, so write 0.5f and not 0.5
using ShaderValue  = std::variant<bool, float, glm::vec2, glm::vec3, glm::vec4>;
using ShaderValues = std::map<std::string, ShaderValue>;   // by the uniform's name

// how a mesh looks, from a .mat file. Every mesh that names the same file shares it. Check docs/material.md
struct Material {
    std::string shader  = "lit";                  // a name from app/Render/shaders.yaml
    std::string shading = "lambert";              // or toon or unlit, only for lit
    std::map<std::string, std::string> pieces;    // "vertex", "geometry" and "fragment": files that change a part of lit
    ShaderValues values;
    std::map<std::string, unsigned int> textures; // by the sampler2D's name, the id on the graphics card
    IShader* program = nullptr;                   // null = it has a mistake, then the mesh is drawn with the normal shader
};

// what every shader knows about the frame. Has to match assets/shaders/lib/frame.glsl, in the same order
struct FrameValues {
    glm::mat4 view{1.0f};
    glm::mat4 projection{1.0f};
    glm::vec3 cameraPosition{0.0f};
    float     time = 0.0f;
    glm::vec3 toLight{0.4f, 1.0f, 0.6f};
    float     ambient = 0.35f;
    float     gamma   = 2.2f;
    float     unused[3] = {};
};

// loads materials and builds their shaders. A mistake never stops the engine: it says what is wrong and that material isn't used
struct Materials {
    FileManager& files;
    std::map<std::string, std::map<std::string, std::string>> shaders;   // from shaders.yaml: name, then stage and file
    std::map<std::string, std::unique_ptr<Material>> loaded;             // by path. Null = couldn't be read
    std::map<std::string, std::unique_ptr<IShader>> programs;
    std::map<std::string, unsigned int> images;                          // by path, the textures of all materials
    TextureFilter textureFilter = TextureFilter::Trilinear;              // for the images loaded from now on. The engine sets it from the settings
    unsigned int frameBuffer = 0;

    explicit Materials(FileManager& files);

    // adds the shaders in the file to the list. Before the first material is loaded
    //   materials.loadShaders("render/shaders.yaml");
    void loadShaders(const std::string& path);

    // null if the file can't be read. user = the file that asks for it, so files.usedBy knows
    //   mesh->material = materials.load("assets/materials/sway.mat");
    const Material* load(const std::string& file, const std::string& user = "");

    // the shader for a material, built the first time. Null if it has a mistake
    //   IShader* normal = materials.program(Material{});
    IShader* program(const Material& material);

    // for every shader at once, before drawing through a camera
    void setFrame(const FrameValues& values);

    void clear();   // before the window closes, the shaders live on the graphics card
};
