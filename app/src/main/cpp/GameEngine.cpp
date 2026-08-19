#include "GameEngine.h"
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <GLES3/gl3.h>
#include <cassert>
#include <algorithm>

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
    stateManager_.setState(GameState::Menu);
    JniBridge::updateScoreUI(app_, 0);
    JniBridge::showMessageUI(app_, "Tap to Start!");
}

void GameEngine::onTouchDown() {
    if (stateManager_.isMenu()) {
        stateManager_.setState(GameState::Playing);
        JniBridge::showMessageUI(app_, "");
        player_.jump();
    } else if (stateManager_.isPlaying()) {
        player_.jump();
    } else if (stateManager_.isGameOver()) {
        resetGame();
        stateManager_.setState(GameState::Playing);
        JniBridge::showMessageUI(app_, "");
    }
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
    android_app_clear_key_events(inputBuffer);
}

void GameEngine::update(float deltaTime) {
    if (deltaTime > 0.05f) deltaTime = 0.05f;

    if (stateManager_.isPlaying()) {
        float aspect = (float)width_ / height_;

        player_.update(deltaTime);
        obstacleGenerator_.update(deltaTime, aspect);

        // Score check & Collision check
        for (auto& obs : obstacleGenerator_.getObstacles()) {
            // Check collision
            if (CollisionDetector::checkCollision(player_, obs)) {
                stateManager_.setState(GameState::GameOver);
                JniBridge::showMessageUI(app_, "GAME OVER\nTap to restart");
                break;
            }

            // Check score
            if (!obs.isPassed() && player_.getX() > obs.getX()) {
                obs.setPassed();
                scoreManager_.addScore(1);
                JniBridge::updateScoreUI(app_, scoreManager_.getCurrentScore());
                
                int currentScore = scoreManager_.getCurrentScore();
                if (currentScore > 0 && currentScore % 10 == 0) {
                    JniBridge::showMessageUI(app_, "10 gates in a row!");
                } else if (currentScore % 10 == 1) {
                    JniBridge::showMessageUI(app_, "");
                }

                obstacleGenerator_.increaseDifficulty(1.0f);
            }
        }

        // Check ground collision
        if (CollisionDetector::checkGroundCollision(player_)) {
            stateManager_.setState(GameState::GameOver);
            JniBridge::showMessageUI(app_, "GAME OVER\nTap to restart");
        }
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

    glClear(GL_COLOR_BUFFER_BIT);

    float aspect = (float)width_ / height_;

    // 1. Draw Background (stretched)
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

    // 3. Draw Player
    spriteRenderer_->drawSprite(birdTexture_, player_.getX(), player_.getY(), player_.getWidth(), player_.getHeight(), projectionMatrix_);

    // Swap buffers
    auto swapResult = eglSwapBuffers(display_, surface_);
    assert(swapResult == EGL_TRUE);
}
