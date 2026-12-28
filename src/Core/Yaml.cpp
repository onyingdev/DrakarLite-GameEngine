#include "Core/Yaml.h"

#include <iostream>
#include <stdexcept>
#include <ryml.hpp>
#include <ryml_std.hpp>   // std::string for ryml

bool loadYaml(FileManager& files, const std::string& path, ryml::Tree& tree) {
    std::string bytes;
    if (!files.read(path, bytes)) return false;   // it already says why

    // without this rapidyaml closes the whole program on a mistake in the file
    ryml::Callbacks callbacks;
    callbacks.set_error_basic([](ryml::csubstr message, const ryml::ErrorDataBasic&, void*) {
        throw std::runtime_error(std::string(message.str, message.len));
    });
    callbacks.set_error_parse([](ryml::csubstr message, const ryml::ErrorDataParse& error, void*) {
        throw std::runtime_error("line " + std::to_string(error.ymlloc.line) + ": " + std::string(message.str, message.len));
    });
    callbacks.set_error_visit([](ryml::csubstr message, const ryml::ErrorDataVisit&, void*) {
        throw std::runtime_error(std::string(message.str, message.len));
    });

    try {
        tree = ryml::Tree(callbacks);
        ryml::parse_in_arena(ryml::to_csubstr(path), ryml::to_csubstr(bytes), &tree);   // the tree keeps its own copy of the text
    } catch (const std::exception& error) {
        std::cerr << "[Yaml] " << path << ": " << error.what() << "\n";
        return false;
    }
    return true;
}
