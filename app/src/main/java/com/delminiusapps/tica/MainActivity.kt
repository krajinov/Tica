package com.delminiusapps.tica

import android.animation.ValueAnimator
import android.content.Context
import android.content.res.ColorStateList
import android.os.Build
import android.os.Bundle
import android.view.HapticFeedbackConstants
import android.view.View
import android.view.ViewGroup
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.animation.AnimationUtils
import android.view.animation.DecelerateInterpolator
import android.widget.TextView
import androidx.annotation.Keep
import androidx.core.content.ContextCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import androidx.datastore.core.DataStore
import androidx.datastore.preferences.core.Preferences
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.intPreferencesKey
import androidx.datastore.preferences.preferencesDataStore
import com.google.androidgamesdk.GameActivity
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking

/** Native bridge between Kotlin and C++ game engine. */
object NativeBridge {
    init {
        System.loadLibrary("tica")
    }

    /** Request a game restart from the UI thread. */
    @JvmStatic
    fun restartGame() {
        nativeRestartGame()
    }

    private external fun nativeRestartGame()
}

private val Context.dataStore: DataStore<Preferences> by preferencesDataStore(name = "tica_settings")

/**
 * Native GameActivity with a lightweight UI overlay drawn above the GL surface.
 *
 * The engine renders to the native surface view provided by GameActivity. The
 * overlay is added with addContentView so it never replaces that surface, and it
 * must stay non-clickable so taps pass through to the native input filter.
 *
 * Every JNI update is marshaled to the main thread with runOnUiThread, and view
 * visibility is tracked so the 60 Hz engine loop never triggers redundant layout
 * passes.
 */
class MainActivity : GameActivity() {

  private val highScoreKey = intPreferencesKey("high_score")

  // Cached view references (the native render thread never touches views directly).
  private lateinit var rootView: View
  private lateinit var scoreTextView: TextView
  private lateinit var toastTextView: TextView
  private lateinit var menuContainer: View
  private lateinit var menuBestTextView: TextView
  private lateinit var tapToStartText: TextView
  private lateinit var scrim: View
  private lateinit var gameOverContainer: View
  private lateinit var finalScoreTextView: TextView
  private lateinit var finalBestTextView: TextView
  private lateinit var newBestBadge: View
  private lateinit var retryButton: View
  private lateinit var bestHudTextView: TextView
  private lateinit var medalRow: View
  private lateinit var medalView: View
  private lateinit var medalLabel: TextView

  // Tracked visibility state to keep layout passes to the absolute minimum.
  private var scoreVisible = false
  private var toastVisible = false
  private var panelVisible = false
  private var lastScore = -1

  // Cached best score for the in-game HUD label (avoids a blocking DataStore
  // read on every game start).
  @Volatile
  private var cachedBest = 0

  // ValueAnimator for the game-over count-up; cancelled when the panel hides.
  private var scoreCountAnimator: ValueAnimator? = null

  // Cached animations to avoid re-parsing XML resources on every event.
  private var scorePopAnimation: android.view.animation.Animation? = null
  private var retryPressAnimation: android.view.animation.Animation? = null
  private var badgePopAnimation: android.view.animation.Animation? = null
  private var scoreCountUpAnimation: android.view.animation.Animation? = null
  private var pulseAnimation: android.view.animation.Animation? = null

  // Milestone messages for variety
  private val milestoneMessages = listOf(
    "On fire! 🔥",
    "Unstoppable! ⚡",
    "Legendary! 👑",
    "Incredible! 🌟",
    "Amazing! ✨",
    "Fantastic! 🎯"
  )

  // Medal tiers for the game-over panel (checked highest tier first).
  private data class Medal(val minScore: Int, val labelRes: Int, val colorRes: Int)

  private val medals = listOf(
      Medal(100, R.string.medal_platinum, R.color.medal_platinum),
      Medal(50, R.string.medal_gold, R.color.medal_gold),
      Medal(25, R.string.medal_silver, R.color.medal_silver),
      Medal(10, R.string.medal_bronze, R.color.medal_bronze)
  )

  private val hideToastRunnable = Runnable {
    toastTextView.animate().cancel()
    toastTextView.animate()
        .alpha(0f)
        .setDuration(200)
        .withEndAction {
          setVisible(toastTextView, false)
          toastTextView.alpha = 1f
          toastVisible = false
        }
        .start()
  }

