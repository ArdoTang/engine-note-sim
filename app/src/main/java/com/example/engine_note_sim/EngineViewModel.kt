package com.example.engine_note_sim

import android.app.Application
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner
import com.example.engine_note_sim.audio.NativeAudioBridge
import com.example.engine_note_sim.audio.TelemetryBuffer
import com.example.engine_note_sim.model.EngineConfig
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

class EngineViewModel(application: Application) : AndroidViewModel(application), DefaultLifecycleObserver {

    private val handle: Long = NativeAudioBridge.nativeCreate()

    private val _config = MutableStateFlow(EngineConfig())
    val config: StateFlow<EngineConfig> = _config.asStateFlow()

    private val _gear = MutableStateFlow(EngineConfig().defaultGear)
    val gear: StateFlow<Int> = _gear.asStateFlow()

    val telemetry = TelemetryBuffer()

    private var _throttle by mutableFloatStateOf(0f)
    val throttle: Float get() = _throttle

    private var inForeground = false
    private var hasAudioFocus = false
    private var noisyMuted = false
    private var blipHeld = false

    private val audioManager = application.getSystemService(Context.AUDIO_SERVICE) as AudioManager

    private val audioAttributes = AudioAttributes.Builder()
        .setUsage(AudioAttributes.USAGE_GAME)
        .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
        .build()

    private val audioFocusRequest: AudioFocusRequest = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
        .setAudioAttributes(audioAttributes)
        .setAcceptsDelayedFocusGain(false)
        .setWillPauseWhenDucked(false)
        .setOnAudioFocusChangeListener { focusChange ->
            when (focusChange) {
                AudioManager.AUDIOFOCUS_GAIN -> {
                    hasAudioFocus = true
                    noisyMuted = false
                    resumeIfAllowed()
                }
                AudioManager.AUDIOFOCUS_LOSS -> {
                    hasAudioFocus = false
                    suspendAudio()
                }
                AudioManager.AUDIOFOCUS_LOSS_TRANSIENT,
                AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK -> {
                    suspendAudio()
                }
                else -> {
                    suspendAudio()
                }
            }
        }
        .build()

    private var audioFocusRequested = false

    private val noisyReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context?, intent: Intent?) {
            if (intent?.action == AudioManager.ACTION_AUDIO_BECOMING_NOISY) {
                noisyMuted = true
                suspendAudio()
            }
        }
    }

    init {
        pushConfig(_config.value)
        pushControls(0f)

        application.registerReceiver(
            noisyReceiver,
            IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY),
            Context.RECEIVER_NOT_EXPORTED
        )
    }

    private fun pushConfig(config: EngineConfig) {
        if (handle == 0L) return
        NativeAudioBridge.nativeSetConfig(
            handle,
            config.cylinders,
            config.twoStroke,
            config.ignitionAngles,
            config.exhaustType.nativeId,
            config.defaultGear,
            config.ignitionEnabled,
            config.redlineRpm
        )
    }

    private fun pushControls(masterGain: Float) {
        if (handle == 0L) return
        NativeAudioBridge.nativeSetControls(
            handle,
            _throttle,
            _gear.value,
            _config.value.ignitionEnabled,
            masterGain,
            blipHeld
        )
    }

    private fun currentGain(): Float {
        return if (inForeground && hasAudioFocus && !noisyMuted) ACTIVE_GAIN else 0f
    }

    private fun suspendAudio() {
        pushControls(0f)
        if (handle != 0L) {
            NativeAudioBridge.nativeStop(handle)
        }
    }

    private fun resumeIfAllowed() {
        if (!inForeground || !hasAudioFocus || noisyMuted) return
        pushControls(ACTIVE_GAIN)
        if (handle != 0L) {
            NativeAudioBridge.nativeStart(handle)
        }
    }

    fun updateConfig(transform: (EngineConfig) -> EngineConfig) {
        val old = _config.value
        val rawUpdated = transform(old)

        val updated = rawUpdated.copy(
            cylinders = rawUpdated.cylinders.coerceIn(EngineConfig.MIN_CYLINDERS, EngineConfig.MAX_CYLINDERS),
            defaultGear = rawUpdated.defaultGear.coerceIn(EngineConfig.MIN_GEAR, EngineConfig.MAX_GEAR),
            redlineRpm = rawUpdated.redlineRpm.coerceIn(EngineConfig.MIN_REDLINE_RPM, EngineConfig.MAX_REDLINE_RPM),
            ignitionAngleDeg = rawUpdated.ignitionAngleDeg.coerceIn(EngineConfig.MIN_IGNITION_ANGLE_DEG, EngineConfig.MAX_IGNITION_ANGLE_DEG)
        )

        if (updated == old) return

        _config.value = updated
        if (updated.defaultGear != old.defaultGear) {
            _gear.value = updated.defaultGear
        }

        pushConfig(updated)
        pushControls(currentGain())
    }

    fun shiftUp() {
        val newGear = (_gear.value + 1).coerceIn(EngineConfig.MIN_GEAR, EngineConfig.MAX_GEAR)
        if (newGear != _gear.value) {
            _gear.value = newGear
            pushControls(currentGain())
        }
    }

    fun shiftDown() {
        val newGear = (_gear.value - 1).coerceIn(EngineConfig.MIN_GEAR, EngineConfig.MAX_GEAR)
        if (newGear != _gear.value) {
            _gear.value = newGear
            pushControls(currentGain())
        }
    }

    fun setThrottle(value: Float) {
        _throttle = value.coerceIn(0f, 1f)
        pushControls(currentGain())
    }

    fun setBlip(active: Boolean) {
        blipHeld = active
        pushControls(currentGain())
    }

    fun refreshTelemetry() {
        telemetry.refresh(handle)
    }

    override fun onStart(owner: LifecycleOwner) {
        super.onStart(owner)
        inForeground = true
        noisyMuted = false

        val result = audioManager.requestAudioFocus(audioFocusRequest)
        audioFocusRequested = true
        if (result == AudioManager.AUDIOFOCUS_REQUEST_GRANTED) {
            hasAudioFocus = true
            resumeIfAllowed()
        } else {
            hasAudioFocus = false
        }
    }

    override fun onStop(owner: LifecycleOwner) {
        super.onStop(owner)
        inForeground = false
        suspendAudio()

        if (audioFocusRequested) {
            audioManager.abandonAudioFocusRequest(audioFocusRequest)
            audioFocusRequested = false
        }
        hasAudioFocus = false
    }

    override fun onCleared() {
        super.onCleared()
        suspendAudio()

        runCatching {
            getApplication<Application>().unregisterReceiver(noisyReceiver)
        }

        if (audioFocusRequested) {
            runCatching {
                audioManager.abandonAudioFocusRequest(audioFocusRequest)
            }
            audioFocusRequested = false
        }

        if (handle != 0L) {
            NativeAudioBridge.nativeDestroy(handle)
        }
    }

    companion object {
        const val ACTIVE_GAIN = 0.85f
    }
}
