#include "SpriteRenderer.h"
#include <GLES3/gl3.h>
#include <algorithm>
#include <cmath>

namespace {
// A unit quad centered at origin: position (xyz) + UV (uv), interleaved.
constexpr float kQuadVertices[] = {
    // x     y     z     u     v
     0.5f,  0.5f, 0.0f, 0.0f, 0.0f,  // Top Right
    -0.5f,  0.5f, 0.0f, 1.0f, 0.0f,  // Top Left
    -0.5f, -0.5f, 0.0f, 1.0f, 1.0f,  // Bottom Left
     0.5f, -0.5f, 0.0f, 0.0f, 1.0f   // Bottom Right
};

constexpr uint16_t kQuadIndices[] = { 0, 1, 2, 0, 2, 3 };
} // namespace

SpriteRenderer::SpriteRenderer(std::shared_ptr<Shader> shader)
    : shader_(shader) {
    // Create VAO + VBO + EBO once; the unit quad never changes.
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);

    glBindVertexArray(vao_);

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadVertices), kQuadVertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(kQuadIndices), kQuadIndices, GL_STATIC_DRAW);

    constexpr GLsizei stride = 5 * sizeof(float);

    // Position attribute (location matches shader's inPosition).
    GLint posLoc = shader_->getPositionAttrib();
    glEnableVertexAttribArray(posLoc);
    glVertexAttribPointer(posLoc, 3, GL_FLOAT, GL_FALSE, stride, nullptr);

    // UV attribute (location matches shader's inUV).
    GLint uvLoc = shader_->getUvAttrib();
    glEnableVertexAttribArray(uvLoc);
    glVertexAttribPointer(uvLoc, 2, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(3 * sizeof(float)));

    glBindVertexArray(0);
}

SpriteRenderer::~SpriteRenderer() {
    if (ebo_) glDeleteBuffers(1, &ebo_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
}

void SpriteRenderer::setRotation(float radians) {
    rotation_ = radians;
}

void SpriteRenderer::setScaleX(float scaleX) {
    scaleX_ = scaleX;
}

void SpriteRenderer::multiplyMatrices(const float* a, const float* b, float* out) {
    float temp[16];
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a[row + k * 4] * b[k + col * 4];
            }
            temp[row + col * 4] = sum;
        }
    }
    std::copy(temp, temp + 16, out);
}

void SpriteRenderer::drawSprite(const std::shared_ptr<TextureAsset>& texture,
                                float posX, float posY,
                                float width, float height,
                                const float* projectionMatrix) {
    if (!texture) return;

    // Column-major model matrix: T * R * S, so rotation happens around the
    // sprite center at (posX, posY). scaleX_ mirrors the sprite horizontally
    // when negative (e.g., bird facing right from left side of screen).
    const float cosR = std::cos(rotation_);
    const float sinR = std::sin(rotation_);
    float modelMatrix[16] = {
        scaleX_ * width * cosR, scaleX_ * width * sinR, 0.0f, 0.0f,
        -height * sinR, height * cosR, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        posX, posY, 0.0f, 1.0f
    };

    // MVP = projectionMatrix * modelMatrix
    float mvpMatrix[16];
    multiplyMatrices(projectionMatrix, modelMatrix, mvpMatrix);

    shader_->setProjectionMatrix(mvpMatrix);

    // Bind the pre-uploaded quad geometry.
    glBindVertexArray(vao_);

    // Bind texture.
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture->getTextureID());

    // Draw 6 indices (2 triangles).
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, nullptr);

    glBindVertexArray(0);
}
