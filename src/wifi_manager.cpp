#include "wifi_manager.h"

namespace {
constexpr uint32_t SCAN_TIMEOUT_MS = 20000;
constexpr uint32_t CONNECT_TIMEOUT_MS = 15000;
}  // namespace

void WifiManager::begin() {
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
    delay(50);

    Serial.println("[wifi] modo station iniciado");
}

void WifiManager::loop() {
    if (_scanning) {
        const int16_t result = WiFi.scanComplete();

        if (result == WIFI_SCAN_RUNNING) {
            if (millis() - _scanStart > SCAN_TIMEOUT_MS) {
                WiFi.scanDelete();
                _scanning = false;
                pushEvent(WifiEventType::ScanFailed, result);
                Serial.println("[wifi] scan timeout");
            }
        } else {
            finishScan(result);
        }
    }

    if (_connecting) {
        const wl_status_t status = WiFi.status();

        if (status == WL_CONNECTED) {
            _connecting = false;
            _connected = true;
            _connectedSsid = _pendingSsid;
            _connectedPass = _pendingPass;
            _retryEnabled = _autoReconnect;
            _pendingPass = "";
            pushEvent(WifiEventType::Connected);
            Serial.printf("[wifi] conectado em %s (%s)\n",
                          _connectedSsid.c_str(), WiFi.localIP().toString().c_str());
        } else if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL) {
            _connecting = false;
            _retryEnabled = _autoReconnect && _retrying;
            if (_retryEnabled) {
                _reconnectAt = millis() + 10000;
            }
            WiFi.disconnect();
            pushEvent(WifiEventType::ConnectFailed, static_cast<int16_t>(status));
            Serial.printf("[wifi] falha ao conectar (status %d)\n", status);
        } else if (millis() - _connectStart > CONNECT_TIMEOUT_MS) {
            _connecting = false;
            _retryEnabled = _autoReconnect && _retrying;
            if (_retryEnabled) {
                _reconnectAt = millis() + 10000;
            }
            WiFi.disconnect();
            pushEvent(WifiEventType::ConnectFailed, static_cast<int16_t>(status));
            Serial.println("[wifi] timeout ao conectar");
        }
    }

    if (_connected && !_connecting) {
        if (WiFi.status() != WL_CONNECTED) {
            _connected = false;
            _connectedSsid = "";
            _connectedPass = "";
            _retryEnabled = _autoReconnect && !_wantSsid.isEmpty();
            _reconnectAt = millis() + 4000;
            pushEvent(WifiEventType::Disconnected);
            Serial.println("[wifi] desconectado");
        }
    }

    if (_autoReconnect && _retryEnabled && !_connected && !_connecting &&
        !_scanning && !_wantSsid.isEmpty() && millis() >= _reconnectAt &&
        WiFi.status() != WL_CONNECTED) {
        Serial.println("[wifi] tentando reconectar...");
        startConnect(_wantSsid, _wantPass, true);
    }
}

bool WifiManager::scanAsync() {
    if (_connecting || _scanning) {
        return _scanning;
    }

    if (_connected) {
        // Escanear com o radio conectado e permitido, mas pode causar um
        // pequeno atraso no trafego. Mantemos a conexao ativa.
    }

    WiFi.scanDelete();
    _count = 0;

    const int16_t result = WiFi.scanNetworks(true, false);
    if (result == WIFI_SCAN_FAILED) {
        Serial.println("[wifi] falha ao iniciar scan");
        pushEvent(WifiEventType::ScanFailed, result);
        return false;
    }

    _scanning = true;
    _scanStart = millis();
    Serial.println("[wifi] scan iniciado");
    return true;
}

void WifiManager::connect(const String &ssid, const String &password) {
    startConnect(ssid, password, false);
}

