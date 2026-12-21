#pragma once

#include <string>
#include "Render/Assets/ModelData.h"

namespace gltf {

bool isGLTF(const std::string& path);

ModelData Load(const std::string& path);

}
