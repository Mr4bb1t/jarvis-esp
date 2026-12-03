#include "audio_io.h"

#include <driver/i2s.h>
#include <esp_heap_caps.h>
#include <string.h>

#include "board_config.h"

namespace {
constexpr int PIN_I2S_MCLK = 4;
constexpr int PIN_I2S_BCLK = 5;
constexpr int PIN_I2S_WS = 7;
constexpr int PIN_I2S_DOUT = 8;
constexpr int PIN_I2S_DIN = 6;
constexpr uint32_t SAMPLE_RATE = 24000;

uint8_t levelFromAbs(uint32_t avgAbs) {
    uint32_t level = avgAbs / 28U;
    if (level > 100U) {
        level = 100U;
    }
    return static_cast<uint8_t>(level);
}
}  // namespace

bool AudioIO::begin() {
    pinMode(ES3C28P_PA_EN, OUTPUT);
    digitalWrite(ES3C28P_PA_EN, ES3C28P_PA_EN_OFF);

    i2s_config_t config = {};
    config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX |
                                          I2S_MODE_RX);
    config.sample_rate = SAMPLE_RATE;
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    config.communication_format =
        static_cast<i2s_comm_format_t>(I2S_COMM_FORMAT_STAND_I2S);
    config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    config.dma_buf_count = 8;
    config.dma_buf_len = 240;
    config.use_apll = false;
    config.tx_desc_auto_clear = true;
    config.fixed_mclk = 0;

    esp_err_t err = i2s_driver_install(I2S_NUM_0, &config, 0, nullptr);
    if (err != ESP_OK) {
        Serial.printf("[audio] falha no i2s_driver_install: %d\n", err);
        return false;
    }

    i2s_pin_config_t pins = {};
    pins.mck_io_num = PIN_I2S_MCLK;
    pins.bck_io_num = PIN_I2S_BCLK;
    pins.ws_io_num = PIN_I2S_WS;
    pins.data_out_num = PIN_I2S_DOUT;
    pins.data_in_num = PIN_I2S_DIN;

    err = i2s_set_pin(I2S_NUM_0, &pins);
    if (err != ESP_OK) {
        Serial.printf("[audio] falha no i2s_set_pin: %d\n", err);
        return false;
    }

    i2s_zero_dma_buffer(I2S_NUM_0);

    _codecOk = _codec.begin(Wire, SAMPLE_RATE);
    if (_codecOk) {
        _codec.setVolume(78);
        _codec.setMicGain(0x04);  // +24 dB
    }

    _micQueue = xQueueCreate(8, sizeof(MicChunk));

    _playStorage = static_cast<uint8_t *>(heap_caps_malloc(
        RING_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (_playStorage == nullptr) {
        _playStorage = static_cast<uint8_t *>(
            heap_caps_malloc(RING_BYTES, MALLOC_CAP_8BIT));
    }
    if (_playStorage != nullptr) {
        _playRing = xRingbufferCreateStatic(RING_BYTES, RINGBUF_TYPE_BYTEBUF,
                                            _playStorage, &_playRingStruct);
    }

    if (_micQueue == nullptr || _playRing == nullptr) {
        Serial.println("[audio] sem memoria para filas de audio");
        return false;
    }

    if (!_codecOk) {
        Serial.println("[audio] codec indisponivel; audio desativado");
        return false;
    }

    _ok = true;

    // A task de microfone usa ~7 KB de buffers locais (raw estereo + mono +
    // chunk reamostrado), por isso a stack precisa ser maior que o normal.
    const BaseType_t micCreated = xTaskCreatePinnedToCore(
        micTaskEntry, "audio_mic", 12288, this, 5, &_micTaskHandle, 0);
    const BaseType_t playCreated = xTaskCreatePinnedToCore(
        playTaskEntry, "audio_play", 8192, this, 6, &_playTaskHandle, 0);

    if (micCreated != pdPASS || playCreated != pdPASS) {
        Serial.println("[audio] falha ao criar tasks");
        _ok = false;
        return false;
    }

    Serial.println("[audio] I2S 24 kHz + ES8311 OK");
    return _ok;
}

void AudioIO::setMicEnabled(bool enabled) {
    _micEnabled.store(enabled);
    if (!enabled && _micQueue != nullptr) {
        xQueueReset(_micQueue);
    }
}

void AudioIO::setVolume(uint8_t percent) {
    if (percent > 100) {
        percent = 100;
    }
    _codec.setVolume(percent);
}

void AudioIO::micTaskEntry(void *arg) {
    static_cast<AudioIO *>(arg)->micTask();
}

void AudioIO::micTask() {
    int16_t raw[MIC_FRAMES * 2];
    int16_t mono[MIC_FRAMES];

    for (;;) {
        size_t bytesRead = 0;
        const esp_err_t err = i2s_read(I2S_NUM_0, raw, sizeof(raw), &bytesRead,
                                       portMAX_DELAY);
        if (err != ESP_OK || bytesRead < 8) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        size_t frames = bytesRead / 4;
        if (frames > MIC_FRAMES) {
            frames = MIC_FRAMES;
        }

        uint64_t sumAbs = 0;
        for (size_t i = 0; i < frames; ++i) {
            const int32_t l = raw[i * 2];
            const int32_t r = raw[i * 2 + 1];
            // O ES8311 e mono: dependendo do slot usado, um canal pode vir
            // zerado. Escolher o de maior amplitude preserva o volume.
            const int32_t mixed =
                (l < 0 ? -l : l) >= (r < 0 ? -r : r) ? l : r;
            mono[i] = static_cast<int16_t>(mixed);
            sumAbs += static_cast<uint64_t>(mixed < 0 ? -mixed : mixed);
        }

        const uint8_t instant = levelFromAbs(
            static_cast<uint32_t>(sumAbs / (frames > 0 ? frames : 1)));
        const uint8_t previous = _micLevel.load();
        _micLevel.store(static_cast<uint8_t>((previous * 3U + instant) / 4U));

        if (!_micEnabled.load()) {
            continue;
        }

        // 24 kHz -> 16 kHz: 2 amostras de saida para cada 3 de entrada.
        size_t outCount = (frames * 2U) / 3U;
        if (outCount > MIC_SAMPLES) {
            outCount = MIC_SAMPLES;
        }

        MicChunk chunk = {};
        for (size_t k = 0; k < outCount; ++k) {
            const float pos = static_cast<float>(k) * 1.5f;
            size_t idx = static_cast<size_t>(pos);
            if (idx >= frames) {
                idx = frames - 1;
            }
            size_t next = idx + 1;
            if (next >= frames) {
                next = frames - 1;
            }
            const float frac = pos - static_cast<float>(idx);
            const float value = static_cast<float>(mono[idx]) * (1.0f - frac) +
                                static_cast<float>(mono[next]) * frac;
            chunk.samples[k] = static_cast<int16_t>(value);
        }

        if (xQueueSend(_micQueue, &chunk, 0) != pdTRUE) {
            MicChunk discard;
            xQueueReceive(_micQueue, &discard, 0);
            xQueueSend(_micQueue, &chunk, 0);
        }
    }
}

bool AudioIO::popMicChunk(int16_t *out, size_t &samples) {
    if (_micQueue == nullptr || out == nullptr) {
        return false;
    }

    MicChunk chunk;
    if (xQueueReceive(_micQueue, &chunk, 0) != pdTRUE) {
        return false;
    }

    memcpy(out, chunk.samples, sizeof(chunk.samples));
    samples = MIC_SAMPLES;
    return true;
}

void AudioIO::playTaskEntry(void *arg) {
    static_cast<AudioIO *>(arg)->playTask();
}

void AudioIO::playTask() {
    int16_t stereo[PLAY_CHUNK_BYTES / 2 * 2];
    uint32_t seenEpoch = _clearEpoch.load();
    uint32_t lastAudio = 0;
    bool waitingForPrebuffer = true;
    uint32_t firstBufferedMs = 0;

    for (;;) {
        const uint32_t epoch = _clearEpoch.load();
        if (epoch != seenEpoch) {
            seenEpoch = epoch;
            i2s_zero_dma_buffer(I2S_NUM_0);
            lastAudio = 0;
            _lastPlaybackMs.store(0);
            _outLevel.store(0);
            waitingForPrebuffer = true;
            firstBufferedMs = 0;
            _prebuffering.store(true);
            if (_paOn.load()) {
                setPA(false);
            }
            continue;
        }

        const size_t buffered =
            RING_BYTES - xRingbufferGetCurFreeSize(_playRing);

        if (waitingForPrebuffer) {
            if (buffered == 0) {
                firstBufferedMs = 0;
                if (_paOn.load() && millis() - lastAudio > 800) {
                    setPA(false);
                }
                _outLevel.store(0);
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }
            if (firstBufferedMs == 0) {
                firstBufferedMs = millis();
            }
            if (buffered < PREBUFFER_BYTES &&
                millis() - firstBufferedMs < PREBUFFER_MAX_WAIT_MS) {
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }
            waitingForPrebuffer = false;
            _prebuffering.store(false);
        }

        size_t got = 0;
        void *item = xRingbufferReceiveUpTo(_playRing, &got,
                                            pdMS_TO_TICKS(80),
                                            PLAY_CHUNK_BYTES);
        if (item == nullptr || got == 0) {
            if (_paOn.load() && millis() - lastAudio > 900) {
                setPA(false);
            }
            _outLevel.store(0);
            if (buffered == 0 && !_paOn.load()) {
                waitingForPrebuffer = true;
                firstBufferedMs = 0;
                _prebuffering.store(true);
            }
            continue;
        }

        const size_t monoCount = got / 2;
        uint32_t peak = 0;
        for (size_t i = 0; i < monoCount; ++i) {
            const int16_t sample =
                reinterpret_cast<int16_t *>(item)[i];
            const uint32_t absValue =
                sample < 0 ? static_cast<uint32_t>(-sample)
                           : static_cast<uint32_t>(sample);
            if (absValue > peak) {
                peak = absValue;
            }
            stereo[i * 2] = sample;
            stereo[i * 2 + 1] = sample;
        }

        const uint8_t instant = levelFromAbs(peak);
        const uint8_t previous = _outLevel.load();
        _outLevel.store(static_cast<uint8_t>((previous + instant) / 2U));

        if (!_paOn.load()) {
            setPA(true);
            // Pequeno delay para o amplificador estabilizar antes do primeiro
            // sample, evitando um estalo no inicio da fala.
            vTaskDelay(pdMS_TO_TICKS(6));
        }

        size_t written = 0;
        if (monoCount > 0) {
            i2s_write(I2S_NUM_0, stereo, monoCount * 4, &written,
                      pdMS_TO_TICKS(250));
        }

        lastAudio = millis();
        _lastPlaybackMs.store(lastAudio);
        vRingbufferReturnItem(_playRing, item);

        if (RING_BYTES - xRingbufferGetCurFreeSize(_playRing) < 256 &&
            !_paOn.load()) {
            waitingForPrebuffer = true;
            firstBufferedMs = 0;
            _prebuffering.store(true);
        }
    }
}

void AudioIO::playPcm(const uint8_t *pcm, size_t len) {
    if (_playRing == nullptr || pcm == nullptr || len == 0) {
        return;
    }

    if (xRingbufferSend(_playRing, pcm, len, 0) != pdTRUE) {
        // Se o buffer encheu, descarta o trecho mais antigo e tenta de novo.
        static uint32_t lastLog = 0;
        if (millis() - lastLog > 1000) {
            lastLog = millis();
            Serial.println("[audio] ring cheio; descartando audio antigo");
        }
        size_t dropped = 0;
        void *old = xRingbufferReceiveUpTo(_playRing, &dropped, 0, 8192);
        if (old != nullptr) {
            vRingbufferReturnItem(_playRing, old);
        }
        xRingbufferSend(_playRing, pcm, len, 0);
    }
}

void AudioIO::clearPlayback() {
    _clearEpoch.fetch_add(1);
    _lastPlaybackMs.store(0);
    _outLevel.store(0);

    if (_playRing == nullptr) {
        return;
    }

    for (;;) {
        size_t got = 0;
        void *item = xRingbufferReceiveUpTo(_playRing, &got, 0, 8192);
        if (item == nullptr) {
            break;
        }
        vRingbufferReturnItem(_playRing, item);
    }
}

bool AudioIO::playbackActive() const {
    if (_playRing == nullptr) {
        return false;
    }

    const size_t used = RING_BYTES - xRingbufferGetCurFreeSize(_playRing);
    if (used > 256) {
        return true;
    }
    return millis() - _lastPlaybackMs.load() < 250;
}

size_t AudioIO::playbackBuffered() const {
    if (_playRing == nullptr) {
        return 0;
    }
    return RING_BYTES - xRingbufferGetCurFreeSize(_playRing);
}

uint8_t AudioIO::level() const {
    // Enquanto o alto-falante toca, a esfera deve reagir a voz do modelo;
    // no restante do tempo, ao microfone.
    return playbackActive() ? _outLevel.load() : _micLevel.load();
}

void AudioIO::setPA(bool on) {
    digitalWrite(ES3C28P_PA_EN, on ? ES3C28P_PA_EN_ON : ES3C28P_PA_EN_OFF);
    _paOn.store(on);
}
