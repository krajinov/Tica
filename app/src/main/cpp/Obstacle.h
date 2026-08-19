#ifndef TICA_OBSTACLE_H
#define TICA_OBSTACLE_H

#include "Player.h" // For AABB

class Obstacle {
public:
    Obstacle(float posX, float gapCenterY, float gapSize, float width);

    void update(float deltaTime, float speed);
    bool isOffScreen(float aspect) const;

    float getX() const { return posX_; }
    float getGapCenterY() const { return gapCenterY_; }
    float getGapSize() const { return gapSize_; }
    float getWidth() const { return width_; }

    bool isPassed() const { return passed_; }
    void setPassed() { passed_ = true; }

    AABB getTopPipeBoundingBox() const;
    AABB getBottomPipeBoundingBox() const;

private:
    float posX_;
    float gapCenterY_;
    float gapSize_;
    float width_;
    bool passed_;
};

#endif // TICA_OBSTACLE_H
