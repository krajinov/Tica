#ifndef TICA_GAMESTATE_H
#define TICA_GAMESTATE_H

enum class GameState {
    Menu,
    Playing,
    Dying,    // Bird is falling after a collision
    GameOver
};

class GameStateManager {
public:
    GameStateManager() : currentState_(GameState::Menu) {}

    GameState getCurrentState() const { return currentState_; }
    void setState(GameState state) { currentState_ = state; }

    bool isMenu() const { return currentState_ == GameState::Menu; }
    bool isPlaying() const { return currentState_ == GameState::Playing; }
    bool isDying() const { return currentState_ == GameState::Dying; }
    bool isGameOver() const { return currentState_ == GameState::GameOver; }

private:
    GameState currentState_;
};

#endif // TICA_GAMESTATE_H
