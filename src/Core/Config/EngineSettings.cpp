#include "Core/Config/EngineSettings.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <ryml.hpp>
#include "Core/FileManager.h"
#include "Core/Yaml.h"

// how the file writes each WindowMode, in the same order
static const std::string modeNames[] = { "windowed", "fullscreen", "borderless" };

// how the file writes each ResizeMode, in the same order
static const std::string resizeNames[] = { "free", "locked", "keepAspect" };

// how the file writes each RenderBackend, in the same order
static const std::string backendNames[] = { "opengl" };

// how the file writes each TextureFilter, in the same order. Anisotropic isn't built yet, so it can't be chosen
static const std::string filterNames[] = { "nearest", "linear", "bilinear", "trilinear" };

static std::string text(ryml::csubstr s) {
    return s.len > 0 ? std::string(s.str, s.len) : "";
}

static bool readNumber(ryml::ConstNodeRef node, float& out) {
    if (!node.has_val()) return false;
    std::istringstream in(text(node.val()));
    float number;
    if (!(in >> number)) return false;
    out = number;
    return true;
}

// [x, y, z]
static bool readVec3(ryml::ConstNodeRef node, glm::vec3& out) {
    if (!node.is_seq() || node.num_children() != 3) return false;
    glm::vec3 numbers;
    int i = 0;
    for (ryml::ConstNodeRef child : node.children())
        if (!readNumber(child, numbers[i++])) return false;
    out = numbers;
    return true;
}

bool EngineSettings::load(FileManager& files, const std::string& path) {
    ryml::Tree tree;
    if (!loadYaml(files, path, tree)) return false;   // it already says why

    ryml::ConstNodeRef root = tree.crootref();
    if (!root.is_map() || !root.has_child("window") || !root["window"].is_map()) {
        std::cerr << "[Settings] " << path << ": expected \"window:\" with values under it\n";
        return false;
    }

    if (root.has_child("scene")) {   // without it, the default stays
        const std::string value = root["scene"].has_val() ? text(root["scene"].val()) : "";
        if (!value.empty()) scene = value;
        else std::cerr << "[Settings] " << path << ": \"scene:\" needs a .scn file\n";
    }

    for (ryml::ConstNodeRef line : root["window"].children()) {
        const std::string name  = text(line.key());
        const std::string value = line.has_val() ? text(line.val()) : "";
        const int number = std::atoi(value.c_str());   // 0 when it isn't a number
        bool good = false;

        if (name == "title" && !value.empty()) {
            window.title = value;
            good = true;
        } else if (name == "mode") {
            for (int i = 0; i < 3; i++) {
                if (value != modeNames[i]) continue;
                window.mode = (WindowMode)i;
                good = true;
            }
        } else if (name == "width" && number > 0) {
            window.width = number;
            good = true;
        } else if (name == "height" && number > 0) {
            window.height = number;
            good = true;
        } else if (name == "resize") {
            for (int i = 0; i < 3; i++) {
                if (value != resizeNames[i]) continue;
                window.resize = (ResizeMode)i;
                good = true;
            }
        } else if (name == "vsync" && (value == "true" || value == "false")) {
            window.vsync = value == "true";
            good = true;
        }

        if (!good) std::cerr << "[Settings] " << path << ": can't use \"" << name << ": " << value << "\"\n";
    }
    return true;
}

bool EngineSettings::save(FileManager& files, const std::string& path) const {
    // in quotes, so a title can have : or # in it. Inside them, ' is written twice
    std::string title;
    for (char letter : window.title) {
        title += letter;
        if (letter == '\'') title += letter;
    }

    std::ostringstream out;
    out << "# written by the engine when a setting changes, so your own comments here get lost\n"
        << "scene: " << scene << "   # the one the engine starts with\n"
        << "window:\n"
        << "  title: '" << title << "'\n"
        << "  mode: " << modeNames[(int)window.mode] << "   # windowed, fullscreen or borderless\n"
        << "  width: " << window.width << "     # the normal window, and the resolution in fullscreen\n"
        << "  height: " << window.height << "\n"
        << "  resize: " << resizeNames[(int)window.resize] << "   # dragging its edges: free, locked or keepAspect (the shape of width and height). Needs a restart\n"
        << "  vsync: " << (window.vsync ? "true" : "false") << "\n";
    return files.write(path, out.str());
}

