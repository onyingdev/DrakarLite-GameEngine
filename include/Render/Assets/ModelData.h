#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <string>
#include <vector>
#include <map>
// #include "Render/API/ModelNode.h"
// #include "Render/Assets/AlphaModes.h"   // Alpha::MaterialInfo, ModelData::materials

// This file is taken from the original engine, though some reworks are still needed

/**
 * @file ModelData.h
 * @brief Backend-agnostic, CPU-side asset data — the intermediate between the loader and any GPU backend.
 */

#ifndef MAX_BONE_INFLUENCE
#define MAX_BONE_INFLUENCE 4
#endif

// Vertex definition
// other graphics improvements can be added through here
struct Vertex {
    glm::vec3 Position;
    glm::vec3 Normal;
    glm::vec2 TexCoords;
    glm::vec3 Tangent;
    glm::vec3 Bitangent;
    int   m_BoneIDs[MAX_BONE_INFLUENCE];   ///< palette slots (Joint::palette); -1 or weight 0 = unused influence
    float m_Weights[MAX_BONE_INFLUENCE];
};

// ColorSpace for different monitor types
enum class ColorSpace { Linear, sRGB };

/// A decoded texture before any GPU upload.
struct TextureData {
    std::vector<unsigned char> pixels;   ///< empty means the decode failed; the backend substitutes a fallback
    int width    = 0;
    int height   = 0;
    int channels = 0;
    std::string type;                    ///< sampler-name family, e.g. "texture_diffuse"
    std::string path;                    ///< keys de-duplication within a model
    ColorSpace  colorSpace = ColorSpace::Linear;

    std::vector<std::vector<unsigned char>> mips;
    // for KTX2 conversion 
    unsigned int glFormat   = 0;
    bool         compressed = false;
    /// The image's logical path and its role (TextureConvert::Role as int), so a conversion finished later swaps into
    /// this texture. Empty for a texture with no image file of its own (embedded: the "<model>#<index>" key).
    std::string  source;
    int          role = 0;
    /// What the image's alpha holds (Drakar::Alpha::Class as int: 0 unknown, 1 opaque, 2 binary, 3 soft, 4 translucent):
    /// from the decoded pixels, or a KTX2 conversion's `drakar.alpha` metadata. Decides a BLEND material's mode.
    int          alphaClass = 0;
};

/// 1.8.0: one simplified level of a mesh (mesh LOD): `count` indices starting at index `first` of the mesh's GPU index
/// buffer, which holds level 0 (MeshData::indices) followed by MeshData::lodIndices. A level the mesh wasn't
/// simplified for repeats the previous level's range. `count` 0: the mesh disappears at that level (a part too small
/// to matter at that distance).
struct MeshLodRange {
    unsigned int first = 0;
    unsigned int count = 0;
};

/// One mesh: geometry, indices into the owning ModelData's shared texture pool, and the glTF PBR
/// metallic-roughness factors. Each factor multiplies its matching map, or stands alone when absent.
struct MeshData {
    std::vector<Vertex>       vertices;
    std::vector<unsigned int> indices;
    std::vector<int>          textureIndices;   ///< into ModelData::textures
    glm::vec3                 baseColor{1.0f};   ///< baseColorFactor.rgb
    float                     metallic  = 1.0f;  ///< multiplies texture_mr.b
    float                     roughness = 1.0f;  ///< multiplies texture_mr.g
    glm::vec3                 emissiveFactor{0.0f};
    float                     occlusionStrength = 1.0f;
    float                     normalScale       = 1.0f;
    float                     baseColorAlpha    = 1.0f;  ///< multiplies the base-colour map's alpha
    int                       alphaMode         = 0;     ///< 0 OPAQUE, 1 MASK (discard below cutoff), 2 BLEND
    float                     alphaCutoff       = 0.5f;
    /// When true the mesh is lit from both sides — the shader flips the normal on back faces.
    bool                      doubleSided       = false;

    std::vector<unsigned int> lodIndices;
    std::vector<MeshLodRange> lods;

    std::string               name;
    std::string               meshName;

    int                       lodShowFrom = 0;
    int                       lodShowTo   = 255;
    /// The node it hangs on, in ModelData::nodes; -1 when the loader keeps no tree.
    int                       node = -1;
    /// A chunk of a large mesh the import split (MeshImport::splitLargeMeshes): the chunks of one source mesh share
    /// this id, so LOD generation keeps their seams closed. -1 for a mesh that wasn't split.
    int                       splitGroup = -1;
    /// The material's name in the file (overrides in the model's `.import.yaml` `materials:` block use it), and the
    /// alpha mode the file gave it (`alphaMode` is what the import made of it: Drakar::Alpha::resolve).
    std::string               materialName;
    int                       fileAlphaMode = 0;
};

/// Skeletal animation.
///
/// Size of the bone PALETTE: how many final bone matrices an animator produces and the GPU receives. Must
/// match MAX_BONES in lib/mesh_vertex.glsl (the `Bones` uniform block). 128 mat4 = 8 KB, half the 16 KB
/// uniform-block size every GL 3.3 driver guarantees.
constexpr int kMaxBones = 128;

// The skeleton and clips are the engine's own format-independent types (Render/Animation/), filled by whichever
// importer read the file. A vertex's bone ids index the skeleton's PALETTE (Joint::palette), not a name map.
namespace Drakar::Anim { class Skeleton; struct AnimationClip; }

struct PickMesh;   // core/Engine/Spatial/PickMesh.h: the picker's triangle BVH

/// A whole model as parsed from disk: every mesh, plus a de-duplicated texture pool they index into.
/// Consumed by the backend's upload step, after which it can be discarded.
struct ModelData {
    std::vector<MeshData>    meshes;
    std::vector<TextureData> textures;
    /// The picker's triangle BVH for each mesh (parallel to `meshes`, null for a mesh with no triangles), built at
    /// the end of the parse so it never costs the click. Shared: one per mesh, read by every instance and part.
    std::vector<std::shared_ptr<const PickMesh>> pickMeshes;
    std::string directory;
    bool gammaCorrection = false;
    bool flipUVs         = false;
    bool valid           = false;   ///< false if the file could not be read

    /// Null for a static model. Shared and immutable: every object using this model reads the same skeleton.
    std::shared_ptr<const Drakar::Anim::Skeleton> skeleton;
    /// Every clip the file holds, after the .import.yaml clip splits. An animation-only file has clips and
    /// usually a skeleton, but no meshes.
    std::vector<std::shared_ptr<const Drakar::Anim::AnimationClip>> clips;


    std::vector<float> lodErrors;

    /// The file's node tree, parents first (ModelNode). Each mesh's MeshData::node points into it.
    //std::vector<ModelNode> nodes;

    /// How long each stage of the parse took, in milliseconds, for the load log. `threads` is the parse's share of
    /// the job pool when it started.
    /// Each material's alpha as the import resolved it (Drakar::Alpha::resolve), for the Inspectors. Appended.
    //std::vector<Drakar::Alpha::MaterialInfo> materials;

    struct ParseTimes {
        float read = 0, images = 0, convert = 0, mips = 0, split = 0, optimize = 0, lods = 0, bvh = 0;
        int   threads = 0;
    } parseTimes;
};