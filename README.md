# Jarvis Home — firmware ES3C28P

Firmware de demonstração para o módulo **LCDWiki ES3C28P**:

- ESP32-S3 **N16R8** (16 MB flash + 8 MB PSRAM OPI)
- Tela IPS **2.8" 240×320** com driver **ILI9341V**
- Touch capacitivo **FT6336G**
- Codec **ES8311** + amplificador **FM8002E** + microfone MEMS
- **LVGL 8.3.11** + **TFT_eSPI 2.5.43**
- PlatformIO / Arduino framework

O projeto agora vai além da tela de “Conectado”: ele configura a chave de API
pelo celular, conversa por voz com o **Gemini Live** e mostra uma esfera de
partículas que reage ao microfone e ao alto-falante.

---

## Fluxo da interface

1. **Splash** — arte da pasta convertida para RGB565, fade de entrada e barra.
2. **Boot inteligente** — se já existe rede + chave de API salvas, o firmware
   reconecta sozinho e vai direto para a esfera. Nenhuma tela de configuração
   aparece nesse caso.
3. **Boas-vindas / Wi-Fi / Senha** — usados apenas quando ainda falta a rede.
   Scan assíncrono, lista por sinal e teclado LVGL customizado de 7 colunas.
4. **Conectado** — confirmação breve com SSID e IP; em seguida o firmware
   continua automaticamente.
5. **QR Code de configuração** — se falta a chave de API, o ESP32 cria um
   SoftAP (`WIFI_AP_STA`, preservando a rede doméstica) e mostra na tela:
   - QR code com as credenciais do AP;
   - SSID e senha do AP;
   - URL `http://192.168.4.1`.

   Ao escanear o QR, o celular entra na rede do dispositivo. Um mini DNS de
   captive portal abre a página de configuração servida pelo próprio ESP32.
6. **Página de configuração** — HTML embutido no firmware, responsivo:
   - provedor (somente Google Gemini Live por enquanto);
   - modelo com voz nativa (STT + TTS + live);
   - campo para colar a chave de API;
   - link para gerar uma chave gratuita no Google AI Studio.

   A página mostra **“Configuração concluída”** e o display mostra a mesma
   confirmação antes de abrir o assistente.
7. **Esfera de partículas** — desenhada por matemática (esfera de Fibonacci +
   projeção 3D), sem imagens e sem muitos objetos LVGL:
   - **verde** quando está ouvindo;
   - **azul** quando está falando;
   - âmbar ao conectar, cinza quando o microfone está pausado, vermelho em erro.
8. **Chat de voz** — microfone e alto-falante da placa, com transcrição curta de
   `Você:` e `IA:` embaixo da esfera. Um toque na esfera pausa/retoma o
   microfone; a engrenagem abre os ajustes.
9. **Wake word “Jarvis”** — o assistente se chama Jarvis e fica em
   `Diga Jarvis`. Quando a transcrição do Gemini contém “Jarvis”, ele acorda,
   fica verde e aceita o comando. Depois de 8 s sem atividade volta a dormir.
   O microfone continua ativo para ouvir a wake word.

### Volume

A engrenagem na esfera abre os ajustes com **Volume: NN%** e botões `-` / `+`
(passos de 10%). O valor é aplicado na hora no DAC do ES8311 e salvo na NVS.
No boot o firmware restaura o último volume.

### Wake word

A wake word usa a própria sessão Live do Gemini:

- o `systemInstruction` manda o modelo se chamar **Jarvis**, só responder
  quando for chamado pelo nome e ficar em silêncio em conversa paralela;
- os eventos `voiceActivity` do Gemini deixam a esfera verde **assim que a fala
  começa**, antes mesmo da transcrição;
- o firmware monitora `inputTranscription` e `interimInputTranscription` para
  detectar “Jarvis” localmente e manter o estado “Ouvindo...” por 8 s;
- ao detectar a wake word a esfera entra em **“Ouvindo...” na hora**, com
  prioridade sobre o estado “Falando...” por 1,2 s, e permanece verde por 8 s
  de conversa; o modelo é instruído a **não responder só à palavra “Jarvis”**,
  apenas ao comando que vier depois;
- o timer de 8 s só conta a partir do **silêncio**: enquanto o microfone
  detecta fala, `lastWakeActivity` é renovado e a esfera continua verde mesmo
  em uma fala longa. Ela só vai para azul quando o modelo começa a responder;
- no modelo 2.5 o firmware ativa `proactivity.proactiveAudio`, que ajuda a
  ignorar fala não dirigida ao assistente.

Ela funciona sem modelo extra, mas **não é um detector offline**: o áudio
continua indo para o Gemini. Para uma wake word 100% local, o próximo passo é
integrar o `wn9_jarvis_tts` do ESP-SR (ou um modelo microWakeWord), que exige
uma partição de modelos e uma sessão de treino/calibração no microfone da placa.

