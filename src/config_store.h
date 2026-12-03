#pragma once

#include <Arduino.h>
#include <Preferences.h>

/*
 * Configuracao persistente do Jarvis.
 *
 * Fica na NVS (Preferences) e sobrevive a reinicios e regravacoes de firmware
 * que nao apaguem a NVS. Guardamos apenas o necessario:
 *   - rede Wi-Fi (SSID + senha)
 *   - provedor/modelo de voz
 *   - chave de API
 */
class DeviceConfig {
public:
    void begin();

    bool hasWifi() const { return _wifiSsid.length() > 0; }
    bool hasApi() const { return _apiKey.length() > 0; }
    bool ready() const { return hasWifi() && hasApi(); }

    const String &wifiSsid() const { return _wifiSsid; }
    const String &wifiPassword() const { return _wifiPassword; }
    const String &provider() const { return _provider; }
    const String &model() const { return _model; }
    const String &apiKey() const { return _apiKey; }
    uint8_t volume() const { return _volume; }

    bool saveWifi(const String &ssid, const String &password);
    bool saveApi(const String &provider, const String &model,
                 const String &apiKey);
    bool saveVolume(uint8_t volume);
    bool clearApi();
    bool factoryReset();
    void reload();

private:
    Preferences _prefs;
    bool _began = false;

    String _wifiSsid;
    String _wifiPassword;
    String _provider;
    String _model;
    String _apiKey;
    uint8_t _volume = 78;
};
