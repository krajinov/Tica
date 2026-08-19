package com.delminiusapps.tica

import android.content.Context
import android.os.Bundle
import android.view.View
import androidx.datastore.core.DataStore
import androidx.datastore.preferences.core.Preferences
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.intPreferencesKey
import androidx.datastore.preferences.preferencesDataStore
import com.google.androidgamesdk.GameActivity
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.TextView
import android.graphics.Color
import android.view.Gravity

private val Context.dataStore: DataStore<Preferences> by preferencesDataStore(name = "tica_settings")

class MainActivity : GameActivity() {
  private val HIGH_SCORE_KEY = intPreferencesKey("high_score")
  private lateinit var scoreTextView: TextView
  private lateinit var messageTextView: TextView

  companion object {
    init {
      System.loadLibrary("tica")
    }
  }

  override fun onCreate(savedInstanceState: Bundle?) {
    super.onCreate(savedInstanceState)
    
    val uiLayout = FrameLayout(this)
    val layoutParams = ViewGroup.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT,
        ViewGroup.LayoutParams.MATCH_PARENT
    )

    scoreTextView = TextView(this).apply {
        text = "Score: 0"
        setTextColor(Color.WHITE)
        textSize = 32f
        gravity = Gravity.CENTER_HORIZONTAL
        setShadowLayer(4f, 2f, 2f, Color.BLACK)
        setPadding(0, 50, 0, 0)
    }

    messageTextView = TextView(this).apply {
        text = "Tap to Start!"
        setTextColor(Color.WHITE)
        textSize = 48f
        gravity = Gravity.CENTER
        setShadowLayer(4f, 2f, 2f, Color.BLACK)
    }

    uiLayout.addView(scoreTextView, FrameLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT,
        ViewGroup.LayoutParams.WRAP_CONTENT
    ))

    uiLayout.addView(messageTextView, FrameLayout.LayoutParams(
        ViewGroup.LayoutParams.MATCH_PARENT,
        ViewGroup.LayoutParams.MATCH_PARENT
    ))

    addContentView(uiLayout, layoutParams)
  }

  fun updateScoreUI(score: Int) {
    runOnUiThread {
        scoreTextView.text = "Score: $score"
    }
  }

  fun showMessageUI(message: String) {
    runOnUiThread {
        messageTextView.text = message
    }
  }

  fun getHighScore(): Int {
    return runBlocking {
      dataStore.data.map { preferences ->
        preferences[HIGH_SCORE_KEY] ?: 0
      }.first()
    }
  }

  fun saveHighScore(score: Int) {
    CoroutineScope(Dispatchers.IO).launch {
      dataStore.edit { preferences ->
        preferences[HIGH_SCORE_KEY] = score
      }
    }
  }

  override fun onWindowFocusChanged(hasFocus: Boolean) {
    super.onWindowFocusChanged(hasFocus)
    if (hasFocus) {
      hideSystemUi()
    }
  }

  private fun hideSystemUi() {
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