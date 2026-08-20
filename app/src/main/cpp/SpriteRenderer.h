#ifndef TICA_SPRITERENDERER_H
#define TICA_SPRITERENDERER_H

#include <memory>
#include <vector>
#include "Shader.h"
#include "TextureAsset.h"
#include "Model.h" // For Vertex

class SpriteRenderer {
public:
    SpriteRenderer(std::shared_ptr<Shader> shader);

    // Sets the current rotation (radians, around the sprite center) applied to
    // subsequent drawSprite calls. Reset to 0 for axis-aligned drawing.
    void setRotation(float radians);

    // Sets the horizontal scale factor. Positive values keep the sprite facing
    // forward; negative values mirror it horizontally (e.g., -1.0f for a bird
    // that should face right while positioned on the left side of screen).
    // Default is 1.0f (no mirroring).
    void setScaleX(float scaleX);

    void drawSprite(const std::shared_ptr<TextureAsset>& texture,
                    float posX, float posY,
                    float width, float height,
                    const float* projectionMatrix);

private:
    void multiplyMatrices(const float* a, const float* b, float* out);

    std::shared_ptr<Shader> shader_;
    std::vector<Vertex> quadVertices_;
    std::vector<Index> quadIndices_;
    float rotation_ = 0.0f;
    float scaleX_ = 1.0f;
};

#endif // TICA_SPRITERENDERER_H
