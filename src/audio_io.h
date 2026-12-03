#pragma once

#include <Arduino.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/ringbuf.h>
#include <freertos/task.h>

#include "es8311.h"

/*
 * Audio do ES3C28P.
 *
 * O codec ES8311 e mono, mas o barramento I2S usa frames estereo. O I2S roda
 * em 24 kHz (taxa nativa da saida do Gemini Live); o microfone e reamostrado
 * de 24 kHz para 16 kHz antes de ir para o WebSocket.
 *
 * O playback usa um ring buffer em PSRAM e uma task propria, para que o
 * recebimento do WebSocket nunca bloqueie o desenho da esfera.
 */
class AudioIO {
public:
    bool begin();
    bool ok() const { return _ok; }
    bool codecOk() const { return _codecOk; }

    void setMicEnabled(bool enabled);
    void setVolume(uint8_t percent);
    bool popMicChunk(int16_t *out, size_t &samples);

    void playPcm(const uint8_t *pcm, size_t len);
    void clearPlayback();
    bool playbackActive() const;
    bool prebuffering() const { return _prebuffering.load(); }
    uint32_t lastPlaybackMs() const { return _lastPlaybackMs.load(); }
    size_t playbackBuffered() const;

    uint8_t level() const;

private:
    static constexpr size_t MIC_SAMPLES = 640;   // 40 ms @ 16 kHz
    static constexpr size_t MIC_FRAMES = 960;    // 40 ms @ 24 kHz
    static constexpr size_t PLAY_CHUNK_BYTES = 960;
    // Gemini gera mais rapido que tempo real; 2 MB guardam ~43 s de audio.
    static constexpr size_t RING_BYTES = 2 * 1024 * 1024;
    static constexpr size_t PREBUFFER_BYTES = 24000 * 2 * 400 / 1000;
    static constexpr uint32_t PREBUFFER_MAX_WAIT_MS = 900;

    struct MicChunk {
        int16_t samples[MIC_SAMPLES];
    };

    static void micTaskEntry(void *arg);
    static void playTaskEntry(void *arg);

    void micTask();
    void playTask();
    void setPA(bool on);

    Es8311 _codec;
    bool _ok = false;
    bool _codecOk = false;

    QueueHandle_t _micQueue = nullptr;
    RingbufHandle_t _playRing = nullptr;
    StaticRingbuffer_t _playRingStruct = {};
    uint8_t *_playStorage = nullptr;

    TaskHandle_t _micTaskHandle = nullptr;
    TaskHandle_t _playTaskHandle = nullptr;

    std::atomic<bool> _micEnabled{false};
    std::atomic<bool> _paOn{false};
    std::atomic<uint8_t> _micLevel{0};
    std::atomic<uint8_t> _outLevel{0};
    std::atomic<uint32_t> _lastPlaybackMs{0};
    std::atomic<uint32_t> _clearEpoch{0};
    std::atomic<bool> _prebuffering{true};
};
