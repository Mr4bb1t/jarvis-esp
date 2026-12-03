#include "config_store.h"

namespace {
// Mantido "r4bb1t" para preservar configuracoes ja gravadas em campo.
constexpr const char *NAMESPACE = "r4bb1t";
constexpr const char *KEY_SSID = "ssid";
constexpr const char *KEY_PASS = "pass";
constexpr const char *KEY_PROVIDER = "prov";
constexpr const char *KEY_MODEL = "model";
constexpr const char *KEY_API = "key";
constexpr const char *KEY_VOLUME = "vol";

constexpr const char *DEFAULT_PROVIDER = "google";
constexpr const char *DEFAULT_MODEL =
    "gemini-2.5-flash-native-audio-preview-12-2025";

String cleanedKey(const String &value) {
    String out = value;
    out.trim();
    return out;
}
}  // namespace

void DeviceConfig::begin() {
    if (!_began) {
        _began = _prefs.begin(NAMESPACE, false);
    }
    reload();
}

void DeviceConfig::reload() {
    if (!_began) {
        return;
    }

    _wifiSsid = _prefs.getString(KEY_SSID, "");
    _wifiPassword = _prefs.getString(KEY_PASS, "");
    _provider = _prefs.getString(KEY_PROVIDER, DEFAULT_PROVIDER);
    _model = _prefs.getString(KEY_MODEL, DEFAULT_MODEL);
    _apiKey = _prefs.getString(KEY_API, "");
    _volume = _prefs.getUChar(KEY_VOLUME, 78);
    if (_volume > 100) {
        _volume = 100;
    }

    if (_provider.isEmpty()) {
        _provider = DEFAULT_PROVIDER;
    }
    if (_model.isEmpty()) {
        _model = DEFAULT_MODEL;
    }
}

bool DeviceConfig::saveWifi(const String &ssid, const String &password) {
    if (!_began || ssid.isEmpty()) {
        return false;
    }

    const String cleanSsid = cleanedKey(ssid);
    if (cleanSsid.isEmpty()) {
        return false;
    }

    // Evita desgaste da NVS quando a mesma rede reconecta varias vezes.
    if (cleanSsid == _wifiSsid && password == _wifiPassword) {
        return true;
    }

    _wifiSsid = cleanSsid;
    _wifiPassword = password;

    _prefs.putString(KEY_SSID, _wifiSsid);
    _prefs.putString(KEY_PASS, _wifiPassword);

    Serial.printf("[cfg] Wi-Fi salvo (%s)\n", _wifiSsid.c_str());
    return true;
}

bool DeviceConfig::saveApi(const String &provider, const String &model,
                           const String &apiKey) {
    if (!_began) {
        return false;
    }

    const String cleanKey = cleanedKey(apiKey);
    if (cleanKey.length() < 10) {
        return false;
    }

    _provider = provider.isEmpty() ? String(DEFAULT_PROVIDER) : cleanedKey(provider);
    _model = model.isEmpty() ? String(DEFAULT_MODEL) : cleanedKey(model);
    _apiKey = cleanKey;

    _prefs.putString(KEY_PROVIDER, _provider);
    _prefs.putString(KEY_MODEL, _model);
    _prefs.putString(KEY_API, _apiKey);

    Serial.printf("[cfg] API salva (%s / %s)\n", _provider.c_str(),
                  _model.c_str());
    return true;
}

bool DeviceConfig::saveVolume(uint8_t volume) {
    if (!_began) {
        return false;
    }
    if (volume > 100) {
        volume = 100;
    }
    if (volume == _volume) {
        return true;
    }
    _volume = volume;
    _prefs.putUChar(KEY_VOLUME, _volume);
    Serial.printf("[cfg] volume salvo: %u%%\n", _volume);
    return true;
}

bool DeviceConfig::factoryReset() {
    if (!_began) {
        return false;
    }

    _prefs.clear();
    _wifiSsid = "";
    _wifiPassword = "";
    _provider = DEFAULT_PROVIDER;
    _model = DEFAULT_MODEL;
    _apiKey = "";
    _volume = 78;

    Serial.println("[cfg] reset de fabrica: NVS apagada");
    return true;
}

bool DeviceConfig::clearApi() {
    if (!_began) {
        return false;
    }

    _apiKey = "";
    _prefs.remove(KEY_API);
    Serial.println("[cfg] API removida");
    return true;
}
