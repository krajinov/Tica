#include "JniBridge.h"
#include <jni.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include "AndroidOut.h"

static JNIEnv* getJniEnv(android_app* app, bool& outNeedDetach) {
    JNIEnv* env = nullptr;
    outNeedDetach = false;
    jint res = app->activity->vm->GetEnv((void**)&env, JNI_VERSION_1_6);
    if (res == JNI_EDETACHED) {
        res = app->activity->vm->AttachCurrentThread(&env, nullptr);
        if (res == JNI_OK) {
            outNeedDetach = true;
        } else {
            aout << "Failed to attach thread to JVM" << std::endl;
        }
    }
    return env;
}

int JniBridge::getHighScore(android_app* app) {
    bool needDetach = false;
    JNIEnv* env = getJniEnv(app, needDetach);
    if (!env) return 0;

    jobject activityObj = app->activity->javaGameActivity;
    jclass activityClass = env->GetObjectClass(activityObj);
    jmethodID getHighScoreMethod = env->GetMethodID(activityClass, "getHighScore", "()I");

    int highScore = 0;
    if (getHighScoreMethod) {
        highScore = env->CallIntMethod(activityObj, getHighScoreMethod);
    } else {
        aout << "Method getHighScore not found" << std::endl;
    }

    env->DeleteLocalRef(activityClass);
    if (needDetach) {
        app->activity->vm->DetachCurrentThread();
    }
    return highScore;
}

void JniBridge::saveHighScore(android_app* app, int score) {
    bool needDetach = false;
    JNIEnv* env = getJniEnv(app, needDetach);
    if (!env) return;

    jobject activityObj = app->activity->javaGameActivity;
    jclass activityClass = env->GetObjectClass(activityObj);
    jmethodID saveHighScoreMethod = env->GetMethodID(activityClass, "saveHighScore", "(I)V");

    if (saveHighScoreMethod) {
        env->CallVoidMethod(activityObj, saveHighScoreMethod, score);
    } else {
        aout << "Method saveHighScore not found" << std::endl;
    }

    env->DeleteLocalRef(activityClass);
    if (needDetach) {
        app->activity->vm->DetachCurrentThread();
    }
}

void JniBridge::updateScoreUI(android_app* app, int score) {
    bool needDetach = false;
    JNIEnv* env = getJniEnv(app, needDetach);
    if (!env) return;

    jobject activityObj = app->activity->javaGameActivity;
    jclass activityClass = env->GetObjectClass(activityObj);
    jmethodID updateScoreMethod = env->GetMethodID(activityClass, "updateScoreUI", "(I)V");

    if (updateScoreMethod) {
        env->CallVoidMethod(activityObj, updateScoreMethod, score);
    } else {
        aout << "Method updateScoreUI not found" << std::endl;
    }

    env->DeleteLocalRef(activityClass);
    if (needDetach) {
        app->activity->vm->DetachCurrentThread();
    }
}

void JniBridge::showMessageUI(android_app* app, const char* message) {
    bool needDetach = false;
    JNIEnv* env = getJniEnv(app, needDetach);
    if (!env) return;

    jobject activityObj = app->activity->javaGameActivity;
    jclass activityClass = env->GetObjectClass(activityObj);
    jmethodID showMessageMethod = env->GetMethodID(activityClass, "showMessageUI", "(Ljava/lang/String;)V");

    if (showMessageMethod) {
        jstring jMsg = env->NewStringUTF(message);
        env->CallVoidMethod(activityObj, showMessageMethod, jMsg);
        env->DeleteLocalRef(jMsg);
    } else {
        aout << "Method showMessageUI not found" << std::endl;
    }

    env->DeleteLocalRef(activityClass);
    if (needDetach) {
        app->activity->vm->DetachCurrentThread();
    }
}

void JniBridge::showMilestoneUI(android_app* app, const char* message) {
    bool needDetach = false;
    JNIEnv* env = getJniEnv(app, needDetach);
    if (!env) return;

    jobject activityObj = app->activity->javaGameActivity;
    jclass activityClass = env->GetObjectClass(activityObj);
    jmethodID showMilestoneMethod = env->GetMethodID(
        activityClass, "showMilestoneMessage", "(I)V");

    if (showMilestoneMethod) {
        // Parse the gate count from the message (e.g., "25")
        int gates = atoi(message);
        env->CallVoidMethod(activityObj, showMilestoneMethod, gates);
    } else {
        aout << "Method showMilestoneMessage not found" << std::endl;
    }

    env->DeleteLocalRef(activityClass);
    if (needDetach) {
        app->activity->vm->DetachCurrentThread();
    }
}

void JniBridge::showGameOverUI(android_app* app, int score, int best, bool newRecord) {
    bool needDetach = false;
    JNIEnv* env = getJniEnv(app, needDetach);
    if (!env) return;

    jobject activityObj = app->activity->javaGameActivity;
    jclass activityClass = env->GetObjectClass(activityObj);
    jmethodID showGameOverMethod = env->GetMethodID(activityClass, "showGameOverUI", "(IIZ)V");

    if (showGameOverMethod) {
        env->CallVoidMethod(activityObj, showGameOverMethod, score, best, (jboolean)newRecord);
    } else {
        aout << "Method showGameOverUI not found" << std::endl;
    }

    env->DeleteLocalRef(activityClass);
    if (needDetach) {
        app->activity->vm->DetachCurrentThread();
    }
}

void JniBridge::showMenuUI(android_app* app, int best) {
    bool needDetach = false;
    JNIEnv* env = getJniEnv(app, needDetach);
    if (!env) return;

    jobject activityObj = app->activity->javaGameActivity;
    jclass activityClass = env->GetObjectClass(activityObj);
    jmethodID showMenuMethod = env->GetMethodID(activityClass, "showMenuUI", "(I)V");

    if (showMenuMethod) {
        env->CallVoidMethod(activityObj, showMenuMethod, best);
    } else {
        aout << "Method showMenuUI not found" << std::endl;
    }

    env->DeleteLocalRef(activityClass);
    if (needDetach) {
        app->activity->vm->DetachCurrentThread();
    }
}

// ============================================================
// NativeBridge static methods — called by Kotlin/Java
// ============================================================

static jobject g_restartCallbackRef = nullptr;  // WeakReference to MainActivity
static bool g_restartRequested = false;  // Thread-safe restart flag

extern "C" {

JNIEXPORT void JNICALL
Java_com_delminiusapps_tica_NativeBridge_nativeInitProcess(JNIEnv* env, jobject, jobject context) {
    // Store context if needed for future use
}

JNIEXPORT void JNICALL
Java_com_delminiusapps_tica_NativeBridge_nativeRestartGame(JNIEnv*, jobject) {
    // Set the restart flag — the game engine's update loop will pick it up
    g_restartRequested = true;
    aout << "[NativeBridge] Restart requested ✓" << std::endl;
}

JNIEXPORT jboolean JNICALL
Java_com_delminiusapps_tica_NativeBridge_isRestartRequested(JNIEnv*, jobject) {
    return (jboolean)g_restartRequested;
}

} // extern "C"

// Helper called from GameEngine to check and clear the restart flag
bool JniBridge::isRestartRequested() {
    return g_restartRequested;
}

void JniBridge::setRestartRequested(bool requested) {
    g_restartRequested = requested;
}