  override fun onCreate(savedInstanceState: Bundle?) {
    super.onCreate(savedInstanceState)

    val content = layoutInflater.inflate(R.layout.activity_main, null)
    rootView = content

    scoreTextView = rootView.findViewById(R.id.scoreText)
    toastTextView = rootView.findViewById(R.id.toastText)
    menuContainer = rootView.findViewById(R.id.menuContainer)
    menuBestTextView = rootView.findViewById(R.id.menuBestText)
    tapToStartText = rootView.findViewById(R.id.tapToStartText)
    scrim = rootView.findViewById(R.id.scrim)
    gameOverContainer = rootView.findViewById(R.id.gameOverContainer)
    finalScoreTextView = rootView.findViewById(R.id.finalScoreText)
    finalBestTextView = rootView.findViewById(R.id.finalBestText)
    newBestBadge = rootView.findViewById(R.id.newBestBadge)
    retryButton = rootView.findViewById(R.id.retryButton)
    bestHudTextView = rootView.findViewById(R.id.bestHudText)
    medalRow = rootView.findViewById(R.id.medalRow)
    medalView = rootView.findViewById(R.id.medalView)
    medalLabel = rootView.findViewById(R.id.medalLabel)

    // Retry button click listener
    // Load animations once and reuse them.
    scorePopAnimation = AnimationUtils.loadAnimation(this, R.anim.score_pop)
    retryPressAnimation = AnimationUtils.loadAnimation(this, R.anim.retry_press)
    badgePopAnimation = AnimationUtils.loadAnimation(this, R.anim.badge_pop)
    scoreCountUpAnimation = AnimationUtils.loadAnimation(this, R.anim.score_count_up)
    pulseAnimation = AnimationUtils.loadAnimation(this, R.anim.pulse)

    retryButton.setOnClickListener {
      performHapticFeedbackSafely()
      retryButton.startAnimation(retryPressAnimation)
      hidePanel()
      NativeBridge.restartGame()
    }

    // addContentView keeps the native surface below the overlay. The overlay must
    // not consume touches, so all of its children are plain non-clickable views.
    addContentView(
        rootView,
        ViewGroup.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT,
            ViewGroup.LayoutParams.MATCH_PARENT
        )
    )

    // Keep the score HUD clear of punch-hole cameras / rounded corners on modern
    // devices. We add the system-bar top inset to the existing XML margin.
    val baseScoreMarginTop = resources.getDimensionPixelSize(R.dimen.hud_top_margin)
    ViewCompat.setOnApplyWindowInsetsListener(scoreTextView) { view, insets ->
      val top = insets.getInsets(WindowInsetsCompat.Type.systemBars()).top
      (view.layoutParams as? ViewGroup.MarginLayoutParams)?.let { lp ->
        lp.topMargin = baseScoreMarginTop + top
        view.layoutParams = lp
      }
      insets
    }

    hideSystemUi()

    // Kick off the pulse on the "tap to start" hint for the initial menu state.
    startPulseHint()

