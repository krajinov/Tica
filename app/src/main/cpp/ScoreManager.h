#ifndef TICA_SCOREMANAGER_H
#define TICA_SCOREMANAGER_H

struct android_app;

class ScoreManager {
public:
    ScoreManager(android_app* app);

    void reset();
    void addScore(int points);
    
    int getCurrentScore() const { return currentScore_; }
    int getHighScore() const { return highScore_; }

private:
    android_app* app_;
    int currentScore_;
    int highScore_;
};

#endif // TICA_SCOREMANAGER_H
