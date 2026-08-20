#ifndef TICA_JNIBRIDGE_H
#define TICA_JNIBRIDGE_H

struct android_app;

class JniBridge {
public:
    static int getHighScore(android_app* app);
    static void saveHighScore(android_app* app, int score);
    static void updateScoreUI(android_app* app, int score);
    static void showMessageUI(android_app* app, const char* message);
    static void showMilestoneUI(android_app* app, const char* message);
    static void showGameOverUI(android_app* app, int score, int best, bool newRecord);
    static void showMenuUI(android_app* app, int best);

    // Restart control — set by Kotlin UI thread via NativeBridge
    static void setRestartRequested(bool requested);
    static bool isRestartRequested();
};

#endif // TICA_JNIBRIDGE_H
