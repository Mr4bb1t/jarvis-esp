#pragma once

#include <Arduino.h>

class AudioIO;
class DeviceConfig;

enum class AssistantState : uint8_t {
    Idle,
    Waiting,     // conectado, esperando a wake word "Jarvis"
    Connecting,
    Listening,
    Speaking,
    Muted,
    Error,
};

/*
 * Sessao de voz com o Gemini Live.
 *
 * A conexao WebSocket/TLS roda em uma task propria para nao bloquear o LVGL
 * durante o handshake. O estado e os textos sao lidos pela UI por meio de
 * getters protegidos por mutex.
 */
class Assistant {
public:
    void begin(DeviceConfig &config, AudioIO &audio);

    void start();
    void stop();
    bool running() const;

    AssistantState state() const;
    String statusText() const;
    String userText() const;
    String aiText() const;
    String providerName() const;

    uint8_t level() const;
    bool muted() const;
    void toggleMute();
    void wake();
    void setVolume(uint8_t percent);
    void resetTranscript();

private:
    struct Impl;
    Impl *_impl = nullptr;
};