### Modelos disponíveis na página

O firmware foi feito para modelos de **live voice nativa** (o provedor faz STT,
TTS e conversa em tempo real). A página oferece:

| Modelo | Observação |
|---|---|
| `gemini-2.5-flash-native-audio-preview-12-2025` | padrão; o mais estável no tier gratuito |
| `gemini-3.1-flash-live-preview` | preview; pode não estar liberado em todo projeto |
| `gemini-4-live` | voz nativa; também listado como gratuito no tier |

O modelo padrão é o **Gemini 2.5 Flash Live Preview**, escolhido por ser o mais
estável para testes com chave gratuita. Se o setup de um modelo não responder
em 6 s, o firmware tenta automaticamente o 2.5 antes de mostrar erro. A API key
e o modelo ficam salvos na NVS e só mudam quando você usa a engrenagem →
**Reconfigurar API**.

---

## Persistência

Tudo fica na NVS (`Preferences`, namespace `r4bb1t`, mantido para preservar
configurações já gravadas) e sobrevive a reinícios:

- `ssid` / `pass` — rede Wi-Fi;
- `prov` / `model` — provedor e modelo de voz;
- `key` — chave de API;
- `vol` — volume do alto-falante (0–100%), ajustável nos ajustes da esfera
  (engrenagem → `-` / `+`).

O firmware só volta para a configuração quando falta rede ou chave. O Wi-Fi
salvo é reconectado automaticamente no boot; se a rede sumir, o `WifiManager`
tenta reconectar a cada poucos segundos sem derrubar a esfera.

Para apagar tudo, use a engrenagem na esfera → **RESETAR TUDO** →
**APAGAR** (pede confirmação e reinicia a placa). Alternativamente:

```bash
pio run -t erase
```

---

## Áudio

O **ES8311** é configurado por I2C (mesmo barramento do touch, GPIO15/16) e o
I2S roda em **24 kHz, 16 bits, estéreo**:

- saída do Gemini Live: PCM 24 kHz → alto-falante;
- microfone: 24 kHz → reamostrado para **16 kHz** em software antes do
  WebSocket;
- PA (GPIO1, ativo em nível baixo) só é ligado durante o playback, evitando
  ruído em repouso.

O playback usa um ring buffer de **2 MB em PSRAM** (~43 s de áudio), com
**prebuffer de 400 ms** para absorver jitter da rede e uma task própria. Se a
task de playback parar de avançar por mais de 3 s, o buffer é limpo e o estado
“Falando...” é liberado. O microfone também tem task própria, para que o
desenho do LVGL nunca bloqueie a captura.

> **Half-duplex:** como não há cancelamento de eco (AEC) no firmware, o
> microfone é pausado enquanto o modelo fala e só volta **1 s depois** do fim
> do playback (`SPEAKER_TAIL_MS`), cobrindo a fila do I2S e a cauda do alto-
> falante. Como o microfone fica desligado durante a fala, o Jarvis não envia a
> própria voz para o Gemini. Assim a esfera alterna entre **verde (ouvindo)** e
> **azul (falando)** sem o alto-falante se ouvir.

---

## Estrutura

```text
platformio.ini             Placa, TFT_eSPI, LVGL, libs e flags
include/
  lv_conf.h                Configuração do LVGL 8.3
  board_config.h           Cores, dimensões e ajustes de touch
  qrcodegen.h              Gerador de QR Code (Nayuki, MIT)
src/
  main.cpp                 Display, LVGL, touch, tick e loop principal
  ui.cpp / ui.h            Telas, QR, confirmação, esfera e ajustes
  orb.cpp / orb.h          Esfera de partículas desenhada por matemática
  qr_view.cpp / qr_view.h  QR code desenhado direto no LVGL (sem buffer extra)
  config_store.cpp/.h      Persistência na NVS
  wifi_manager.cpp/.h      Scan, conexão e reconexão automática
  setup_portal.cpp/.h      SoftAP, captive portal e página HTML
  assistant.cpp/.h         WebSocket Gemini Live + estados do assistente
  audio_io.cpp/.h          I2S duplex, tasks de mic/playback e ring buffer
  es8311.cpp/.h            Driver mínimo do codec
  qrcodegen.c              Implementação do QR Code
  splash_image.h           Arte 240×320 em RGB565 (gerado)
  touch_ft6336.cpp/.h      Driver I2C do FT6336G
tools/
  make_splash.py           Converte a arte da pasta em splash_image.h
lib/
  WebSockets/              WebSockets 2.7.3 (LGPL) com payload de 64 KB
es3c28p_pins.h             Pinagem oficial do módulo
ES3C28P_PINOUT.md          Referência de hardware
```

