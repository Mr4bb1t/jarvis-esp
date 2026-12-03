#pragma once

#include <Arduino.h>
#include <WiFi.h>

enum class WifiEventType : uint8_t {
    ScanDone,
    ScanFailed,
    Connected,
    ConnectFailed,
    Disconnected,
};

struct WifiEvent {
    WifiEventType type;
    int16_t code;
};

struct WifiNetwork {
    String ssid;
    int32_t rssi;
    wifi_auth_mode_t auth;

    bool isOpen() const { return auth == WIFI_AUTH_OPEN; }
};

class WifiManager {
public:
    static constexpr uint8_t MAX_NETWORKS = 24;

    void begin();
    void loop();

    bool scanAsync();
    void connect(const String &ssid, const String &password);
    void cancelConnect();
    void disconnect();
    void setAutoReconnect(bool enabled);

    bool popEvent(WifiEvent &event);

    bool scanning() const { return _scanning; }
    bool connecting() const { return _connecting; }
    bool connected() const { return _connected; }

    uint8_t networkCount() const { return _count; }
    const WifiNetwork &network(uint8_t index) const { return _networks[index]; }

    String ip() const;
    String connectedSsid() const { return _connectedSsid; }
    String connectedPassword() const { return _connectedPass; }
    int32_t connectedRssi() const;

private:
    void pushEvent(WifiEventType type, int16_t code = 0);
    void finishScan(int16_t result);
    void sortNetworks();
    void startConnect(const String &ssid, const String &password, bool retry);

    WifiNetwork _networks[MAX_NETWORKS];
    uint8_t _count = 0;

    bool _scanning = false;
    bool _connecting = false;
    bool _connected = false;

    uint32_t _scanStart = 0;
    uint32_t _connectStart = 0;
    uint32_t _lastScanMs = 0;

    String _pendingSsid;
    String _pendingPass;
    String _connectedSsid;
    String _connectedPass;

    bool _autoReconnect = false;
    bool _retryEnabled = false;
    bool _retrying = false;
    String _wantSsid;
    String _wantPass;
    uint32_t _reconnectAt = 0;

    WifiEvent _events[8];
    uint8_t _eventHead = 0;
    uint8_t _eventTail = 0;
    uint8_t _eventCount = 0;
};
