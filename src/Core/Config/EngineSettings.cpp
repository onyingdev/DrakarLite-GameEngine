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

// how the file writes each TextureFilter, in the same order. Anisotropic isn't built yet, so it can't be chosen
static const std::string filterNames[] = { "nearest", "linear", "bilinear", "trilinear" };

static std::string text(ryml::csubstr s) {
    return s.len > 0 ? std::string(s.str, s.len) : "";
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

        if (name == "mode") {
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
        } else if (name == "vsync" && (value == "true" || value == "false")) {
            window.vsync = value == "true";
            good = true;
        }

        if (!good) std::cerr << "[Settings] " << path << ": can't use \"" << name << ": " << value << "\"\n";
    }

    if (root.has_child("render") && root["render"].is_map()) {   // without it, the defaults stay
        for (ryml::ConstNodeRef line : root["render"].children()) {
            const std::string name  = text(line.key());
            const std::string value = line.has_val() ? text(line.val()) : "";
            bool good = false;

            if (name == "textureFilter") {
                for (int i = 0; i < 4; i++) {
                    if (value != filterNames[i]) continue;
                    render.textureFilter = (TextureFilter)i;
                    good = true;
                }
            }

            if (!good) std::cerr << "[Settings] " << path << ": can't use \"" << name << ": " << value << "\"\n";
        }
    }
    return true;
}

bool EngineSettings::save(FileManager& files, const std::string& path) const {
    std::ostringstream out;
    out << "# written by the engine when a setting changes, so your own comments here get lost\n"
        << "scene: " << scene << "   # the one the engine starts with\n"
        << "window:\n"
        << "  mode: " << modeNames[(int)window.mode] << "   # windowed, fullscreen or borderless\n"
        << "  width: " << window.width << "     # the normal window, and the resolution in fullscreen\n"
        << "  height: " << window.height << "\n"
        << "  vsync: " << (window.vsync ? "true" : "false") << "\n"
        << "render:\n"
        << "  textureFilter: " << filterNames[std::min((int)render.textureFilter, 3)] << "   # nearest (no filtering), linear, bilinear or trilinear. Needs a restart\n";
    return files.write(path, out.str());
}