> A cópia local de `WebSockets` existe só para aumentar
> `WEBSOCKETS_MAX_DATA_SIZE` de 15 KB para 64 KB, necessário para os blocos de
> áudio em base64 do Gemini Live. O parser de áudio usa varredura direta do
> base64, sem copiar o blob para o ArduinoJson.

---

## Compilar e gravar

```bash
pio run
pio run -t upload
pio device monitor
```

O monitor serial usa o USB-C nativo (USB Serial/JTAG) a **115200 baud**.

Se houver mais de uma porta:

```bash
pio run -t upload --upload-port COM5
pio device monitor --port COM5
```

### Log de boot esperado

```text
 JARVIS / ES3C28P
 ESP32-S3 + ILI9341V + FT6336G + LVGL
[touch] FT6336G OK
[wifi] modo station iniciado
[es8311] codec OK (24 kHz, slave, 16-bit)
[audio] I2S 24 kHz + ES8311 OK
[cfg] wifi=sim api=nao modelo=gemini-2.5-flash-native-audio-preview-12-2025
[portal] AP JARVIS-XXXX / senha jarvisXXXX / http://192.168.4.1
```

Quando a sessão Gemini abre:

```text
[gemini] task iniciada
[gemini] websocket conectado
[gemini] setup enviado (... bytes), modelo models/gemini-2.5-flash-native-audio-preview-12-2025
[gemini] sessao pronta
[jarvis] wake word detectada
```

---

## Trocar a arte do splash

A imagem atual é `167940258.jpeg`. Para usar outra:

```bash
python tools/make_splash.py minha_arte.png
pio run -t upload
```

O script recorta a arte, inverte para preto sobre branco, encaixa em 240×320,
gera `src/splash_image.h` em RGB565 e salva `splash_preview.png`.

---

## Ajustes rápidos

### Cores invertidas

Em `platformio.ini`:

```ini
; -DTFT_INVERSION_ON=1
-DTFT_INVERSION_OFF=1
```

### Vermelho e azul trocados

```ini
-DTFT_RGB_ORDER=TFT_RGB
; ou
-DTFT_RGB_ORDER=TFT_BGR
```

### Touch com eixos trocados ou espelhado

Em `include/board_config.h`:

```cpp
#define TOUCH_SWAP_XY 1
#define TOUCH_MIRROR_X 1
#define TOUCH_MIRROR_Y 1
```

### Wi-Fi

- O ESP32-S3 trabalha apenas em **2,4 GHz**.
- Redes abertas conectam direto ao tocar.
- O scan é assíncrono; a UI continua respondendo.
- Não há tela de configuração no boot quando SSID e API já estão salvos.

### Fica em “Preparando...”

O monitor serial mostra cada etapa:

```text
[gemini] websocket conectado
[gemini] setup enviado (...), modelo ...
[gemini] setup JSON: ...
[gemini] sessao pronta
```

- Se o setup não for aceito, aparece `[gemini] erro: status=... code=...`.
- Se o modelo escolhido não responder em 6 s, o firmware tenta automaticamente
  o `gemini-2.5-flash-native-audio-preview-12-2025`.
- Se os dois falharem, o display mostra `Gemini nao respondeu`. Nesse caso,
  confira no AI Studio se o projeto tem Live API liberada e se a chave é de um
  projeto com o modelo disponível.

### Áudio sem som / microfone fraco

- Confira se o módulo tem **ES8311** (algumas variantes não têm áudio).
- O PA é GPIO1 (ativo em nível baixo) e o codec fica em `0x18` no I2C.
- Ajuste o volume em `AudioIO::begin()` (`setVolume(78)`) e o ganho do
  microfone em `setMicGain(0x04)` (≈ +24 dB).

---

## Limitações atuais

- Textos da UI em ASCII para usar as fontes Montserrat padrão do LVGL; as
  transcrições do Gemini são convertidas para ASCII antes de aparecer na tela.
- Toque simples (um ponto).
- Ainda sem AEC; por isso o microfone é pausado enquanto a IA fala.
- Apenas o provedor **Google Gemini Live** está implementado.
- Sessões de áudio do Gemini duram até 15 minutos; o firmware reconecta e
  reenvia o setup automaticamente quando o WebSocket cair.
- O WebSocket usa TLS sem validação de certificado (`setInsecure`), adequado
  para protótipo. Para produção, embute a CA raiz.
- A chave de API fica em texto puro na NVS; use uma chave de teste e revogue se
  necessário.
- Sem SD, LED RGB ou OTA nesta versão.

## Próximos passos sugeridos

- Adicionar cancelamento de eco (AEC) ou botão push-to-talk.
- Suportar OpenAI Realtime e outros provedores com live voice.
- Usar fonte customizada com acentuação brasileira.
- Explorar microSD, LED RGB e OTA.
- Migrar a validação TLS para CA raiz e chaves temporárias (ephemeral tokens).
