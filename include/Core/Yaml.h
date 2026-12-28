#pragma once

#include <string>
#include "Core/FileManager.h"

// only named here, include <ryml.hpp> where you use the tree
namespace c4::yml { class Tree; }

// reads a YAML file through the file manager and puts what is in it in tree
// false if the file isn't there or has a mistake in it. It says why, and never closes the program
//   ryml::Tree tree;
//   if (!loadYaml(files, "assets/input.yaml", tree)) return;
//   for (ryml::ConstNodeRef group : tree.crootref().children()) ...
bool loadYaml(FileManager& files, const std::string& path, c4::yml::Tree& tree);
