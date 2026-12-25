package com.example.engine_note_sim

import android.os.Bundle
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import com.example.engine_note_sim.ui.dashboard.DashboardRoute
import com.example.engine_note_sim.ui.theme.EnginenotesimTheme

class MainActivity : ComponentActivity() {
    private val viewModel: EngineViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        lifecycle.addObserver(viewModel)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        setContent {
            EnginenotesimTheme(darkTheme = true, dynamicColor = false) {
                DashboardRoute(viewModel = viewModel)
            }
        }
    }
}
