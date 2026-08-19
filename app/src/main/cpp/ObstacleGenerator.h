#ifndef TICA_OBSTACLEGENERATOR_H
#define TICA_OBSTACLEGENERATOR_H

#include <vector>
#include <random>
#include "Obstacle.h"

class ObstacleGenerator {
public:
    ObstacleGenerator();

    void reset();
    void update(float deltaTime, float aspect);

    const std::vector<Obstacle>& getObstacles() const { return obstacles_; }
    std::vector<Obstacle>& getObstacles() { return obstacles_; }

    float getSpeed() const { return currentSpeed_; }
    void increaseDifficulty(float amount);

private:
    void spawnObstacle(float aspect);

    std::vector<Obstacle> obstacles_;
    float spawnTimer_;
    float spawnInterval_;
    float currentSpeed_;

    std::mt19937 rng_;
    std::uniform_real_distribution<float> gapCenterDist_;
    std::uniform_real_distribution<float> gapSizeDist_;

    static constexpr float BASE_SPEED = 1.6f;
    static constexpr float BASE_SPAWN_INTERVAL = 2.0f;
    static constexpr float OBSTACLE_WIDTH = 0.35f;
};

#endif // TICA_OBSTACLEGENERATOR_H
