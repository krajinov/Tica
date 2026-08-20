#include "ObstacleGenerator.h"
#include <chrono>
#include <algorithm>

ObstacleGenerator::ObstacleGenerator()
    : rng_(std::chrono::system_clock::now().time_since_epoch().count()),
      centerStartDist_(-0.35f, 0.35f),
      gapCenterStepDist_(-0.3f, 0.3f),
      gapSizeDist_(0.85f, 1.1f)
{
    reset();
}

void ObstacleGenerator::reset() {
    obstacles_.clear();
    spawnTimer_ = 0.0f;
    spawnInterval_ = BASE_SPAWN_INTERVAL;
    currentSpeed_ = BASE_SPEED;
    gapMultiplier_ = 1.0f;
    spawnIndex_ = 0;
    rng_.seed(std::chrono::system_clock::now().time_since_epoch().count());
    currentCenterY_ = centerStartDist_(rng_);
}

void ObstacleGenerator::spawnObstacle(float aspect) {
    float startX = 2.0f * aspect + OBSTACLE_WIDTH;

    // Random walk around the current gap center; every 7th gate makes a larger
    // move so long runs keep a sense of variety without feeling unfair.
    float step = gapCenterStepDist_(rng_);
    if (spawnIndex_ > 0 && spawnIndex_ % 7 == 0) {
        step *= 2.5f;
    }
    currentCenterY_ = std::clamp(currentCenterY_ + step, -0.7f, 0.7f);

    float gapSize = std::max(MIN_GAP_SIZE, gapSizeDist_(rng_) * gapMultiplier_);
    obstacles_.emplace_back(startX, currentCenterY_, gapSize, OBSTACLE_WIDTH);
    ++spawnIndex_;
}

void ObstacleGenerator::update(float deltaTime, float aspect) {
    for (auto& obs : obstacles_) {
        obs.update(deltaTime, currentSpeed_);
    }

    obstacles_.erase(
        std::remove_if(obstacles_.begin(), obstacles_.end(),
                       [aspect](const Obstacle& obs) { return obs.isOffScreen(aspect); }),
        obstacles_.end());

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

void ObstacleGenerator::setGapMultiplier(float multiplier) {
    gapMultiplier_ = multiplier;
}
