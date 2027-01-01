#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include <tiny_gltf.h>

#include "Core/FileManager.h"
#include "Render/Assets/GLTFLoader.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cctype>
#include <iostream>
#include <utility>
#include <vector>

namespace gltf {

bool isGLTF(const std::string& path)
{
    const size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return false;

    std::string ext = path.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext == ".gltf" || ext == ".glb";
}

ModelData Load(FileManager& files, const std::string& path)
{
    ModelData model;

    const size_t slash = path.find_last_of("/\\");
    model.directory = (slash == std::string::npos) ? std::string(".") : path.substr(0, slash);

    std::string ext;
    const size_t dot = path.find_last_of('.');
    if (dot != std::string::npos) ext = path.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    tinygltf::TinyGLTF loader;
    tinygltf::Model gltf;
    std::string err;
    std::string warn;

    // tinygltf opens the .bin and the textures itself. Send all its reading through files, so the records know
    tinygltf::FsCallbacks disk{};
    disk.ReadWholeFile = [&](std::vector<unsigned char>* out, std::string*, const std::string& name, void*) {
        std::string bytes;
        if (!files.read(name, bytes, name == path ? "" : path)) return false;   // the model is the one asking
        out->assign(bytes.begin(), bytes.end());
        return true;
    };
    // tinygltf wants all five. It checks these two before reading: say yes, so a missing file reaches read and is recorded
    disk.FileExists         = [](const std::string&, void*) { return true; };
    disk.GetFileSizeInBytes = [](size_t* size, std::string*, const std::string&, void*) { *size = 0; return true; };
    disk.ExpandFilePath     = [](const std::string& name, void*) { return name; };
    disk.WriteWholeFile     = [](std::string*, const std::string&, const std::vector<unsigned char>&, void*) { return false; };
    loader.SetFsCallbacks(disk);

    const bool ok = (ext == ".glb") ? loader.LoadBinaryFromFile(&gltf, &err, &warn, path)
                                    : loader.LoadASCIIFromFile(&gltf, &err, &warn, path);

    if (!warn.empty()) std::cout << "[GLTFLoader] " << path << ": " << warn << "\n";
    if (!ok) {
        std::cout << "[GLTFLoader] failed to load " << path << ": " << err << "\n";
        return model;
    }

    std::vector<int> poolIndex(gltf.textures.size(), -1);

    std::vector<std::pair<int, glm::mat4>> stack;
    int sceneIndex = gltf.defaultScene >= 0 ? gltf.defaultScene : 0;
    if (sceneIndex < static_cast<int>(gltf.scenes.size())) {
        for (int root : gltf.scenes[sceneIndex].nodes)
            stack.push_back({ root, glm::mat4(1.0f) });
    }

    while (!stack.empty()) {
        const int nodeIndex = stack.back().first;
        const glm::mat4 parentXf = stack.back().second;
        stack.pop_back();

        const tinygltf::Node& node = gltf.nodes[nodeIndex];

        glm::mat4 local(1.0f);
        if (node.matrix.size() == 16) {
            for (int c = 0; c < 4; c++)
                for (int r = 0; r < 4; r++)
                    local[c][r] = static_cast<float>(node.matrix[c * 4 + r]);
        } else {
            glm::mat4 t(1.0f);
            glm::mat4 r(1.0f);
            glm::mat4 s(1.0f);
            if (node.translation.size() == 3)
                t = glm::translate(glm::mat4(1.0f), glm::vec3(node.translation[0], node.translation[1], node.translation[2]));
            if (node.rotation.size() == 4)
                r = glm::mat4_cast(glm::quat(static_cast<float>(node.rotation[3]), static_cast<float>(node.rotation[0]),
                                             static_cast<float>(node.rotation[1]), static_cast<float>(node.rotation[2])));
            if (node.scale.size() == 3)
                s = glm::scale(glm::mat4(1.0f), glm::vec3(node.scale[0], node.scale[1], node.scale[2]));
            local = t * r * s;
        }
        const glm::mat4 xf = parentXf * local;
        const glm::mat3 normalXf = glm::transpose(glm::inverse(glm::mat3(xf)));

        for (int child : node.children)
            stack.push_back({ child, xf });

        if (node.mesh < 0) continue;

        for (const tinygltf::Primitive& prim : gltf.meshes[node.mesh].primitives) {
            if (prim.mode != -1 && prim.mode != TINYGLTF_MODE_TRIANGLES) continue;

            auto posIt = prim.attributes.find("POSITION");
            if (posIt == prim.attributes.end()) continue;

            MeshData out;

            const tinygltf::Accessor& posAcc = gltf.accessors[posIt->second];
            const tinygltf::BufferView& posView = gltf.bufferViews[posAcc.bufferView];
            const unsigned char* posData = gltf.buffers[posView.buffer].data.data() + posView.byteOffset + posAcc.byteOffset;
            const int posStride = posAcc.ByteStride(posView);

            out.vertices.resize(posAcc.count);
            for (size_t i = 0; i < posAcc.count; i++) {
                Vertex& v = out.vertices[i];
                v = Vertex{};
                for (int b = 0; b < MAX_BONE_INFLUENCE; b++) {
                    v.m_BoneIDs[b] = -1;
                    v.m_Weights[b] = 0.0f;
                }
                const float* p = reinterpret_cast<const float*>(posData + i * posStride);
                v.Position = glm::vec3(xf * glm::vec4(p[0], p[1], p[2], 1.0f));
            }

            auto normIt = prim.attributes.find("NORMAL");
            if (normIt != prim.attributes.end()) {
                const tinygltf::Accessor& acc = gltf.accessors[normIt->second];
                const tinygltf::BufferView& view = gltf.bufferViews[acc.bufferView];
                const unsigned char* data = gltf.buffers[view.buffer].data.data() + view.byteOffset + acc.byteOffset;
                const int stride = acc.ByteStride(view);
                for (size_t i = 0; i < acc.count && i < out.vertices.size(); i++) {
                    const float* n = reinterpret_cast<const float*>(data + i * stride);
                    glm::vec3 normal = normalXf * glm::vec3(n[0], n[1], n[2]);
                    if (glm::dot(normal, normal) > 0.0f) normal = glm::normalize(normal);
                    out.vertices[i].Normal = normal;
                }
            }

            auto uvIt = prim.attributes.find("TEXCOORD_0");
            if (uvIt != prim.attributes.end()) {
                const tinygltf::Accessor& acc = gltf.accessors[uvIt->second];
                if (acc.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT) {
                    const tinygltf::BufferView& view = gltf.bufferViews[acc.bufferView];
                    const unsigned char* data = gltf.buffers[view.buffer].data.data() + view.byteOffset + acc.byteOffset;
                    const int stride = acc.ByteStride(view);
                    for (size_t i = 0; i < acc.count && i < out.vertices.size(); i++) {
                        const float* uv = reinterpret_cast<const float*>(data + i * stride);
                        out.vertices[i].TexCoords = glm::vec2(uv[0], uv[1]);
                    }
                }
            }

            if (prim.indices >= 0) {
                const tinygltf::Accessor& acc = gltf.accessors[prim.indices];
                const tinygltf::BufferView& view = gltf.bufferViews[acc.bufferView];
                const unsigned char* data = gltf.buffers[view.buffer].data.data() + view.byteOffset + acc.byteOffset;
                const int stride = acc.ByteStride(view);
                out.indices.reserve(acc.count);
                for (size_t i = 0; i < acc.count; i++) {
                    const unsigned char* e = data + i * stride;
                    if (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE)
                        out.indices.push_back(*e);
                    else if (acc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT)
                        out.indices.push_back(*reinterpret_cast<const unsigned short*>(e));
                    else
                        out.indices.push_back(*reinterpret_cast<const unsigned int*>(e));
                }
            } else {
                out.indices.reserve(out.vertices.size());
                for (size_t i = 0; i < out.vertices.size(); i++)
                    out.indices.push_back(static_cast<unsigned int>(i));
            }

            // mirrored parts come out inside out, and face culling would hide the wrong side
            if (glm::determinant(glm::mat3(xf)) < 0.0f) {
                for (size_t i = 0; i + 2 < out.indices.size(); i += 3)
                    std::swap(out.indices[i + 1], out.indices[i + 2]);
            }

            if (prim.material >= 0) {
                const tinygltf::Material& mat = gltf.materials[prim.material];
                const std::vector<double>& factor = mat.pbrMetallicRoughness.baseColorFactor;
                if (factor.size() == 4) {
                    out.baseColor = glm::vec3(factor[0], factor[1], factor[2]);
                    out.baseColorAlpha = static_cast<float>(factor[3]);
                }
                out.metallic = static_cast<float>(mat.pbrMetallicRoughness.metallicFactor);
                out.roughness = static_cast<float>(mat.pbrMetallicRoughness.roughnessFactor);
                out.doubleSided = mat.doubleSided;
                out.materialName = mat.name;

                const int texIndex = mat.pbrMetallicRoughness.baseColorTexture.index;
                if (texIndex >= 0 && texIndex < static_cast<int>(gltf.textures.size())) {
                    if (poolIndex[texIndex] < 0) {
                        TextureData td;
                        td.type = "texture_diffuse";
                        td.colorSpace = ColorSpace::sRGB;

                        const int source = gltf.textures[texIndex].source;
                        if (source >= 0 && source < static_cast<int>(gltf.images.size())) {
                            const tinygltf::Image& image = gltf.images[source];
                            td.path = image.uri;
                            if (image.bits == 8 && !image.image.empty()) {
                                td.pixels = image.image;
                                td.width = image.width;
                                td.height = image.height;
                                td.channels = image.component;
                            }
                        }

                        model.textures.push_back(std::move(td));
                        poolIndex[texIndex] = static_cast<int>(model.textures.size()) - 1;
                    }
                    out.textureIndices.push_back(poolIndex[texIndex]);
                }
            }

            out.name = node.name;
            out.meshName = gltf.meshes[node.mesh].name;
            model.meshes.push_back(std::move(out));
        }
    }

    model.valid = true;
    return model;
}

}
