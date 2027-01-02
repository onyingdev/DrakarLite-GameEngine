#include "Render/API/Material.h"

#include <cctype>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>
#include <ryml.hpp>
#include <stb_image.h>
#include "Core/Yaml.h"
#include "Render/GL/GLmodel.h"
#include "Render/GL/GLShader.h"

static const std::pair<std::string, GLenum> stageKinds[] = {
    { "vertex",   GL_VERTEX_SHADER },
    { "geometry", GL_GEOMETRY_SHADER },
    { "fragment", GL_FRAGMENT_SHADER },
};

static bool isStage(const std::string& name) {
    return name == "vertex" || name == "geometry" || name == "fragment";
}

static std::string text(ryml::csubstr s) {
    return s.len > 0 ? std::string(s.str, s.len) : "";
}

// 1.5, [1, 2], [1, 2, 3], [1, 2, 3, 4], true or false
static bool readValue(ryml::ConstNodeRef node, ShaderValue& out) {
    std::vector<std::string> words;
    if (node.has_val()) words.push_back(text(node.val()));
    if (node.is_seq())
        for (ryml::ConstNodeRef child : node.children()) words.push_back(child.has_val() ? text(child.val()) : "");

    if (node.has_val() && (words[0] == "true" || words[0] == "false")) {
        out = words[0] == "true";
        return true;
    }

    std::vector<float> n;
    for (const std::string& word : words) {
        std::istringstream in(word);
        float number;
        if (!(in >> number) || !(in >> std::ws).eof()) return false;
        n.push_back(number);
    }
    if      (n.size() == 1) out = n[0];
    else if (n.size() == 2) out = glm::vec2(n[0], n[1]);
    else if (n.size() == 3) out = glm::vec3(n[0], n[1], n[2]);
    else if (n.size() == 4) out = glm::vec4(n[0], n[1], n[2], n[3]);
    else return false;
    return true;
}

struct StageText {
    FileManager& files;
    std::string defines;
    std::string piece;
    std::vector<std::string> names;
    std::string code;
};

static bool addFile(StageText& stage, const std::string& file, const std::string& user) {
    const std::string path = FileManager::clean(file);
    for (const std::string& name : stage.names)
        if (name == path) return true;
    const std::string number = std::to_string(stage.names.size());
    stage.names.push_back(path);

    std::string bytes;
    if (!stage.files.read(path, bytes, user)) return false;

    if (number != "0") stage.code += "#line 1 " + number + "\n";
    std::istringstream in(bytes);
    std::string line;
    for (int row = 1; std::getline(in, line); row++) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string next = "#line " + std::to_string(row + 1) + " " + number + "\n";

        if (line.starts_with("#version")) {
            stage.code += line + "\n" + stage.defines + next;
        } else if (line.starts_with("#include")) {
            const size_t first = line.find('"');
            const size_t last  = line.rfind('"');
            if (first == last) {
                std::cerr << "[Materials] " << path << " line " << row << ": write it like #include \"assets/shaders/lib/frame.glsl\"\n";
                return false;
            }
            if (!addFile(stage, line.substr(first + 1, last - first - 1), path)) return false;
            stage.code += next;
        } else if (line.starts_with("#piece")) {
            if (!stage.piece.empty() && !addFile(stage, stage.piece, path)) return false;
            stage.code += next;
        } else {
            stage.code += line + "\n";
        }
    }
    return true;
}

Materials::Materials(FileManager& f) : files(f) {
    shaders["lit"] = { { "vertex", "assets/shaders/basic.vs" }, { "fragment", "assets/shaders/basic.fs" } };
}

void Materials::loadShaders(const std::string& path) {
    ryml::Tree tree;
    if (!loadYaml(files, path, tree)) return;

    ryml::ConstNodeRef root = tree.crootref();
    if (!root.is_map()) {
        std::cerr << "[Materials] " << path << ": expected names with files under them\n";
        return;
    }
    for (ryml::ConstNodeRef entry : root.children()) {
        const std::string name = text(entry.key());
        std::map<std::string, std::string> stages;
        if (entry.is_map()) {
            for (ryml::ConstNodeRef line : entry.children()) {
                const std::string stage = text(line.key());
                const std::string file  = line.has_val() ? text(line.val()) : "";
                if (isStage(stage) && !file.empty()) stages[stage] = file;
                else std::cerr << "[Materials] " << path << ", " << name << ": can't use \"" << stage << ": " << file << "\"\n";
            }
        }
        if (stages.contains("vertex") && stages.contains("fragment")) shaders[name] = stages;
        else std::cerr << "[Materials] " << path << ", " << name << ": needs a vertex and a fragment file, left out\n";
    }
}

