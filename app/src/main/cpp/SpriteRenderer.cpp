#include "SpriteRenderer.h"
#include <GLES3/gl3.h>
#include <algorithm>
#include <cmath>

SpriteRenderer::SpriteRenderer(std::shared_ptr<Shader> shader)
    : shader_(shader) {
    
    // Size 1x1 centered at (0,0)
    quadVertices_ = {
        Vertex(Vector3{ 0.5f,  0.5f, 0.0f}, Vector2{0.0f, 0.0f}), // Top Right
        Vertex(Vector3{-0.5f,  0.5f, 0.0f}, Vector2{1.0f, 0.0f}), // Top Left
        Vertex(Vector3{-0.5f, -0.5f, 0.0f}, Vector2{1.0f, 1.0f}), // Bottom Left
        Vertex(Vector3{ 0.5f, -0.5f, 0.0f}, Vector2{0.0f, 1.0f})  // Bottom Right
    };
    quadIndices_ = {
        0, 1, 2, 0, 2, 3
    };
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
    // NOTE: scaleX_ must scale BOTH basis terms of the rotated X axis, otherwise
    // mirroring + rotation produces a shear that flattens the sprite at ±45°.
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

    // Setup attributes
    GLint posAttrib = shader_->getPositionAttrib();
    glVertexAttribPointer(
        posAttrib,
        3,
        GL_FLOAT,
        GL_FALSE,
        sizeof(Vertex),
        quadVertices_.data()
    );
    glEnableVertexAttribArray(posAttrib);

    GLint uvAttrib = shader_->getUvAttrib();
    glVertexAttribPointer(
        uvAttrib,
        2,
        GL_FLOAT,
        GL_FALSE,
        sizeof(Vertex),
        ((uint8_t*)quadVertices_.data()) + sizeof(Vector3)
    );
    glEnableVertexAttribArray(uvAttrib);

    // Texture binding
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture->getTextureID());

    // Draw
    glDrawElements(GL_TRIANGLES, quadIndices_.size(), GL_UNSIGNED_SHORT, quadIndices_.data());

    glDisableVertexAttribArray(uvAttrib);
    glDisableVertexAttribArray(posAttrib);
}
