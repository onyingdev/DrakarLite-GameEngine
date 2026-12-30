#pragma once

#include <string>
#include "Render/Assets/ModelData.h"

struct FileManager;

namespace gltf {

bool isGLTF(const std::string& path);

ModelData Load(FileManager& files, const std::string& path);

}