    // Cache the best score for the in-game HUD without blocking the UI thread.
    CoroutineScope(Dispatchers.Main).launch {
      cachedBest = dataStore.data.map { it[highScoreKey] ?: 0 }.first()
    }
  }

  // ---- JNI surface implemented in C++ (JniBridge.cpp) ----

  @Keep
  fun updateScoreUI(score: Int) {
    runOnUiThread {
      val clamped = minOf(score, 9999)
      if (!scoreVisible) {
        setVisible(scoreTextView, true)
        hideMenu()
        hidePanel()
        scoreVisible = true
        // Show the persistent best label for this run (hidden for new players).
        if (cachedBest > 0) {
          bestHudTextView.text = getString(R.string.best_format, cachedBest)
          setVisible(bestHudTextView, true)
        } else {
          setVisible(bestHudTextView, false)
        }
      }
      scoreTextView.text = clamped.toString()

      // Pop animation + tiny haptic tick only when the score actually changes.
      if (clamped != lastScore && clamped > 0) {
        scoreTextView.clearAnimation()
        scorePopAnimation?.let { scoreTextView.startAnimation(it) }
        runCatching {
          rootView.performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK)
        }
      }
      lastScore = clamped
    }
  }

  @Keep
  fun showMessageUI(message: String) {
    runOnUiThread {
      toastTextView.text = message
      toastTextView.removeCallbacks(hideToastRunnable)
      // Cancel any in-flight fade (e.g. a hide animation) so a fresh message
      // is never lost mid-transition.
      toastTextView.animate().cancel()
      if (!toastVisible) {
        toastTextView.alpha = 0f
        setVisible(toastTextView, true)
        toastVisible = true
      }
      toastTextView.animate().alpha(1f).setDuration(180).start()
      toastTextView.postDelayed(hideToastRunnable, 1800)
    }
  }

  @Keep
  fun showGameOverUI(score: Int, best: Int, newRecord: Boolean) {
    runOnUiThread {
      // Animate score count-up from 0 to final score
      animateScoreCountUp(score)

      finalBestTextView.text = getString(R.string.best_format, maxOf(best, score))

      // Hide score HUD, best label and any lingering toast.
      setVisible(scoreTextView, false)
      setVisible(bestHudTextView, false)
      scoreVisible = false
      toastTextView.removeCallbacks(hideToastRunnable)
      toastTextView.animate().cancel()
      toastTextView.alpha = 1f
      setVisible(toastTextView, false)
      toastVisible = false
      hideMenu()

      // Show scrim + panel with entrance animations.
      scrim.animate().cancel()
      scrim.alpha = 0f
      scrim.visibility = View.VISIBLE
      scrim.animate().alpha(1f).setDuration(260).start()

      gameOverContainer.animate().cancel()
      gameOverContainer.alpha = 0f
      gameOverContainer.scaleX = 0.75f
      gameOverContainer.scaleY = 0.75f
      gameOverContainer.visibility = View.VISIBLE
      gameOverContainer.animate()
          .alpha(1f)
          .scaleX(1f)
          .scaleY(1f)
          .setDuration(380)
          .setInterpolator(android.view.animation.OvershootInterpolator(1.1f))
          .withEndAction { panelVisible = true }
          .start()

      if (newRecord) {
        newBestBadge.visibility = View.VISIBLE
        badgePopAnimation?.let { newBestBadge.startAnimation(it) }
      } else {
        newBestBadge.visibility = View.GONE
      }

      // Score medal (bronze 10 / silver 25 / gold 50 / platinum 100).
      val medal = medals.firstOrNull { score >= it.minScore }
      if (medal != null) {
        medalLabel.text = getString(medal.labelRes)
        medalView.backgroundTintList =
            ColorStateList.valueOf(ContextCompat.getColor(this, medal.colorRes))
        setVisible(medalRow, true)
      } else {
        setVisible(medalRow, false)
      }

      lastScore = -1
      // New records get a celebratory long press; regular deaths a light tick.
      if (newRecord) {
        runCatching { rootView.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS) }
      } else {
        performHapticFeedbackSafely()
      }
    }
  }

  @Keep
  fun showMenuUI(best: Int) {
    runOnUiThread {
      menuBestTextView.text = getString(R.string.best_format, best)
      // Cancel any in-flight menu fade-out so the menu never ends up hidden
      // or stuck at partial alpha.
      menuContainer.animate().cancel()
      menuContainer.alpha = 1f
      menuContainer.visibility = View.VISIBLE
      startPulseHint()

      hidePanel()

      setVisible(scoreTextView, false)
      setVisible(bestHudTextView, false)
      scoreVisible = false
      toastTextView.removeCallbacks(hideToastRunnable)
      setVisible(toastTextView, false)
      toastVisible = false
      lastScore = -1
      performHapticFeedbackSafely()
    }
  }

  @Keep
  fun getHighScore(): Int {
    return runBlocking {
      dataStore.data.map { preferences ->
        preferences[highScoreKey] ?: 0
      }.first()
    }
  }

  @Keep
  fun saveHighScore(score: Int) {
    CoroutineScope(Dispatchers.IO).launch {
      dataStore.edit { preferences ->
        preferences[highScoreKey] = score
      }
      cachedBest = maxOf(cachedBest, score)
    }
  }

  override fun onDestroy() {
    scoreCountAnimator?.cancel()
    super.onDestroy()
  }

  // ---- System UI ----

  override fun onWindowFocusChanged(hasFocus: Boolean) {
    super.onWindowFocusChanged(hasFocus)
    if (hasFocus) {
      hideSystemUi()
    }
  }

  private fun hideSystemUi() {
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
      window.insetsController?.let { controller ->
        controller.hide(WindowInsets.Type.statusBars() or WindowInsets.Type.navigationBars())
        controller.systemBarsBehavior =
            WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
      }
    } else {
      val decorView = window.decorView
      @Suppress("DEPRECATION")
      decorView.systemUiVisibility = (View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
          or View.SYSTEM_UI_FLAG_LAYOUT_STABLE
          or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
          or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
          or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
          or View.SYSTEM_UI_FLAG_FULLSCREEN)
    }
  }

  // ---- Helpers ----

  private fun setVisible(view: View, visible: Boolean) {
    val target = if (visible) View.VISIBLE else View.GONE
    if (view.visibility != target) view.visibility = target
  }

  private fun performHapticFeedbackSafely() {
    // CONTEXT_CLICK is API 23+; on older devices performHapticFeedback simply
    // ignores an unknown constant, and runCatching guards against any failure.
    runCatching { rootView.performHapticFeedback(HapticFeedbackConstants.CONTEXT_CLICK) }
  }

  /** Fades out the menu container and stops the tap-to-start pulse. */
  private fun hideMenu() {
    tapToStartText.clearAnimation()
    if (menuContainer.visibility == View.VISIBLE) {
      menuContainer.animate()
          .alpha(0f)
          .setDuration(200)
          .withEndAction {
            menuContainer.visibility = View.GONE
            menuContainer.alpha = 1f
          }
          .start()
    }
  }

  /**
   * Animates the final score with a scale-in while the number itself counts
   * up from 0 to the target value (ease-out over 800ms).
   */
  private fun animateScoreCountUp(targetScore: Int) {
    scoreCountAnimator?.cancel()
    finalScoreTextView.clearAnimation()
    scoreCountUpAnimation?.let { finalScoreTextView.startAnimation(it) }
    if (targetScore <= 0) {
      finalScoreTextView.text = "0"
      return
    }
    val animator = ValueAnimator.ofInt(0, targetScore)
    animator.duration = 800L
    animator.interpolator = DecelerateInterpolator(2f)
    animator.addUpdateListener {
      finalScoreTextView.text = it.animatedValue.toString()
    }
    animator.start()
    scoreCountAnimator = animator
  }

  /**
   * Shows a randomized milestone message (e.g., "On fire! 🔥") when the player
   * reaches certain gate counts. Messages are varied to keep long runs fresh.
   */
  @Keep
  fun showMilestoneMessage(gates: Int) {
    // Show milestone at 10, 25, 50, 75, 100+ gates with variety
    if (gates % 25 == 0 && gates > 0) {
      val messageIndex = (gates / 25 - 1) % milestoneMessages.size
      showMessageUI(milestoneMessages[messageIndex])
    }
  }

  /**
   * Animates the game-over panel + scrim out. Safe to call when the panel is
   * already hidden — the call is a no-op in that case.
   */
  private fun hidePanel() {
    scoreCountAnimator?.cancel()
    if (scrim.visibility == View.VISIBLE) {
      scrim.animate().cancel()
      scrim.animate()
          .alpha(0f)
          .setDuration(220)
          .withEndAction { scrim.visibility = View.GONE }
          .start()
    }
    if (panelVisible || gameOverContainer.visibility == View.VISIBLE) {
      gameOverContainer.animate().cancel()
      gameOverContainer.animate()
          .alpha(0f)
          .scaleX(0.9f)
          .scaleY(0.9f)
          .setDuration(220)
          .withEndAction {
            gameOverContainer.visibility = View.GONE
            gameOverContainer.scaleX = 1f
            gameOverContainer.scaleY = 1f
            gameOverContainer.alpha = 1f
            panelVisible = false
          }
          .start()
    }
  }

  /** Starts the breathing alpha animation on the "tap to start" hint. */
  private fun startPulseHint() {
    tapToStartText.clearAnimation()
    tapToStartText.startAnimation(pulseAnimation)
  }
}
