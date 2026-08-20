#include "JniBridge.h"
#include <atomic>
#include <jni.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include "AndroidOut.h"

namespace {

struct CachedJniIds {
    jmethodID getHighScore = nullptr;
    jmethodID saveHighScore = nullptr;
    jmethodID updateScoreUI = nullptr;
    jmethodID showMessageUI = nullptr;
    jmethodID showMilestoneMessage = nullptr;
    jmethodID showGameOverUI = nullptr;
    jmethodID showMenuUI = nullptr;
};

static CachedJniIds g_cachedJniIds;

jclass GetActivityClass(JNIEnv* env, jobject activityObj) {
    return env->GetObjectClass(activityObj);
}

jmethodID GetMethodID(JNIEnv* env, jclass clazz, const char* name, const char* signature) {
    jmethodID id = env->GetMethodID(clazz, name, signature);
    if (!id) {
        aout << "Method not found: " << name << " " << signature << std::endl;
    }
    return id;
}

const CachedJniIds& CacheJniIds(JNIEnv* env, jobject activityObj) {
    if (g_cachedJniIds.getHighScore != nullptr) {
        return g_cachedJniIds;
    }

    jclass activityClass = GetActivityClass(env, activityObj);
    g_cachedJniIds.getHighScore = GetMethodID(env, activityClass, "getHighScore", "()I");
    g_cachedJniIds.saveHighScore = GetMethodID(env, activityClass, "saveHighScore", "(I)V");
    g_cachedJniIds.updateScoreUI = GetMethodID(env, activityClass, "updateScoreUI", "(I)V");
    g_cachedJniIds.showMessageUI = GetMethodID(env, activityClass, "showMessageUI", "(Ljava/lang/String;)V");
    g_cachedJniIds.showMilestoneMessage = GetMethodID(env, activityClass, "showMilestoneMessage", "(I)V");
    g_cachedJniIds.showGameOverUI = GetMethodID(env, activityClass, "showGameOverUI", "(IIZ)V");
    g_cachedJniIds.showMenuUI = GetMethodID(env, activityClass, "showMenuUI", "(I)V");
    env->DeleteLocalRef(activityClass);

    return g_cachedJniIds;
}

struct JniEnvScope {
    android_app* app;
    JNIEnv* env = nullptr;
    bool needDetach = false;

    explicit JniEnvScope(android_app* app) : app(app) {
        jint res = app->activity->vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
        if (res == JNI_EDETACHED) {
            res = app->activity->vm->AttachCurrentThread(&env, nullptr);
            if (res == JNI_OK) {
                needDetach = true;
            } else {
                aout << "Failed to attach thread to JVM" << std::endl;
                env = nullptr;
            }
        }
    }

    ~JniEnvScope() {
        if (needDetach) {
            app->activity->vm->DetachCurrentThread();
        }
    }
};

} // namespace

int JniBridge::getHighScore(android_app* app) {
    JniEnvScope scope(app);
    if (!scope.env) return 0;

    JNIEnv* env = scope.env;
    jobject activityObj = app->activity->javaGameActivity;
    const CachedJniIds& ids = CacheJniIds(env, activityObj);

    if (!ids.getHighScore) return 0;
    return env->CallIntMethod(activityObj, ids.getHighScore);
}

void JniBridge::saveHighScore(android_app* app, int score) {
    JniEnvScope scope(app);
    if (!scope.env) return;

    JNIEnv* env = scope.env;
    jobject activityObj = app->activity->javaGameActivity;
    const CachedJniIds& ids = CacheJniIds(env, activityObj);

    if (ids.saveHighScore) {
        env->CallVoidMethod(activityObj, ids.saveHighScore, score);
    }
}

void JniBridge::updateScoreUI(android_app* app, int score) {
    JniEnvScope scope(app);
    if (!scope.env) return;

    JNIEnv* env = scope.env;
    jobject activityObj = app->activity->javaGameActivity;
    const CachedJniIds& ids = CacheJniIds(env, activityObj);

    if (ids.updateScoreUI) {
        env->CallVoidMethod(activityObj, ids.updateScoreUI, score);
    }
}

void JniBridge::showMessageUI(android_app* app, const char* message) {
    JniEnvScope scope(app);
    if (!scope.env) return;

    JNIEnv* env = scope.env;
    jobject activityObj = app->activity->javaGameActivity;
    const CachedJniIds& ids = CacheJniIds(env, activityObj);

    if (ids.showMessageUI) {
        jstring jMsg = env->NewStringUTF(message);
        env->CallVoidMethod(activityObj, ids.showMessageUI, jMsg);
        env->DeleteLocalRef(jMsg);
    }
}

void JniBridge::showMilestoneUI(android_app* app, int gates) {
    JniEnvScope scope(app);
    if (!scope.env) return;

    JNIEnv* env = scope.env;
    jobject activityObj = app->activity->javaGameActivity;
    const CachedJniIds& ids = CacheJniIds(env, activityObj);

    if (ids.showMilestoneMessage) {
        env->CallVoidMethod(activityObj, ids.showMilestoneMessage, gates);
    }
}

void JniBridge::showGameOverUI(android_app* app, int score, int best, bool newRecord) {
    JniEnvScope scope(app);
    if (!scope.env) return;

    JNIEnv* env = scope.env;
    jobject activityObj = app->activity->javaGameActivity;
    const CachedJniIds& ids = CacheJniIds(env, activityObj);

    if (ids.showGameOverUI) {
        env->CallVoidMethod(activityObj, ids.showGameOverUI, score, best, (jboolean)newRecord);
    }
}

void JniBridge::showMenuUI(android_app* app, int best) {
    JniEnvScope scope(app);
    if (!scope.env) return;

    JNIEnv* env = scope.env;
    jobject activityObj = app->activity->javaGameActivity;
    const CachedJniIds& ids = CacheJniIds(env, activityObj);

    if (ids.showMenuUI) {
        env->CallVoidMethod(activityObj, ids.showMenuUI, best);
    }
}

// ============================================================
// NativeBridge static methods — called by Kotlin/Java
// ============================================================

// Thread-safe restart flag: written by Kotlin UI thread, read by native game loop.
static std::atomic<bool> g_restartRequested{false};

extern "C" {

JNIEXPORT void JNICALL
Java_com_delminiusapps_tica_NativeBridge_nativeRestartGame(JNIEnv*, jobject) {
    g_restartRequested.store(true, std::memory_order_release);
    aout << "[NativeBridge] Restart requested ✓" << std::endl;
}

} // extern "C"

bool JniBridge::isRestartRequested() {
    return g_restartRequested.load(std::memory_order_acquire);
}

void JniBridge::setRestartRequested(bool requested) {
    g_restartRequested.store(requested, std::memory_order_release);
}
