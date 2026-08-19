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

    void drawSprite(const std::shared_ptr<TextureAsset>& texture,
                    float posX, float posY,
                    float width, float height,
                    const float* projectionMatrix);

private:
    void multiplyMatrices(const float* a, const float* b, float* out);

    std::shared_ptr<Shader> shader_;
    std::vector<Vertex> quadVertices_;
    std::vector<Index> quadIndices_;
};

#endif // TICA_SPRITERENDERER_H
