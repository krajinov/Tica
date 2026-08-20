#ifndef TICA_GAMEENGINE_H
#define TICA_GAMEENGINE_H

#include <EGL/egl.h>
#include <memory>
#include <vector>

#include "GameState.h"
#include "Player.h"
#include "ObstacleGenerator.h"
#include "ScoreManager.h"
#include "TextureManager.h"
#include "SpriteRenderer.h"
#include "Shader.h"

struct android_app;

class GameEngine {
public:
    GameEngine(android_app* app);
    ~GameEngine();

    void handleInput();
    void update(float deltaTime);
    void render();

    void onTouchDown();

private:
    void initGL();
    void triggerGameOver();
    void updateRenderArea();
    void resetGame();

    android_app* app_;
    EGLDisplay display_;
    EGLSurface surface_;
    EGLContext context_;
    EGLint width_;
    EGLint height_;

    static constexpr float GAME_OVER_MIN_RESTART_DELAY = 0.6f;  // s
    static constexpr float START_GRACE_DURATION = 0.6f;        // s

    bool shaderNeedsNewProjectionMatrix_;
    float projectionMatrix_[16];

    GameStateManager stateManager_;
    float gameOverElapsed_ = 0.0f;  // Debounce window after a crash
    float graceTimer_ = 0.0f;       // Start-up no-collision window
    float gapSizeMultiplier_ = 1.0f; // Shrinks as the score climbs

    // Death animation state
    float deathVelY_ = 0.0f;        // Bird's fall velocity during death anim
    float dyingTimer_ = 0.0f;       // Time since death started
    float deathTilt_ = 0.0f;        // Bird's rotation during fall (radians)
    float dyingBirdY_ = 0.0f;       // Bird's Y position during death anim
    Player player_;
    ObstacleGenerator obstacleGenerator_;
    ScoreManager scoreManager_;
    
    std::shared_ptr<Shader> shader_;
    std::unique_ptr<TextureManager> textureManager_;
    std::unique_ptr<SpriteRenderer> spriteRenderer_;

    // Textures
    std::shared_ptr<TextureAsset> birdTexture_;
    std::shared_ptr<TextureAsset> pipeTexture_;
    std::shared_ptr<TextureAsset> backgroundTexture_;
};

#endif // TICA_GAMEENGINE_H
