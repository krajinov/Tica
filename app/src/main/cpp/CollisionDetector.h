#ifndef TICA_COLLISIONDETECTOR_H
#define TICA_COLLISIONDETECTOR_H

#include "Player.h"
#include "Obstacle.h"

class CollisionDetector {
public:
    static bool checkCollision(const Player& player, const Obstacle& obstacle);
    static bool checkGroundCollision(const Player& player, float groundY = -1.8f);

private:
    static bool intersect(const AABB& a, const AABB& b);
};

#endif // TICA_COLLISIONDETECTOR_H