const Material* Materials::load(const std::string& file, const std::string& user) {
    const std::string path = FileManager::clean(file);
    if (!user.empty()) files.records[user].uses.insert(path);
    if (loaded.contains(path)) return loaded[path].get();
    loaded[path] = nullptr;

    ryml::Tree tree;
    if (!loadYaml(files, path, tree)) return nullptr;
    ryml::ConstNodeRef root = tree.crootref();
    if (!root.is_map()) {
        std::cerr << "[Materials] " << path << ": expected lines like \"fragment: assets/shaders/pulse.glsl\"\n";
        return nullptr;
    }

    auto material = std::make_unique<Material>();
    for (ryml::ConstNodeRef line : root.children()) {
        const std::string name  = text(line.key());
        const std::string value = line.has_val() ? text(line.val()) : "";

        if (isStage(name) && !value.empty()) {
            material->pieces[name] = value;
            files.records[path].uses.insert(FileManager::clean(value));
        } else if (name == "shader" && !value.empty()) {
            material->shader = value;
        } else if (name == "shading" && (value == "lambert" || value == "toon" || value == "unlit")) {
            material->shading = value;
        } else if (name == "values" && line.is_map()) {
            for (ryml::ConstNodeRef one : line.children()) {
                ShaderValue number;
                if (readValue(one, number)) material->values[text(one.key())] = number;
                else std::cerr << "[Materials] " << path << ": " << text(one.key()) << " must be true, false, a number or a list of 2 to 4 numbers\n";
            }
        } else if (name == "textures" && line.is_map()) {
            for (ryml::ConstNodeRef one : line.children()) {
                const std::string image = one.has_val() ? FileManager::clean(text(one.val())) : "";
                if (image.empty()) {
                    std::cerr << "[Materials] " << path << ": " << text(one.key()) << " must be an image file\n";
                    continue;
                }
                files.records[path].uses.insert(image);
                if (!images.contains(image)) {
                    TextureData picture;
                    std::string bytes;
                    if (files.read(image, bytes, path)) {
                        int channelsInFile = 0;
                        unsigned char* pixels = stbi_load_from_memory((const unsigned char*)bytes.data(), (int)bytes.size(),
                                                                      &picture.width, &picture.height, &channelsInFile, 4);
                        if (pixels) {
                            picture.channels = 4;
                            picture.pixels.assign(pixels, pixels + (size_t)picture.width * picture.height * 4);
                            stbi_image_free(pixels);
                        } else {
                            std::cerr << "[Materials] " << image << ": can't read this image, " << stbi_failure_reason() << "\n";
                        }
                    }
                    images[image] = uploadTexture(picture, textureFilter);
                }
                material->textures[text(one.key())] = images[image];
            }
        } else {
            std::cerr << "[Materials] " << path << ": can't use \"" << name << ": " << value << "\"\n";
        }
    }
    if (material->shader != "lit" && (!material->pieces.empty() || material->shading != "lambert"))
        std::cerr << "[Materials] " << path << ": vertex, geometry, fragment and shading are for lit, a complete shader may not use them\n";

    material->program = program(*material);
    if (!material->program) std::cerr << "[Materials] " << path << ": drawn with the normal shader, see the messages above\n";
    else {
        for (const auto& [name, value] : material->values)
            if (!material->program->has(name)) std::cerr << "[Materials] " << path << ": the shader doesn't use " << name << "\n";
        for (const auto& [name, texture] : material->textures)
            if (!material->program->has(name)) std::cerr << "[Materials] " << path << ": the shader doesn't use " << name << "\n";
    }

    loaded[path] = std::move(material);
    return loaded[path].get();
}

IShader* Materials::program(const Material& material) {
    std::string key = material.shader + " " + material.shading;
    for (const auto& [stage, file] : material.pieces) key += " " + stage + "=" + file;
    if (programs.contains(key)) return programs[key].get();
    programs[key] = nullptr;

    if (!shaders.contains(material.shader)) {
        std::cerr << "[Materials] there is no shader called \"" << material.shader << "\" in shaders.yaml\n";
        return nullptr;
    }
    std::map<std::string, std::string> stages = shaders[material.shader];
    if (material.pieces.contains("geometry") && !stages.contains("geometry"))
        stages["geometry"] = "assets/shaders/basic.gs";

    std::vector<ShaderStage> ready;
    for (const auto& [name, kind] : stageKinds) {
        if (!stages.contains(name)) continue;

        std::string capitals = name;
        for (char& letter : capitals) letter = (char)std::toupper((unsigned char)letter);

        StageText stage{ files, "", "", {}, "" };
        if (material.shading == "toon")  stage.defines += "#define SHADING_TOON\n";
        if (material.shading == "unlit") stage.defines += "#define SHADING_UNLIT\n";
        if (material.pieces.contains(name)) {
            stage.defines += "#define " + capitals + "_PIECE\n";
            stage.piece = material.pieces.at(name);
        }
        if (!addFile(stage, stages[name], "")) return nullptr;

        std::string title = name;
        for (size_t i = 0; i < stage.names.size(); i++) title += ", " + std::to_string(i) + " = " + stage.names[i];
        ready.push_back({ kind, title, stage.code });
    }

    try {
        programs[key] = std::make_unique<GLShader>(ready);
    } catch (const std::exception& error) {
        std::cerr << error.what() << "\n";
    }
    return programs[key].get();
}

void Materials::setFrame(const FrameValues& values) {
    if (!frameBuffer) glGenBuffers(1, &frameBuffer);
    glBindBuffer(GL_UNIFORM_BUFFER, frameBuffer);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(values), &values, GL_STREAM_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, frameBuffer);
}

void Materials::clear() {
    loaded.clear();
    programs.clear();
    for (const auto& [path, texture] : images) glDeleteTextures(1, &texture);
    images.clear();
    if (frameBuffer) glDeleteBuffers(1, &frameBuffer);
    frameBuffer = 0;
}