bool EngineSettings::loadRender(FileManager& files, const std::string& path) {
    ryml::Tree tree;
    if (!loadYaml(files, path, tree)) return false;

    ryml::ConstNodeRef root = tree.crootref();
    if (!root.is_map()) {
        std::cerr << "[Settings] " << path << ": expected lines like \"renderWidth: 1920\"\n";
        return false;
    }

    for (ryml::ConstNodeRef line : root.children()) {
        const std::string name  = text(line.key());
        const std::string value = line.has_val() ? text(line.val()) : "";
        const int number = std::atoi(value.c_str());   // 0 when it isn't a number
        float decimal = 0.0f;
        glm::vec3 numbers;
        bool good = false;

        if (name == "backend") {
            for (int i = 0; i < 1; i++) {
                if (value != backendNames[i]) continue;
                backend = (RenderBackend)i;
                good = true;
            }
        } else if (name == "renderWidth" && number > 0) {
            render.renderWidth = number;
            good = true;
        } else if (name == "renderHeight" && number > 0) {
            render.renderHeight = number;
            good = true;
        } else if (name == "backgroundColor") {
            good = readVec3(line, render.backgroundColor);
        } else if (name == "sunDirection" && readVec3(line, numbers) && numbers != glm::vec3(0.0f)) {
            render.sunDirection = numbers;
            good = true;
        } else if (name == "ambient" && readNumber(line, decimal) && decimal >= 0.0f && decimal <= 1.0f) {
            render.ambient = decimal;
            good = true;
        } else if (name == "gamma" && readNumber(line, decimal) && decimal > 0.0f) {
            render.gamma = decimal;
            good = true;
        } else if (name == "faceCulling" && (value == "true" || value == "false")) {
            render.faceCulling = value == "true";
            good = true;
        } else if (name == "textureFilter") {
            for (int i = 0; i < 4; i++) {
                if (value != filterNames[i]) continue;
                render.textureFilter = (TextureFilter)i;
                good = true;
            }
        }

        if (!good) std::cerr << "[Settings] " << path << ": can't use \"" << name << ": " << value << "\"\n";
    }
    return true;
}

bool EngineSettings::saveRender(FileManager& files, const std::string& path) const {
    std::ostringstream out;
    out << "# read when the engine starts, so changes need a restart\n"
        << "backend: " << backendNames[(int)backend] << "   # only opengl for now\n"
        << "renderWidth: " << render.renderWidth << "     # the size the game is drawn at, then it's scaled to fit the window\n"
        << "renderHeight: " << render.renderHeight << "\n"
        << "backgroundColor: [" << render.backgroundColor.r << ", " << render.backgroundColor.g << ", " << render.backgroundColor.b << "]   # red, green and blue, 0 to 1\n"
        << "sunDirection: [" << render.sunDirection.x << ", " << render.sunDirection.y << ", " << render.sunDirection.z << "]   # from the ground towards the sun\n"
        << "ambient: " << render.ambient << "   # light in the shade, 0 to 1\n"
        << "gamma: " << render.gamma << "   # 2.2 is right for most screens, higher is brighter\n"
        << "faceCulling: " << (render.faceCulling ? "true" : "false") << "   # true skips the backs of triangles, except on double-sided models\n"
        << "textureFilter: " << filterNames[std::min((int)render.textureFilter, 3)] << "   # nearest (no filtering), linear, bilinear or trilinear\n";
    return files.write(path, out.str());
}
