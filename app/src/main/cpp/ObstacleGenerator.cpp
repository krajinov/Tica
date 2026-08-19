#include "ObstacleGenerator.h"
#include <chrono>
#include <algorithm>

ObstacleGenerator::ObstacleGenerator()
    : rng_(std::chrono::system_clock::now().time_since_epoch().count()),
      gapCenterDist_(-0.7f, 0.7f),
      gapSizeDist_(0.85f, 1.1f)
{
    reset();
}

void ObstacleGenerator::reset() {
    obstacles_.clear();
    spawnTimer_ = 0.0f;
    spawnInterval_ = BASE_SPAWN_INTERVAL;
    currentSpeed_ = BASE_SPEED;
}

void ObstacleGenerator::spawnObstacle(float aspect) {
    float startX = 2.0f * aspect + OBSTACLE_WIDTH;
    float gapCenterY = gapCenterDist_(rng_);
    float gapSize = gapSizeDist_(rng_);
    obstacles_.emplace_back(startX, gapCenterY, gapSize, OBSTACLE_WIDTH);
}

void ObstacleGenerator::update(float deltaTime, float aspect) {
    // Update existing obstacles
    for (auto& obs : obstacles_) {
        obs.update(deltaTime, currentSpeed_);
    }

    // Remove off-screen obstacles
    obstacles_.erase(
        std::remove_if(obstacles_.begin(), obstacles_.end(),
                       [aspect](const Obstacle& obs) { return obs.isOffScreen(aspect); }),
        obstacles_.end());

    // Spawn new obstacles
    spawnTimer_ += deltaTime;
    if (spawnTimer_ >= spawnInterval_) {
        spawnObstacle(aspect);
        spawnTimer_ = 0.0f;
    }
}

void ObstacleGenerator::increaseDifficulty(float amount) {
    currentSpeed_ += amount * 0.05f;
    spawnInterval_ = std::max(1.0f, BASE_SPAWN_INTERVAL - (currentSpeed_ - BASE_SPEED) * 0.3f);
}
