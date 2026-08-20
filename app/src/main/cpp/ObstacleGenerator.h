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

    /** Global gap-size multiplier; 1.0 is the baseline difficulty. */
    void setGapMultiplier(float multiplier);

private:
    void spawnObstacle(float aspect);

    std::vector<Obstacle> obstacles_;
    float spawnTimer_;
    float spawnInterval_;
    float currentSpeed_;
    int spawnIndex_;

    // Fairness: the gap center follows a random walk clamped to the play area,
    // so consecutive gates never teleport between extremes.
    float currentCenterY_ = 0.0f;
    float gapMultiplier_ = 1.0f;

    std::mt19937 rng_;
    std::uniform_real_distribution<float> centerStartDist_;
    std::uniform_real_distribution<float> gapCenterStepDist_;
    std::uniform_real_distribution<float> gapSizeDist_;

    static constexpr float BASE_SPEED = 1.35f;
    static constexpr float BASE_SPAWN_INTERVAL = 2.0f;
    static constexpr float OBSTACLE_WIDTH = 0.35f;
    static constexpr float MIN_GAP_SIZE = 0.65f;
};

#endif // TICA_OBSTACLEGENERATOR_H
