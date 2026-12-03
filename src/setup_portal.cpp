#include "setup_portal.h"

#include <WebServer.h>
#include <WiFi.h>

#include "config_store.h"

namespace {
const char SETUP_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#0b0f17">
<title>JARVIS - Configuracao</title>
<style>
  :root{color-scheme:dark}
  *{box-sizing:border-box}
  body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;
       background:radial-gradient(circle at 50% 0%,#16213a 0%,#0b0f17 55%);
       color:#f8fafc;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;padding:24px}
  .card{width:100%;max-width:420px;background:rgba(17,24,39,.88);border:1px solid #23304a;
        border-radius:24px;padding:26px;box-shadow:0 24px 80px rgba(0,0,0,.45)}
  .brand{display:flex;align-items:baseline;gap:10px;margin-bottom:24px}
  .brand b{font-size:22px;letter-spacing:.16em}
  .brand span{font-size:11px;color:#8fa0bd;letter-spacing:.12em;text-transform:uppercase}
  h1{font-size:23px;line-height:1.2;margin:0 0 8px}
  p{margin:0 0 18px;color:#9fb0cc;font-size:14px;line-height:1.5}
  label{display:block;font-size:12px;font-weight:600;color:#c7d3e8;margin:16px 0 7px;
        letter-spacing:.04em;text-transform:uppercase}
  select,input{width:100%;height:48px;border-radius:12px;border:1px solid #2c3b58;
        background:#0d1422;color:#f8fafc;padding:0 13px;font-size:15px;outline:none}
  select:focus,input:focus{border-color:#3b82f6;box-shadow:0 0 0 3px rgba(59,130,246,.16)}
  .hint{font-size:12px;color:#8595b1;margin:10px 0 0}
  a{color:#60a5fa;text-decoration:none}
  button{width:100%;height:52px;margin-top:22px;border:0;border-radius:14px;
         background:linear-gradient(135deg,#2563eb,#3b82f6);color:#fff;font-size:16px;
         font-weight:700;letter-spacing:.02em;cursor:pointer;box-shadow:0 12px 30px rgba(37,99,235,.35)}
  button:active{transform:translateY(1px)}
  button:disabled{opacity:.55;cursor:wait}
  .err{display:none;margin-top:14px;padding:12px;border-radius:12px;background:#3a1518;
       border:1px solid #7f1d1d;color:#fecaca;font-size:13px}
  .done{display:none;text-align:center;padding:12px 0 4px}
  .check{width:76px;height:76px;margin:0 auto 18px;border-radius:50%;display:flex;
         align-items:center;justify-content:center;font-size:38px;color:#34d399;
         background:rgba(16,185,129,.12);border:2px solid rgba(52,211,153,.65)}
  .done h1{margin-bottom:10px}
  .steps{text-align:left;background:#0d1422;border:1px solid #23304a;border-radius:14px;
         padding:14px 16px;margin-top:18px;color:#9fb0cc;font-size:13px;line-height:1.6}
</style>
</head>
<body>
<main class="card">
  <div class="brand"><b>JARVIS</b><span>assistente de voz</span></div>

  <section id="form">
    <h1>Configure seu assistente</h1>
    <p>A chave fica salva apenas nesta placa. Depois e so falar com o Jarvis.</p>

    <label for="provider">Provedor</label>
    <select id="provider">
      <option value="google">Google Gemini Live</option>
    </select>
    <p class="hint">Somente provedores com voz nativa em tempo real (STT + TTS + live).</p>

    <label for="model">Modelo de voz</label>
    <select id="model">
      <option value="gemini-2.5-flash-native-audio-preview-12-2025">Gemini 2.5 Flash Live (gratis para testes)</option>
      <option value="gemini-3.1-flash-live-preview">Gemini 3.1 Flash Live (preview)</option>
      <option value="gemini-4-live">Gemini 4 Live (voz nativa)</option>
    </select>

    <label for="key">Chave de API</label>
    <input id="key" type="password" placeholder="AIza..." autocomplete="off" spellcheck="false">
    <p class="hint">Pegue uma chave gratuita em
      <a href="https://aistudio.google.com/api-keys" target="_blank" rel="noreferrer">aistudio.google.com/api-keys</a>.
      O modelo precisa ter voz nativa (STT + TTS + live).</p>

    <button id="save">Conectar assistente</button>
    <div id="err" class="err"></div>
  </section>

  <section id="done" class="done">
    <div class="check">&#10003;</div>
    <h1>Configuracao concluida</h1>
    <p>O Jarvis ja pode conversar. Olhe para a tela do dispositivo.</p>
    <div class="steps">
      A esfera fica <b style="color:#34d399">verde</b> quando esta ouvindo e
      <b style="color:#60a5fa">azul</b> quando esta falando.
    </div>
  </section>
</main>
<script>
const $ = (id) => document.getElementById(id);
$('key').addEventListener('keydown', (e) => {
  if (e.key === 'Enter') $('save').click();
});
$('save').addEventListener('click', async () => {
  const provider = $('provider').value;
  const model = $('model').value;
  const key = $('key').value.trim();
  const err = $('err');
  err.style.display = 'none';
  if (key.length < 10) {
    err.textContent = 'Cole uma chave de API valida.';
    err.style.display = 'block';
    return;
  }
  $('save').disabled = true;
  $('save').textContent = 'Salvando...';
  try {
    const body = new URLSearchParams({ provider, model, key });
    const res = await fetch('/api/config', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body
    });
    const data = await res.json();
    if (!res.ok || !data.ok) throw new Error(data.error || 'Falha ao salvar');
    $('form').style.display = 'none';
    $('done').style.display = 'block';
  } catch (e) {
    err.textContent = e.message || 'Nao foi possivel salvar. Tente novamente.';
    err.style.display = 'block';
    $('save').disabled = false;
    $('save').textContent = 'Conectar assistente';
  }
});
</script>
</body>
</html>)HTML";
}  // namespace

SetupPortal::SetupPortal(DeviceConfig &config) : _config(config) {}

SetupPortal::~SetupPortal() {
    stop();
}

void SetupPortal::buildCredentials() {
    const uint64_t mac = ESP.getEfuseMac();
    const uint32_t mix =
        static_cast<uint32_t>((mac >> 16) ^ (mac & 0xFFFF) ^ (mac >> 32));
    char ssid[24];
    char pass[16];
    snprintf(ssid, sizeof(ssid), "JARVIS-%04X",
             static_cast<unsigned>(mix & 0xFFFF));
    snprintf(pass, sizeof(pass), "jarvis%04X",
             static_cast<unsigned>((mix * 2654435761U) & 0xFFFF));
    _ssid = ssid;
    _password = pass;
}

String SetupPortal::qrPayload() const {
    // Formato reconhecido pela camera do iOS/Android para entrar no Wi-Fi.
    return String("WIFI:T:WPA;S:") + _ssid + ";P:" + _password + ";;";
}

bool SetupPortal::start() {
    if (_active) {
        return true;
    }

    if (_ssid.isEmpty()) {
        buildCredentials();
    }

    WiFi.mode(WIFI_AP_STA);

    IPAddress ip(192, 168, 4, 1);
    IPAddress gateway(192, 168, 4, 1);
    IPAddress mask(255, 255, 255, 0);
    WiFi.softAPConfig(ip, gateway, mask);

    uint8_t channel = 1;
    if (WiFi.status() == WL_CONNECTED) {
        const int staChannel = WiFi.channel();
        if (staChannel >= 1 && staChannel <= 13) {
            channel = static_cast<uint8_t>(staChannel);
        }
    }

    if (!WiFi.softAP(_ssid.c_str(), _password.c_str(), channel, 0, 4)) {
        Serial.println("[portal] falha ao iniciar SoftAP");
        return false;
    }

    delay(120);

    _server = new WebServer(80);
    if (_server == nullptr) {
        Serial.println("[portal] sem memoria para o WebServer");
        WiFi.softAPdisconnect(true);
        return false;
    }
    setupRoutes();
    _server->begin();

    _dns.start(53, "*", WiFi.softAPIP());
    _active = true;
    _configured = false;

    Serial.printf("[portal] AP %s / senha %s / http://%s\n", _ssid.c_str(),
                  _password.c_str(), WiFi.softAPIP().toString().c_str());
    return true;
}

void SetupPortal::stop() {
    if (!_active && _server == nullptr) {
        return;
    }

    if (_server != nullptr) {
        _server->stop();
        delete _server;
        _server = nullptr;
    }
    _dns.stop();
    if (_active) {
        WiFi.softAPdisconnect(true);
    }
    _active = false;
    Serial.println("[portal] encerrado");
}

void SetupPortal::loop() {
    if (!_active) {
        return;
    }
    _dns.processNextRequest();
    if (_server != nullptr) {
        _server->handleClient();
    }
}

bool SetupPortal::popConfigured() {
    if (!_configured) {
        return false;
    }
    _configured = false;
    return true;
}

void SetupPortal::setupRoutes() {
    _server->on("/", HTTP_GET, [this]() { handleRoot(); });
    _server->on("/api/status", HTTP_GET, [this]() { handleStatus(); });
    _server->on("/api/config", HTTP_POST, [this]() { handleSave(); });

    // Endpoints classicos de captive portal.
    const char *captive[] = {
        "/generate_204", "/gen_204", "/hotspot-detect.html",
        "/library/test/success.html", "/connecttest.txt", "/ncsi.txt",
        "/redirect", "/canonical.html", "/favicon.ico"};
    for (const char *path : captive) {
        _server->on(path, HTTP_GET, [this]() { handleCaptive(); });
    }

    _server->onNotFound([this]() { handleNotFound(); });
}

void SetupPortal::handleRoot() {
    _server->sendHeader("Cache-Control", "no-store");
    _server->send_P(200, "text/html; charset=utf-8", SETUP_HTML);
}

void SetupPortal::handleStatus() {
    String json = "{\"ok\":true,\"configured\":";
    json += _config.hasApi() ? "true" : "false";
    json += ",\"provider\":\"";
    json += _config.provider();
    json += "\",\"model\":\"";
    json += _config.model();
    json += "\",\"ssid\":\"";
    json += _ssid;
    json += "\"}";
    _server->send(200, "application/json", json);
}

void SetupPortal::handleSave() {
    const String provider = _server->arg("provider");
    const String model = _server->arg("model");
    const String key = _server->arg("key");

    if (!_config.saveApi(provider, model, key)) {
        _server->send(400, "application/json",
                      "{\"ok\":false,\"error\":\"Chave de API invalida ou vazia\"}");
        return;
    }

    _configured = true;
    _server->send(200, "application/json", "{\"ok\":true}");
    Serial.println("[portal] configuracao recebida do celular");
}

void SetupPortal::handleCaptive() {
    _server->sendHeader("Location", "http://192.168.4.1/", true);
    _server->send(302, "text/plain", "");
}

void SetupPortal::handleNotFound() {
    if (_server->uri().startsWith("/api/")) {
        _server->send(404, "application/json",
                      "{\"ok\":false,\"error\":\"nao encontrado\"}");
        return;
    }
    handleCaptive();
}
