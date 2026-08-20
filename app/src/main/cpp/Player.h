#ifndef TICA_PLAYER_H
#define TICA_PLAYER_H

struct AABB {
    float minX, minY;
    float maxX, maxY;
};

class Player {
public:
    Player();

    void reset();
    void jump();
    void update(float deltaTime);

    float getX() const { return posX_; }
    float getY() const { return posY_; }
    float getWidth() const { return width_; }
    float getHeight() const { return height_; }
    float getVelY() const { return velY_; }

    AABB getBoundingBox() const;

private:
    float posX_;
    float posY_;
    float velY_;
    float width_;
    float height_;

    static constexpr float GRAVITY = -11.0f;
    static constexpr float JUMP_FORCE = 4.8f;
    static constexpr float MAX_FALL_SPEED = -12.0f;
};

#endif // TICA_PLAYER_H
