#include "CollisionDetector.h"

bool CollisionDetector::checkCollision(const Player& player, const Obstacle& obstacle) {
    AABB playerBox = player.getBoundingBox();
    AABB topPipeBox = obstacle.getTopPipeBoundingBox();
    AABB bottomPipeBox = obstacle.getBottomPipeBoundingBox();

    return intersect(playerBox, topPipeBox) || intersect(playerBox, bottomPipeBox);
}

bool CollisionDetector::checkGroundCollision(const Player& player, float groundY) {
    AABB playerBox = player.getBoundingBox();
    return playerBox.minY <= groundY;
}

bool CollisionDetector::intersect(const AABB& a, const AABB& b) {
    return (a.minX <= b.maxX && a.maxX >= b.minX) &&
           (a.minY <= b.maxY && a.maxY >= b.minY);
}
