#include "ScoreManager.h"
#include "JniBridge.h"

ScoreManager::ScoreManager(android_app* app) : app_(app), currentScore_(0), highScore_(0) {
    highScore_ = JniBridge::getHighScore(app_);
}

void ScoreManager::reset() {
    currentScore_ = 0;
    highScore_ = JniBridge::getHighScore(app_);
}

void ScoreManager::addScore(int points) {
    currentScore_ += points;
    if (currentScore_ > highScore_) {
        highScore_ = currentScore_;
        JniBridge::saveHighScore(app_, highScore_);
    }
}
