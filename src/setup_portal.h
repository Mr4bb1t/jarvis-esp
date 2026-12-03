#pragma once

#include <Arduino.h>
#include <DNSServer.h>

class DeviceConfig;
class WebServer;

/*
 * Portal de configuracao servido pelo proprio ESP32.
 *
 * Cria um SoftAP (WIFI_AP_STA, preservando a conexao com a internet), roda um
 * mini DNS para captive portal e serve uma pagina HTML simples para escolher
 * provedor/modelo e colar a chave de API.
 */
class SetupPortal {
public:
    explicit SetupPortal(DeviceConfig &config);
    ~SetupPortal();

    bool start();
    void stop();
    void loop();

    bool active() const { return _active; }
    bool popConfigured();

    const String &ssid() const { return _ssid; }
    const String &password() const { return _password; }
    String url() const { return String("http://192.168.4.1"); }
    String qrPayload() const;

private:
    void buildCredentials();
    void setupRoutes();
    void handleRoot();
    void handleStatus();
    void handleSave();
    void handleCaptive();
    void handleNotFound();

    DeviceConfig &_config;
    WebServer *_server = nullptr;
    DNSServer _dns;

    String _ssid;
    String _password;
    bool _active = false;
    volatile bool _configured = false;
};
