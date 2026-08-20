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
