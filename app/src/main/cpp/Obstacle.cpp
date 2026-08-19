#include "Obstacle.h"

Obstacle::Obstacle(float posX, float gapCenterY, float gapSize, float width)
    : posX_(posX), gapCenterY_(gapCenterY), gapSize_(gapSize), width_(width), passed_(false) {}

void Obstacle::update(float deltaTime, float speed) {
    posX_ -= speed * deltaTime;
}

bool Obstacle::isOffScreen(float aspect) const {
    // Screen left edge is at -2.0 * aspect
    return (posX_ + width_ / 2.0f) < (-2.0f * aspect);
}

AABB Obstacle::getTopPipeBoundingBox() const {
    return AABB{
        posX_ - width_ / 2.0f,
        gapCenterY_ + gapSize_ / 2.0f,
        posX_ + width_ / 2.0f,
        3.0f // Well above the top edge
    };
}

AABB Obstacle::getBottomPipeBoundingBox() const {
    return AABB{
        posX_ - width_ / 2.0f,
        -3.0f, // Well below the bottom edge
        posX_ + width_ / 2.0f,
        gapCenterY_ - gapSize_ / 2.0f
    };
}
