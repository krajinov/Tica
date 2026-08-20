#include "GameEngine.h"
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <GLES3/gl3.h>
#include <cassert>
#include <algorithm>
#include <cmath>
#include <string>

#include "AndroidOut.h"
#include "Utility.h"
#include "CollisionDetector.h"
#include "JniBridge.h"

static const char *vertexShaderSource = R"vertex(#version 300 es
in vec3 inPosition;
in vec2 inUV;
out vec2 fragUV;
uniform mat4 uProjection;
void main() {
    fragUV = inUV;
    gl_Position = uProjection * vec4(inPosition, 1.0);
}
)vertex";

static const char *fragmentShaderSource = R"fragment(#version 300 es
precision mediump float;
in vec2 fragUV;
uniform sampler2D uTexture;
out vec4 outColor;
void main() {
    outColor = texture(uTexture, fragUV);
}
)fragment";

#define SKY_BLUE 135 / 255.f, 206 / 255.f, 235 / 255.f, 1

GameEngine::GameEngine(android_app* app)
    : app_(app),
      display_(EGL_NO_DISPLAY),
      surface_(EGL_NO_SURFACE),
      context_(EGL_NO_CONTEXT),
      width_(0),
      height_(0),
      shaderNeedsNewProjectionMatrix_(true),
      scoreManager_(app) {
    
    initGL();

    // Create shader
    shader_ = std::shared_ptr<Shader>(Shader::loadShader(
        vertexShaderSource, fragmentShaderSource, "inPosition", "inUV", "uProjection"
    ));
    assert(shader_);
    shader_->activate();

    // Create Managers
    textureManager_ = std::make_unique<TextureManager>(app_->activity->assetManager);
    spriteRenderer_ = std::make_unique<SpriteRenderer>(shader_);

    // Load textures
    birdTexture_ = textureManager_->getTexture("bird.png");
    pipeTexture_ = textureManager_->getTexture("pipe.png");
    backgroundTexture_ = textureManager_->getTexture("background.png");

    resetGame();
}

GameEngine::~GameEngine() {
    if (display_ != EGL_NO_DISPLAY) {
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (context_ != EGL_NO_CONTEXT) {
            eglDestroyContext(display_, context_);
        }
        if (surface_ != EGL_NO_SURFACE) {
            eglDestroySurface(display_, surface_);
        }
        eglTerminate(display_);
    }
}

