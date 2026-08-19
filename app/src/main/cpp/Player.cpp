#include "Player.h"
#include <algorithm>

Player::Player() {
    reset();
}

void Player::reset() {
    posX_ = -0.5f;
    posY_ = 0.0f;
    velY_ = 0.0f;
    width_ = 0.25f;
    height_ = 0.25f;
}

void Player::jump() {
    velY_ = JUMP_FORCE;
}

void Player::update(float deltaTime) {
    velY_ += GRAVITY * deltaTime;
    velY_ = std::max(velY_, MAX_FALL_SPEED);
    posY_ += velY_ * deltaTime;

    // Soft cap at the top screen edge
    if (posY_ > 2.0f - height_ / 2.0f) {
        posY_ = 2.0f - height_ / 2.0f;
        velY_ = 0.0f;
    }
}

AABB Player::getBoundingBox() const {
    return AABB{
        posX_ - width_ / 2.0f,
        posY_ - height_ / 2.0f,
        posX_ + width_ / 2.0f,
        posY_ + height_ / 2.0f
    };
}