void WifiManager::startConnect(const String &ssid, const String &password,
                               bool retry) {
    if (ssid.isEmpty()) {
        return;
    }

    if (_scanning) {
        WiFi.scanDelete();
        _scanning = false;
    }

    if (_connected) {
        WiFi.disconnect();
        _connected = false;
    }

    _wantSsid = ssid;
    _wantPass = password;
    _pendingSsid = ssid;
    _pendingPass = password;
    _retrying = retry;
    _retryEnabled = false;
    _connecting = true;
    _connectStart = millis();

    if (password.isEmpty()) {
        WiFi.begin(ssid.c_str());
    } else {
        WiFi.begin(ssid.c_str(), password.c_str());
    }

    Serial.printf("[wifi] conectando em %s\n", ssid.c_str());
}

void WifiManager::cancelConnect() {
    if (!_connecting) {
        return;
    }

    _connecting = false;
    _pendingPass = "";
    _retryEnabled = false;
    _retrying = false;
    WiFi.disconnect();
    Serial.println("[wifi] conexao cancelada");
}

void WifiManager::disconnect() {
    _connecting = false;
    _connected = false;
    _retryEnabled = false;
    _retrying = false;
    _pendingPass = "";
    _connectedSsid = "";
    _connectedPass = "";
    _wantSsid = "";
    _wantPass = "";
    WiFi.disconnect();
}

void WifiManager::setAutoReconnect(bool enabled) {
    _autoReconnect = enabled;
    if (!enabled) {
        _retryEnabled = false;
        _retrying = false;
    }
}

bool WifiManager::popEvent(WifiEvent &event) {
    if (_eventCount == 0) {
        return false;
    }

    event = _events[_eventTail];
    _eventTail = (_eventTail + 1) % 8;
    --_eventCount;
    return true;
}

void WifiManager::pushEvent(WifiEventType type, int16_t code) {
    if (_eventCount == 8) {
        _eventTail = (_eventTail + 1) % 8;
        --_eventCount;
    }

    _events[_eventHead] = {type, code};
    _eventHead = (_eventHead + 1) % 8;
    ++_eventCount;
}

void WifiManager::finishScan(int16_t result) {
    _scanning = false;

    if (result == WIFI_SCAN_FAILED || result < 0) {
        WiFi.scanDelete();
        pushEvent(WifiEventType::ScanFailed, result);
        Serial.println("[wifi] scan falhou");
        return;
    }

    _count = 0;

    for (int16_t i = 0; i < result && _count < MAX_NETWORKS; ++i) {
        const String ssid = WiFi.SSID(i);
        if (ssid.isEmpty()) {
            continue;
        }

        const int32_t rssi = WiFi.RSSI(i);
        const wifi_auth_mode_t auth =
            static_cast<wifi_auth_mode_t>(WiFi.encryptionType(i));

        // Mesmo SSID: fica apenas o AP mais forte.
        int existing = -1;
        for (uint8_t j = 0; j < _count; ++j) {
            if (_networks[j].ssid == ssid) {
                existing = j;
                break;
            }
        }

        if (existing >= 0) {
            if (rssi > _networks[existing].rssi) {
                _networks[existing].rssi = rssi;
                _networks[existing].auth = auth;
            }
            continue;
        }

        _networks[_count].ssid = ssid;
        _networks[_count].rssi = rssi;
        _networks[_count].auth = auth;
        ++_count;
    }

    WiFi.scanDelete();
    sortNetworks();

    _lastScanMs = millis();
    pushEvent(WifiEventType::ScanDone, static_cast<int16_t>(_count));
    Serial.printf("[wifi] scan concluido: %u redes\n", _count);
}

void WifiManager::sortNetworks() {
    for (uint8_t i = 1; i < _count; ++i) {
        WifiNetwork key = _networks[i];
        int8_t j = static_cast<int8_t>(i) - 1;

        while (j >= 0 && _networks[j].rssi < key.rssi) {
            _networks[j + 1] = _networks[j];
            --j;
        }
        _networks[j + 1] = key;
    }
}

String WifiManager::ip() const {
    return WiFi.localIP().toString();
}

int32_t WifiManager::connectedRssi() const {
    return WiFi.RSSI();
}