void GameEngine::initGL() {
    constexpr EGLint attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_BLUE_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_RED_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE
    };

    auto display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(display, nullptr, nullptr);

    EGLint numConfigs;
    eglChooseConfig(display, attribs, nullptr, 0, &numConfigs);

    std::unique_ptr<EGLConfig[]> supportedConfigs(new EGLConfig[numConfigs]);
    eglChooseConfig(display, attribs, supportedConfigs.get(), numConfigs, &numConfigs);

    auto config = *std::find_if(
        supportedConfigs.get(),
        supportedConfigs.get() + numConfigs,
        [&display](const EGLConfig &cfg) {
            EGLint red, green, blue, depth;
            if (eglGetConfigAttrib(display, cfg, EGL_RED_SIZE, &red)
                && eglGetConfigAttrib(display, cfg, EGL_GREEN_SIZE, &green)
                && eglGetConfigAttrib(display, cfg, EGL_BLUE_SIZE, &blue)
                && eglGetConfigAttrib(display, cfg, EGL_DEPTH_SIZE, &depth)) {
                return red == 8 && green == 8 && blue == 8 && depth == 24;
            }
            return false;
        }
    );

    EGLSurface surface = eglCreateWindowSurface(display, config, app_->window, nullptr);
    EGLint contextAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext context = eglCreateContext(display, config, nullptr, contextAttribs);

    auto madeCurrent = eglMakeCurrent(display, surface, surface, context);
    assert(madeCurrent);

    display_ = display;
    surface_ = surface;
    context_ = context;

    width_ = -1;
    height_ = -1;

    glClearColor(SKY_BLUE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void GameEngine::updateRenderArea() {
    EGLint width;
    eglQuerySurface(display_, surface_, EGL_WIDTH, &width);

    EGLint height;
    eglQuerySurface(display_, surface_, EGL_HEIGHT, &height);

    if (width != width_ || height != height_) {
        width_ = width;
        height_ = height;
        glViewport(0, 0, width, height);
        shaderNeedsNewProjectionMatrix_ = true;
    }
}

void GameEngine::resetGame() {
    player_.reset();
    obstacleGenerator_.reset();
    scoreManager_.reset();
    gameOverElapsed_ = 0.0f;
    graceTimer_ = START_GRACE_DURATION;
    gapSizeMultiplier_ = 1.0f;
    stateManager_.setState(GameState::Menu);
    JniBridge::showMenuUI(app_, scoreManager_.getHighScore());
}

void GameEngine::triggerGameOver() {
    // Start the death animation — bird falls before the UI panel appears.
    stateManager_.setState(GameState::Dying);
    dyingTimer_ = 0.0f;
    dyingBirdY_ = player_.getY();
    deathVelY_ = player_.getVelY() * 0.3f;  // Inherit some upward momentum
    deathTilt_ = 0.0f;
}

void GameEngine::onTouchDown() {
    if (stateManager_.isMenu()) {
        stateManager_.setState(GameState::Playing);
        obstacleGenerator_.reset();
        player_.reset();
        player_.jump();
        scoreManager_.reset();
        gameOverElapsed_ = 0.0f;
        graceTimer_ = START_GRACE_DURATION;
        JniBridge::updateScoreUI(app_, 0);
    } else if (stateManager_.isPlaying()) {
        player_.jump();
    } else if (stateManager_.isGameOver()) {
        // Debounce: the same press that ended the run must not restart it.
        if (gameOverElapsed_ >= GAME_OVER_MIN_RESTART_DELAY) {
            resetGame();
        }
    }
    // Taps during Dying are intentionally ignored — the death animation must play out.
}

void GameEngine::handleInput() {
    auto *inputBuffer = android_app_swap_input_buffers(app_);
    if (!inputBuffer) {
        return;
    }

    for (auto i = 0; i < inputBuffer->motionEventsCount; i++) {
        auto &motionEvent = inputBuffer->motionEvents[i];
        auto action = motionEvent.action;
        switch (action & AMOTION_EVENT_ACTION_MASK) {
            case AMOTION_EVENT_ACTION_DOWN:
            case AMOTION_EVENT_ACTION_POINTER_DOWN:
                onTouchDown();
                break;
        }
    }
    android_app_clear_motion_events(inputBuffer);

    // Key events (e.g. BACK) are intentionally swallowed: Tica is tap-only and
    // GameActivity already handles BACK to reveal the system bars.
    android_app_clear_key_events(inputBuffer);
}

void GameEngine::update(float deltaTime) {
    if (deltaTime > 0.05f) deltaTime = 0.05f;

    // Handle explicit restart from UI (Retry button) — higher priority than all other states.
    if (JniBridge::isRestartRequested()) {
        JniBridge::setRestartRequested(false);
        resetGame();
        return;
    }

    if (stateManager_.isDying()) {
        dyingTimer_ += deltaTime;

        // Apply gravity to the falling bird (no flap allowed during death).
        constexpr float DEATH_GRAVITY = -12.0f;  // Heavier than normal for drama
        deathVelY_ += DEATH_GRAVITY * deltaTime;
        deathVelY_ = std::max(deathVelY_, -15.0f);  // Cap fall speed

        dyingBirdY_ += deathVelY_ * deltaTime;

        // Tilt bird nose-down over ~0.3 seconds
        deathTilt_ = std::min(deathTilt_ + deltaTime * 2.5f, 1.57f);  // ~π/2

        // Check if bird hit the ground or timeout reached
        if (dyingBirdY_ <= -1.8f || dyingTimer_ >= 0.8f) {
            stateManager_.setState(GameState::GameOver);
            gameOverElapsed_ = 0.0f;
            int score = scoreManager_.getCurrentScore();
            int best = scoreManager_.getHighScore();
            bool newRecord = score > 0 && score >= best;
            JniBridge::showGameOverUI(app_, score, best, newRecord);
        }
        return;
    }

    if (stateManager_.isGameOver()) {
        gameOverElapsed_ += deltaTime;
        return;
    }

    if (stateManager_.isMenu()) {
        return;
    }

    // Playing
    if (graceTimer_ > 0.0f) {
        graceTimer_ -= deltaTime;
    }

    float aspect = (float)width_ / height_;

    player_.update(deltaTime);
    obstacleGenerator_.update(deltaTime, aspect);
    obstacleGenerator_.setGapMultiplier(gapSizeMultiplier_);

    // Score check & Collision check
    for (auto& obs : obstacleGenerator_.getObstacles()) {
        // Check collision (skipped during the start-up grace window)
        if (graceTimer_ <= 0.0f && CollisionDetector::checkCollision(player_, obs)) {
            triggerGameOver();
            return;
        }

        // Check score
        if (!obs.isPassed() && player_.getX() > obs.getX()) {
            obs.setPassed();
            scoreManager_.addScore(1);

            int currentScore = scoreManager_.getCurrentScore();

            // Throttle HUD updates instead of forcing a JNI call per gate.
            if (currentScore % 5 == 0 || currentScore <= 4) {
                JniBridge::updateScoreUI(app_, currentScore);
            }

            if (currentScore > 0 && currentScore % 10 == 0) {
                JniBridge::showMessageUI(app_, (std::to_string(currentScore) + " gates!").c_str());
                // Show milestone messages at 25, 50, 75, 100+ gates with variety
                if (currentScore % 25 == 0) {
                    JniBridge::showMilestoneUI(app_, std::to_string(currentScore).c_str());
                }
            }

            obstacleGenerator_.increaseDifficulty(1.0f);
            gapSizeMultiplier_ = std::max(0.82f, 1.0f - currentScore * 0.003f);
        }
    }

    // Check ground collision
    if (CollisionDetector::checkGroundCollision(player_)) {
        triggerGameOver();
    }
}

void GameEngine::render() {
    updateRenderArea();

    if (shaderNeedsNewProjectionMatrix_) {
        float aspect = (float)width_ / height_;
        Utility::buildOrthographicMatrix(
            projectionMatrix_,
            2.0f, // Half height
            aspect,
            -1.0f,
            1.0f
        );
        shaderNeedsNewProjectionMatrix_ = false;
    }

    // Ping-pong sky lightening (0 -> 1 -> 0) so the color eases back instead
    // of snapping when the raw fmod cycle wraps.
    float cycle = std::fmod(scoreManager_.getCurrentScore() * 0.0042f, 2.0f);
    float hueShift = cycle < 1.0f ? cycle : 2.0f - cycle;
    glClearColor(
        0.53f + (1.0f - 0.53f) * hueShift,
        0.81f + (1.0f - 0.81f) * hueShift,
        0.92f + (1.0f - 0.92f) * hueShift,
        1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    float aspect = (float)width_ / height_;

    // 1. Draw Background (stretched)
    spriteRenderer_->setRotation(0.0f);
    spriteRenderer_->drawSprite(backgroundTexture_, 0.0f, 0.0f, 4.0f * aspect, 4.0f, projectionMatrix_);

    // 2. Draw Obstacles
    for (const auto& obs : obstacleGenerator_.getObstacles()) {
        AABB topBox = obs.getTopPipeBoundingBox();
        float topHeight = topBox.maxY - topBox.minY;
        float topY = topBox.minY + topHeight / 2.0f;
        spriteRenderer_->drawSprite(pipeTexture_, obs.getX(), topY, obs.getWidth(), topHeight, projectionMatrix_);

        AABB bottomBox = obs.getBottomPipeBoundingBox();
        float bottomHeight = bottomBox.maxY - bottomBox.minY;
        float bottomY = bottomBox.minY + bottomHeight / 2.0f;
        spriteRenderer_->drawSprite(pipeTexture_, obs.getX(), bottomY, obs.getWidth(), bottomHeight, projectionMatrix_);
    }

    // Draw Player (tilted by vertical velocity, facing right via scaleX=-1)
    // During Dying state, use the falling bird's Y from the death animation.
    float birdX = player_.getX();
    float birdY = stateManager_.isDying() ? dyingBirdY_ : player_.getY();
    float birdTilt;
    if (stateManager_.isDying()) {
        birdTilt = deathTilt_;  // Use the death-animation tilt
    } else {
        birdTilt = std::clamp(player_.getVelY() * 0.15f, -0.45f, 1.1f) - 0.25f;
    }
    spriteRenderer_->setRotation(birdTilt);
    spriteRenderer_->setScaleX(-1.0f);
    spriteRenderer_->drawSprite(birdTexture_, birdX, birdY, player_.getWidth(), player_.getHeight(), projectionMatrix_);
    spriteRenderer_->setScaleX(1.0f);
    spriteRenderer_->setRotation(0.0f);

    // Swap buffers
    auto swapResult = eglSwapBuffers(display_, surface_);
    assert(swapResult == EGL_TRUE);
}
