#include "Render/GL/GLmodel.h"

GLModel::GLModel(const ModelData& data, TextureFilter filter, bool faceCulling)
{
    if (!data.valid) return;

    // how a texture is read when it's shown smaller or bigger than it is. Trilinear, unless the settings say something else
    GLint smaller = GL_LINEAR_MIPMAP_LINEAR;
    GLint bigger  = GL_LINEAR;
    if (filter == TextureFilter::Bilinear) smaller = GL_LINEAR_MIPMAP_NEAREST;
    if (filter == TextureFilter::Linear)   smaller = GL_LINEAR;
    if (filter == TextureFilter::Nearest) {   // no filtering, hard pixels
        smaller = GL_NEAREST;
        bigger  = GL_NEAREST;
    }

    for (const TextureData& td : data.textures) {
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);

        if (td.pixels.empty()) {
            const unsigned char magenta[4] = { 255, 0, 255, 255 };
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, magenta);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            m_textures.push_back(id);
            continue;
        }

        GLenum format = GL_RGB;
        if (td.channels == 1) format = GL_RED;
        if (td.channels == 2) format = GL_RG;
        if (td.channels == 4) format = GL_RGBA;

        GLint internalFormat = static_cast<GLint>(format);
        if (td.colorSpace == ColorSpace::sRGB && td.channels == 3) internalFormat = GL_SRGB8;
        if (td.colorSpace == ColorSpace::sRGB && td.channels == 4) internalFormat = GL_SRGB8_ALPHA8;

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, td.width, td.height, 0, format, GL_UNSIGNED_BYTE, td.pixels.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smaller);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, bigger);

        m_textures.push_back(id);
    }

    const unsigned char white[4] = { 255, 255, 255, 255 };
    glGenTextures(1, &m_whiteTexture);
    glBindTexture(GL_TEXTURE_2D, m_whiteTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenBuffers(1, &m_matrices);

    m_meshes.reserve(data.meshes.size());
    for (const MeshData& md : data.meshes) {
        m_meshes.emplace_back(md.vertices, md.indices);

        int texture = -1;
        if (!md.textureIndices.empty()) texture = md.textureIndices[0];
        m_meshTexture.push_back(texture);
        m_meshCulling.push_back(faceCulling && !md.doubleSided);
    }
}

GLModel::~GLModel()
{
    if (!m_textures.empty()) glDeleteTextures(static_cast<GLsizei>(m_textures.size()), m_textures.data());
    if (m_whiteTexture) glDeleteTextures(1, &m_whiteTexture);
    if (m_matrices) glDeleteBuffers(1, &m_matrices);
}

void GLModel::bindMaterial(size_t mesh) const
{
    if (m_meshCulling[mesh]) glEnable(GL_CULL_FACE);
    else                     glDisable(GL_CULL_FACE);

    const int texture = m_meshTexture[mesh];
    if (texture >= 0 && texture < static_cast<int>(m_textures.size()))
        glBindTexture(GL_TEXTURE_2D, m_textures[texture]);
    else
        glBindTexture(GL_TEXTURE_2D, m_whiteTexture);
}

void GLModel::Draw() const
{
    glActiveTexture(GL_TEXTURE0);
    for (size_t i = 0; i < m_meshes.size(); i++) {
        bindMaterial(i);
        m_meshes[i].Draw();
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_CULL_FACE);
}

void GLModel::DrawInstanced(const std::vector<glm::mat4>& matrices) const
{
    if (matrices.empty()) return;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_matrices);
    glBufferData(GL_SHADER_STORAGE_BUFFER, matrices.size() * sizeof(glm::mat4), matrices.data(), GL_STREAM_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, m_matrices);   // binding = 0 in basic.vs

    glActiveTexture(GL_TEXTURE0);
    for (size_t i = 0; i < m_meshes.size(); i++) {
        bindMaterial(i);
        m_meshes[i].DrawInstanced(static_cast<GLsizei>(matrices.size()));
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_CULL_FACE);
}
