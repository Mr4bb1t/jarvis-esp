#include "assistant.h"

#include <ArduinoJson.h>
#include <WebSocketsClient.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <mbedtls/base64.h>

#include <atomic>
#include <string.h>

#include "audio_io.h"
#include "config_store.h"

namespace {
constexpr const char *GEMINI_HOST = "generativelanguage.googleapis.com";
constexpr const char *GEMINI_PATH =
    "/ws/google.ai.generativelanguage.v1beta.GenerativeService."
    "BidiGenerateContent";
constexpr const char *STABLE_MODEL =
    "gemini-2.5-flash-native-audio-preview-12-2025";
constexpr uint32_t TASK_STACK = 18432;
constexpr uint32_t SPEAKER_TAIL_MS = 1000;
constexpr uint32_t WAKE_IDLE_TIMEOUT_MS = 8000;
constexpr uint8_t SPEECH_LEVEL_THRESHOLD = 8;

bool payloadLooksJson(const uint8_t *data, size_t length) {
    if (data == nullptr || length == 0) {
        return false;
    }

    size_t i = 0;
    while (i < length && (data[i] == ' ' || data[i] == '\r' ||
                          data[i] == '\n' || data[i] == '\t')) {
        ++i;
    }
    if (i < length && data[i] == '{') {
        return true;
    }

    const size_t limit = length < 256 ? length : 256;
    static const char *tokens[] = {
        "\"setupComplete\"", "\"serverContent\"", "\"error\"",
        "\"goAway\"",        "\"usageMetadata\"", "\"sessionResumptionUpdate\""};
    for (const char *token : tokens) {
        const size_t tokenLen = strlen(token);
        if (limit < tokenLen) {
            continue;
        }
        for (size_t p = 0; p + tokenLen <= limit; ++p) {
            if (memcmp(data + p, token, tokenLen) == 0) {
                return true;
            }
        }
    }
    return false;
}

String toAscii(const String &input) {
    String out;
    out.reserve(input.length());

    for (size_t i = 0; i < input.length(); ++i) {
        const uint8_t c = static_cast<uint8_t>(input[i]);
        if (c < 0x80) {
            out += static_cast<char>(c);
            continue;
        }

        if (c == 0xC3 && i + 1 < input.length()) {
            const uint8_t d = static_cast<uint8_t>(input[++i]);
            switch (d) {
                case 0xA1: case 0xA0: case 0xA2: case 0xA3: case 0xA4:
                    out += 'a'; break;
                case 0x81: case 0x80: case 0x82: case 0x83: case 0x84:
                    out += 'A'; break;
                case 0xA9: case 0xA8: case 0xAA: case 0xAB:
                    out += 'e'; break;
                case 0x89: case 0x88: case 0x8A: case 0x8B:
                    out += 'E'; break;
                case 0xAD: case 0xAC: case 0xAE: case 0xAF:
                    out += 'i'; break;
                case 0x8D: case 0x8C: case 0x8E: case 0x8F:
                    out += 'I'; break;
                case 0xB3: case 0xB2: case 0xB4: case 0xB5: case 0xB6:
                    out += 'o'; break;
                case 0x93: case 0x92: case 0x94: case 0x95: case 0x96:
                    out += 'O'; break;
                case 0xBA: case 0xB9: case 0xBB: case 0xBC:
                    out += 'u'; break;
                case 0x9A: case 0x99: case 0x9B: case 0x9C:
                    out += 'U'; break;
                case 0xA7:
                    out += 'c'; break;
                case 0x87:
                    out += 'C'; break;
                case 0xB1:
                    out += 'n'; break;
                case 0x91:
                    out += 'N'; break;
                default:
                    out += '?'; break;
            }
            continue;
        }

        // Consome eventuais bytes de continuacao e troca por um caractere
        // simples, o suficiente para as fontes Montserrat do LVGL.
        while (i + 1 < input.length() &&
               (static_cast<uint8_t>(input[i + 1]) & 0xC0) == 0x80) {
            ++i;
        }
        out += '?';
    }

    return out;
}
}  // namespace

struct Assistant::Impl {
    DeviceConfig *config = nullptr;
    AudioIO *audio = nullptr;

    WebSocketsClient ws;
    SemaphoreHandle_t mutex = nullptr;
    std::atomic<TaskHandle_t> task{nullptr};
    std::atomic<bool> stopRequested{false};
    std::atomic<bool> running{false};
    std::atomic<AssistantState> state{AssistantState::Idle};

    std::atomic<bool> setupComplete{false};
    std::atomic<bool> serverSpeaking{false};
    std::atomic<bool> turnComplete{true};
    std::atomic<bool> micAllowed{false};
    std::atomic<bool> muted{false};
    std::atomic<uint8_t> level{0};
    std::atomic<bool> wakeActive{false};
    std::atomic<uint32_t> lastWakeActivity{0};
    std::atomic<uint32_t> wakeFlashUntil{0};
    std::atomic<uint32_t> voiceActivityUntil{0};
    std::atomic<uint32_t> speechActiveUntil{0};
    std::atomic<uint32_t> errorUntil{0};
    std::atomic<uint32_t> lastAudioMs{0};
    std::atomic<uint32_t> lastSetupMs{0};
    std::atomic<bool> sendEndRequested{false};

    String status;
    String userText;
    String aiText;
    String userAccum;
    String aiAccum;
    String apiKey;
    String model;
    String activeModel;
    bool fallbackAttempted = false;
    bool useModelEndpoint = false;
    bool needRebegin = false;

    String wsTextBuffer;
    bool wsTextActive = false;
    bool userTurnActive = false;

    void lock() {
        if (mutex != nullptr) {
            xSemaphoreTake(mutex, portMAX_DELAY);
        }
    }
    void unlock() {
        if (mutex != nullptr) {
            xSemaphoreGive(mutex);
        }
    }

    void setStatus(const String &text) {
        lock();
        if (status != text) {
            status = text;
        }
        unlock();
    }

    void appendUser(const String &text) {
        if (text.isEmpty()) {
            return;
        }
        const String clean = toAscii(text);
        if (!userTurnActive) {
            userAccum = "";
            userTurnActive = true;
        }
        userAccum += clean;
        if (userAccum.length() > 220) {
            userAccum.remove(0, userAccum.length() - 220);
        }
        lock();
        userText = userAccum;
        unlock();
    }

    void appendAi(const String &text) {
        if (text.isEmpty()) {
            return;
        }
        const String clean = toAscii(text);
        aiAccum += clean;
        if (aiAccum.length() > 300) {
            aiAccum.remove(0, aiAccum.length() - 300);
        }
        lock();
        aiText = aiAccum;
        unlock();
    }

    static bool containsWakeWord(const String &text) {
        String lower = toAscii(text);
        lower.toLowerCase();
        lower.replace(" ", "");
        lower.replace("-", "");
        static const char *words[] = {"jarvis", "jarves", "jarvez", "javis",
                                      "jarvs", "jarvi"};
        for (const char *word : words) {
            if (lower.indexOf(word) >= 0) {
                return true;
            }
        }
        return false;
    }

    void checkWakeText(const char *text) {
        if (text == nullptr) {
            return;
        }

        Serial.printf("[jarvis] ouvi: %s\n", text);

        if (containsWakeWord(String(text))) {
            if (!wakeActive.exchange(true)) {
                Serial.println("[jarvis] wake word detectada");
            }
            wakeFlashUntil.store(millis() + 1200);
        }
        if (wakeActive.load()) {
            lastWakeActivity.store(millis());
        }
    }

    void touchWakeActivity() {
        if (wakeActive.load()) {
            lastWakeActivity.store(millis());
        }
    }

    void beginModelTurn() {
        if (turnComplete.load()) {
            aiAccum = "";
            lock();
            aiText = "";
            unlock();
            turnComplete.store(false);
        }
    }

    void sendAudioStreamEnd() {
        if (!ws.isConnected()) {
            return;
        }
        static const char *END = "{\"realtimeInput\":{\"audioStreamEnd\":true}}";
        ws.sendTXT(END);
    }

    void sendSetup() {
        JsonDocument doc;

        const String modelName = activeModel.startsWith("models/")
                                     ? activeModel
                                     : String("models/") + activeModel;
        doc["setup"]["model"] = modelName;
        doc["setup"]["generationConfig"]["responseModalities"][0] = "AUDIO";

        // Mistura proposital: o parser JSON do Live aceita os nomes proto
        // snake_case aninhados, e esta e a forma validada em campo no ESP32.
        doc["setup"]["generationConfig"]["speechConfig"]["voice_config"]
            ["prebuilt_voice_config"]["voice_name"] = "Kore";

        doc["setup"]["systemInstruction"]["role"] = "user";
        doc["setup"]["systemInstruction"]["parts"][0]["text"] =
            "Seu nome e Jarvis. Voce e um assistente pessoal por voz, "
            "simpatico e direto. Fale em portugues do Brasil, com frases "
            "curtas e naturais. O usuario precisa te chamar pelo nome Jarvis "
            "para iniciar uma conversa: quando ouvir Jarvis, fique em "
            "silencio e aguarde o comando; nao responda apenas a palavra de "
            "ativacao. Enquanto ouvir "
            "conversa que nao for dirigida a voce, fique em silencio e nao "
            "responda. Nao use listas nem formatacao; responda como uma "
            "conversa falada. Se nao souber algo, diga que nao sabe. Se "
            "perguntarem seu nome, diga que voce e o Jarvis.";

        doc["setup"]["inputAudioTranscription"].to<JsonObject>();
        doc["setup"]["outputAudioTranscription"].to<JsonObject>();

        JsonObject vad =
            doc["setup"]["realtimeInputConfig"]["automatic_activity_detection"]
                .to<JsonObject>();
        vad["start_of_speech_sensitivity"] = "START_SENSITIVITY_LOW";
        vad["end_of_speech_sensitivity"] = "END_SENSITIVITY_LOW";
        vad["prefix_padding_ms"] = 300;
        vad["silence_duration_ms"] = 700;

        // O 2.5 aceita proatividade; isso ajuda a ignorar conversa que nao
        // foi dirigida ao Jarvis. No 3.1/4 o campo nao e suportado.
        if (activeModel.indexOf("2.5") >= 0) {
            doc["setup"]["proactivity"]["proactiveAudio"] = true;
        }

        String message;
        message.reserve(1024);
        serializeJson(doc, message);

        if (ws.sendTXT(message)) {
            lastSetupMs.store(millis());
            Serial.printf("[gemini] setup enviado (%u bytes), modelo %s\n",
                          static_cast<unsigned>(message.length()),
                          modelName.c_str());
            Serial.printf("[gemini] setup JSON: %s\n", message.c_str());
        } else {
            Serial.println("[gemini] falha ao enviar setup");
        }
    }

    void sendMicChunk() {
        if (!audio->ok()) {
            return;
        }

        int16_t pcm[640];
        size_t samples = 0;
        if (!audio->popMicChunk(pcm, samples) || samples == 0) {
            return;
        }

        unsigned char encoded[1800];
        size_t encodedLen = 0;
        const size_t inputBytes = samples * sizeof(int16_t);
        if (mbedtls_base64_encode(encoded, sizeof(encoded), &encodedLen,
                                  reinterpret_cast<const unsigned char *>(pcm),
                                  inputBytes) != 0) {
            return;
        }
        encoded[encodedLen] = '\0';

        char message[2048];
        const int length = snprintf(
            message, sizeof(message),
            "{\"realtimeInput\":{\"audio\":{\"data\":\"%s\","
            "\"mimeType\":\"audio/pcm;rate=16000\"}}}",
            reinterpret_cast<char *>(encoded));

        if (length > 0) {
            ws.sendTXT(message, static_cast<size_t>(length));
        }
    }

    static int findBytes(const uint8_t *data, size_t length, size_t from,
                         const char *needle) {
        const size_t needleLen = strlen(needle);
        if (needleLen == 0 || from >= length || length - from < needleLen) {
            return -1;
        }
        for (size_t i = from; i + needleLen <= length; ++i) {
            if (memcmp(data + i, needle, needleLen) == 0) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    static bool isJsonSpace(uint8_t c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    }

    void extractAudio(const uint8_t *data, size_t length) {
        if (!audio->ok() || data == nullptr) {
            return;
        }

        bool played = false;
        size_t pos = 0;

        while (pos + 12 < length) {
            const int anchor = findBytes(data, length, pos, "\"inlineData\"");
            if (anchor < 0) {
                break;
            }

            const int dataKey =
                findBytes(data, length, static_cast<size_t>(anchor) + 12,
                          "\"data\"");
            if (dataKey < 0) {
                break;
            }

            size_t i = static_cast<size_t>(dataKey) + 6;
            while (i < length && isJsonSpace(data[i])) {
                ++i;
            }
            if (i >= length || data[i] != ':') {
                pos = static_cast<size_t>(dataKey) + 6;
                continue;
            }
            ++i;
            while (i < length && isJsonSpace(data[i])) {
                ++i;
            }
            if (i >= length || data[i] != '"') {
                pos = static_cast<size_t>(dataKey) + 6;
                continue;
            }
            ++i;

            const size_t spanStart = i;
            while (i < length && data[i] != '"') {
                ++i;
            }
            if (i >= length) {
                break;
            }

            const size_t spanLen = i - spanStart;
            if (spanLen > 0) {
                const size_t capacity = (spanLen * 3U) / 4U + 8U;
                uint8_t *buffer = static_cast<uint8_t *>(heap_caps_malloc(
                    capacity, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
                if (buffer == nullptr) {
                    buffer = static_cast<uint8_t *>(malloc(capacity));
                }
                if (buffer != nullptr) {
                    size_t decodedLen = 0;
                    const int rc = mbedtls_base64_decode(
                        buffer, capacity, &decodedLen, data + spanStart, spanLen);
                    if (rc == 0 && decodedLen > 0) {
                        audio->playPcm(buffer, decodedLen);
                        played = true;
                    }
                    heap_caps_free(buffer);
                }
            }

            pos = i + 1;
        }

        if (played) {
            serverSpeaking.store(true);
            lastAudioMs.store(millis());
            turnComplete.store(false);
            if (!wakeActive.load()) {
                wakeActive.store(true);
                wakeFlashUntil.store(millis() + 1200);
            }
            touchWakeActivity();
            state.store(AssistantState::Speaking);
            setStatus("Falando...");
        }
    }

    void setError(const String &message) {
        setupComplete.store(false);
        serverSpeaking.store(false);
        turnComplete.store(true);
        micAllowed.store(false);
        audio->setMicEnabled(false);
        audio->clearPlayback();
        state.store(AssistantState::Error);
        errorUntil.store(millis() + 8000);
        setStatus(message);
    }

    void handleText(const char *payload, size_t length) {
        // O audio e decodificado por varredura direta do base64, sem copiar o
        // blob para o ArduinoJson. Assim um frame de 40 KB nao estoura o heap.
        extractAudio(reinterpret_cast<const uint8_t *>(payload), length);

        JsonDocument filter;
        filter["setupComplete"] = true;
        filter["goAway"] = true;
        filter["error"] = true;
        filter["voiceActivity"] = true;
        JsonObject filterServer = filter["serverContent"].to<JsonObject>();
        filterServer["turnComplete"] = true;
        filterServer["interrupted"] = true;
        filterServer["inputTranscription"] = true;
        filterServer["interimInputTranscription"] = true;
        filterServer["outputTranscription"] = true;

        JsonDocument doc;
        const DeserializationError err = deserializeJson(
            doc, payload, length, DeserializationOption::Filter(filter));
        if (err) {
            Serial.printf("[gemini] JSON invalido (%u bytes): %s\n",
                          static_cast<unsigned>(length), err.c_str());
            Serial.printf("[gemini] inicio: %.220s\n", payload);
            return;
        }

        JsonObject voiceActivity = doc["voiceActivity"];
        if (!voiceActivity.isNull()) {
            const char *type = voiceActivity["type"];
            if (type != nullptr) {
                if (strstr(type, "START") != nullptr) {
                    voiceActivityUntil.store(millis() + 3000);
                } else if (strstr(type, "END") != nullptr) {
                    const uint32_t minimum = millis() + 1500;
                    if (voiceActivityUntil.load() < minimum) {
                        voiceActivityUntil.store(minimum);
                    }
                }
                Serial.printf("[jarvis] voz: %s\n", type);
            }
        }

        if (!doc["setupComplete"].isNull()) {
            setupComplete.store(true);
            turnComplete.store(true);
            serverSpeaking.store(false);
            lastSetupMs.store(0);
            wakeActive.store(false);
            lastWakeActivity.store(0);
            state.store(AssistantState::Waiting);
            setStatus("Diga Jarvis");
            Serial.println("[gemini] sessao pronta");
            return;
        }

        JsonObject server = doc["serverContent"];
        if (!server.isNull()) {
            const bool interrupted = server["interrupted"] | false;
            if (interrupted) {
                audio->clearPlayback();
                serverSpeaking.store(false);
                turnComplete.store(true);
                userTurnActive = false;
                touchWakeActivity();
                state.store(AssistantState::Listening);
                setStatus("Ouvindo...");
            }

            const bool inputDone = server["turnComplete"] | false;

            const char *interimText =
                server["interimInputTranscription"]["text"];
            if (interimText != nullptr) {
                checkWakeText(interimText);
            }

            const char *inputText = server["inputTranscription"]["text"];
            if (inputText != nullptr) {
                checkWakeText(inputText);
                appendUser(String(inputText));
            }

            const char *outputText = server["outputTranscription"]["text"];
            if (outputText != nullptr) {
                beginModelTurn();
                appendAi(String(outputText));
                touchWakeActivity();
            }

            if (inputDone) {
                // A resposta do modelo pode chegar no mesmo pacote; o estado
                // de escuta so volta quando o playback local esvaziar.
                turnComplete.store(true);
                userTurnActive = false;
                touchWakeActivity();
            }
        }

        if (!doc["goAway"].isNull()) {
            Serial.println("[gemini] goAway recebido");
            ws.disconnect();
            return;
        }

        JsonObject error = doc["error"];
        if (!error.isNull()) {
            String message = error["message"] | "Erro na API";
            Serial.printf("[gemini] erro: status=%s code=%d msg=%s\n",
                          error["status"] | "?", error["code"] | 0,
                          message.c_str());
            if (message.length() > 70) {
                message = message.substring(0, 70);
            }
            setError(toAscii(message));
        }
    }

    void handleEvent(WStype_t type, uint8_t *payload, size_t length) {
        switch (type) {
            case WStype_CONNECTED:
                Serial.println("[gemini] websocket conectado");
                setupComplete.store(false);
                serverSpeaking.store(false);
                turnComplete.store(true);
                micAllowed.store(false);
                lastSetupMs.store(0);
                wakeActive.store(false);
                lastWakeActivity.store(0);
                voiceActivityUntil.store(0);
                speechActiveUntil.store(0);
                audio->setMicEnabled(false);
                audio->clearPlayback();
                state.store(AssistantState::Connecting);
                setStatus("Preparando...");
                sendSetup();
                break;

            case WStype_DISCONNECTED: {
                const bool keepError =
                    state.load() == AssistantState::Error &&
                    millis() < errorUntil.load();

                wsTextActive = false;
                wsTextBuffer = "";
                setupComplete.store(false);
                serverSpeaking.store(false);
                turnComplete.store(true);
                micAllowed.store(false);
                lastSetupMs.store(0);
                audio->setMicEnabled(false);
                audio->clearPlayback();

                String reason;
                if (payload != nullptr && length > 0) {
                    reason = String(reinterpret_cast<char *>(payload), length);
                }
                Serial.printf("[gemini] websocket desconectado: %s\n",
                              reason.c_str());
                if (reason.indexOf("401") >= 0 ||
                    reason.indexOf("403") >= 0 ||
                    reason.indexOf("API key") >= 0) {
                    state.store(AssistantState::Error);
                    errorUntil.store(millis() + 8000);
                    setStatus("Chave de API invalida");
                } else if (keepError) {
                    // Mantem a mensagem de erro na tela ate o proximo setup.
                } else {
                    state.store(AssistantState::Connecting);
                    setStatus("Reconectando...");
                }
                break;
            }

            case WStype_ERROR:
                Serial.println("[gemini] websocket erro");
                state.store(AssistantState::Error);
                errorUntil.store(millis() + 5000);
                setStatus("Erro na conexao");
                break;

            case WStype_TEXT:
                if (!setupComplete.load() && length < 2048) {
                    Serial.printf("[gemini] rx texto %u: %.180s\n",
                                  static_cast<unsigned>(length), payload);
                }
                handleText(reinterpret_cast<const char *>(payload), length);
                break;

            case WStype_BIN:
                if (payloadLooksJson(payload, length)) {
                    // Varias implementacoes do Live entregam o JSON
                    // (setupComplete/serverContent) em frames binarios.
                    if (!setupComplete.load()) {
                        Serial.printf("[gemini] rx binario JSON %u: %.180s\n",
                                      static_cast<unsigned>(length), payload);
                    }
                    handleText(reinterpret_cast<const char *>(payload), length);
                } else if (audio->ok() && length > 0) {
                    // Alguns endpoints mandam o PCM 24 kHz cru em frame
                    // binario. Nesse caso toca direto.
                    serverSpeaking.store(true);
                    turnComplete.store(false);
                    lastAudioMs.store(millis());
                    if (!wakeActive.load()) {
                        wakeActive.store(true);
                        wakeFlashUntil.store(millis() + 1200);
                    }
                    touchWakeActivity();
                    state.store(AssistantState::Speaking);
                    setStatus("Falando...");
                    audio->playPcm(payload, length);
                }
                break;

            case WStype_FRAGMENT_TEXT_START:
            case WStype_FRAGMENT_BIN_START:
                wsTextBuffer = String(reinterpret_cast<const char *>(payload),
                                      length);
                wsTextActive = true;
                break;

            case WStype_FRAGMENT:
                if (wsTextActive) {
                    if (wsTextBuffer.length() + length > 64 * 1024) {
                        wsTextActive = false;
                        wsTextBuffer = "";
                    } else {
                        wsTextBuffer.concat(
                            reinterpret_cast<const char *>(payload), length);
                    }
                }
                break;

            case WStype_FRAGMENT_FIN:
                if (wsTextActive) {
                    if (wsTextBuffer.length() + length <= 64 * 1024) {
                        wsTextBuffer.concat(
                            reinterpret_cast<const char *>(payload), length);
                        handleText(wsTextBuffer.c_str(), wsTextBuffer.length());
                    }
                    wsTextActive = false;
                    wsTextBuffer = "";
                }
                break;

            default:
                break;
        }
    }

    void updateState() {
        const uint32_t lastPlay = audio->lastPlaybackMs();
        const bool speakerQuiet =
            !audio->playbackActive() &&
            (lastPlay == 0 || millis() - lastPlay > SPEAKER_TAIL_MS);

        if (audio->ok() && setupComplete.load() && !muted.load() &&
            !serverSpeaking.load() && speakerQuiet && ws.isConnected()) {
            if (!micAllowed.load()) {
                micAllowed.store(true);
                audio->setMicEnabled(true);
            }
        } else {
            if (micAllowed.load()) {
                micAllowed.store(false);
                audio->setMicEnabled(false);
                sendAudioStreamEnd();
            }
        }

        if (turnComplete.load() && serverSpeaking.load() &&
            !audio->playbackActive()) {
            serverSpeaking.store(false);
        }

        // Rede de seguranca: se o servidor parar de mandar audio sem enviar
        // turnComplete, nao deixamos o microfone travado para sempre.
        if (serverSpeaking.load() && !turnComplete.load() &&
            !audio->playbackActive() &&
            millis() - lastAudioMs.load() > 4000) {
            turnComplete.store(true);
        }

        // Se ha audio no ring buffer mas a task de playback parou de avancar,
        // limpa para nao ficar preso em "Falando..." com o som cortado.
        if (!audio->prebuffering() && audio->playbackBuffered() > 256 &&
            lastPlay != 0 && millis() - lastPlay > 3000) {
            Serial.println("[audio] playback travado; limpando buffer");
            audio->clearPlayback();
            serverSpeaking.store(false);
            turnComplete.store(true);
        }

        const uint8_t currentLevel = audio->level();
        level.store(currentLevel);

        // O nivel do microfone e a fonte de verdade para "estou ouvindo".
        // Mesmo que a transcricao/wake word ainda nao tenha chegado, uma fala
        // longa mantem a esfera verde. O hangover cobre pausas curtas.
        if (currentLevel > SPEECH_LEVEL_THRESHOLD) {
            speechActiveUntil.store(millis() + 700);
            if (wakeActive.load()) {
                lastWakeActivity.store(millis());
            }
        }

        if (state.load() == AssistantState::Error &&
            millis() < errorUntil.load()) {
            return;
        }

        if (!ws.isConnected()) {
            if (state.load() != AssistantState::Error) {
                state.store(AssistantState::Connecting);
                setStatus("Conectando...");
            }
            return;
        }

        if (!setupComplete.load()) {
            const uint32_t setupAt = lastSetupMs.load();
            if (setupAt != 0 && millis() - setupAt > 6000) {
                Serial.println("[gemini] timeout esperando setupComplete");
                lastSetupMs.store(0);

                if (!fallbackAttempted && activeModel != STABLE_MODEL) {
                    fallbackAttempted = true;
                    activeModel = STABLE_MODEL;
                    Serial.printf("[gemini] tentando modelo alternativo: %s\n",
                                  activeModel.c_str());
                    setStatus("Tentando modelo alternativo...");
                    errorUntil.store(0);
                    ws.disconnect();
                    return;
                }

                if (!useModelEndpoint) {
                    useModelEndpoint = true;
                    needRebegin = true;
                    Serial.println(
                        "[gemini] tentando endpoint por modelo (:BidiGenerateContent)");
                    setStatus("Testando endpoint alternativo...");
                    errorUntil.store(0);
                    ws.disconnect();
                    return;
                }

                setStatus("Gemini nao respondeu");
                errorUntil.store(millis() + 4000);
                state.store(AssistantState::Error);
                ws.disconnect();
                return;
            }
            state.store(AssistantState::Connecting);
            setStatus("Preparando...");
            return;
        }

        if (muted.load()) {
            state.store(AssistantState::Muted);
            setStatus("Microfone pausado");
            return;
        }

        // Flash verde de reconhecimento da wake word, mesmo que o modelo
        // comece a falar logo em seguida. Tem prioridade sobre "Falando..."
        // para o usuario ver que foi ouvido.
        if ((wakeActive.load() && millis() < wakeFlashUntil.load()) ||
            millis() < voiceActivityUntil.load()) {
            state.store(AssistantState::Listening);
            setStatus("Ouvindo...");
            return;
        }

        if (serverSpeaking.load() || audio->playbackActive() ||
            !speakerQuiet) {
            state.store(AssistantState::Speaking);
            setStatus("Falando...");
            return;
        }

        // Fala do usuario em andamento (ou pausa curta): continua ouvindo.
        if (millis() < speechActiveUntil.load()) {
            state.store(AssistantState::Listening);
            setStatus("Ouvindo...");
            return;
        }

        if (wakeActive.load() &&
            millis() - lastWakeActivity.load() > WAKE_IDLE_TIMEOUT_MS) {
            wakeActive.store(false);
            resetTranscript();
            Serial.println("[jarvis] wake word timeout; aguardando Jarvis");
        }

        if (!wakeActive.load()) {
            state.store(AssistantState::Waiting);
            setStatus("Diga Jarvis");
            return;
        }

        state.store(AssistantState::Listening);
        setStatus("Ouvindo...");
    }

    bool checkModelLive(const String &modelName) {
        WiFiClientSecure probe;
        probe.setInsecure();
        probe.setTimeout(8);
        Serial.printf("[gemini] REST check: %s\n", modelName.c_str());

        if (!probe.connect(GEMINI_HOST, 443, 8000)) {
            Serial.println("[gemini] REST: falha ao conectar");
            return false;
        }

        String model = modelName;
        if (model.startsWith("models/")) {
            model.remove(0, 7);
        }

        String path = "/v1beta/models/";
        path += model;
        path += "?key=";
        path += apiKey;

        String request = "GET ";
        request += path;
        request += " HTTP/1.1\r\nHost: ";
        request += GEMINI_HOST;
        request += "\r\nConnection: close\r\n\r\n";
        probe.print(request);

        String response;
        response.reserve(4096);
        const uint32_t start = millis();
        while ((probe.connected() || probe.available()) &&
               millis() - start < 8000 && response.length() < 4096) {
            while (probe.available() && response.length() < 4096) {
                response += static_cast<char>(probe.read());
            }
            delay(5);
        }
        probe.stop();

        const int statusPos = response.indexOf("HTTP/1.1 ");
        String status = "?";
        if (statusPos >= 0) {
            const int end = response.indexOf("\r", statusPos);
            status = response.substring(statusPos + 9,
                                        end > statusPos ? end : statusPos + 20);
        }

        const bool live = response.indexOf("bidiGenerateContent") >= 0;
        Serial.printf("[gemini] REST %s: status=%s live=%s\n",
                      modelName.c_str(), status.c_str(), live ? "sim" : "nao");

        const int methodsPos = response.indexOf("\"supportedGenerationMethods\"");
        if (methodsPos >= 0) {
            int end = response.indexOf(']', methodsPos);
            if (end < 0) {
                end = methodsPos + 200;
            }
            String methods = response.substring(methodsPos, end + 1);
            if (methods.length() > 220) {
                methods = methods.substring(0, 220);
            }
            Serial.printf("[gemini] REST methods: %s\n", methods.c_str());
        } else if (!live) {
            Serial.printf("[gemini] REST body: %.400s\n", response.c_str());
        }

        return live;
    }

    String wsPath() const {
        String path;
        if (useModelEndpoint) {
            String model = activeModel;
            if (model.startsWith("models/")) {
                model.remove(0, 7);
            }
            path = "/v1beta/models/";
            path += model;
            path += ":BidiGenerateContent?alt=ws&key=";
            path += apiKey;
        } else {
            path = GEMINI_PATH;
            path += "?key=";
            path += apiKey;
        }
        return path;
    }

    void run() {
        const bool activeLive = checkModelLive(activeModel);
        if (!activeLive && activeModel != STABLE_MODEL) {
            Serial.println("[gemini] modelo atual sem bidiGenerateContent; "
                           "verificando o 2.5");
            if (checkModelLive(STABLE_MODEL)) {
                activeModel = STABLE_MODEL;
                fallbackAttempted = true;
                Serial.printf("[gemini] usando modelo Live: %s\n",
                              activeModel.c_str());
            }
        }

        ws.setReconnectInterval(3000);
        ws.enableHeartbeat(20000, 12000, 2);
        ws.setExtraHeaders("");
        ws.onEvent([this](WStype_t type, uint8_t *payload, size_t length) {
            handleEvent(type, payload, length);
        });

        // Fingerprint vazio = TLS insecure; protocolo vazio evita enviar
        // "Sec-WebSocket-Protocol: arduino", que a API do Gemini nao usa.
        {
            const String path = wsPath();
            ws.beginSSL(GEMINI_HOST, 443, path.c_str(), "", "");
        }

        while (!stopRequested.load()) {
            if (needRebegin) {
                needRebegin = false;
                ws.disconnect();
                const String path = wsPath();
                ws.beginSSL(GEMINI_HOST, 443, path.c_str(), "", "");
            }

            ws.loop();

            if (sendEndRequested.exchange(false) && ws.isConnected()) {
                sendAudioStreamEnd();
            }

            if (setupComplete.load() && micAllowed.load()) {
                sendMicChunk();
            }

            updateState();
            vTaskDelay(pdMS_TO_TICKS(5));
        }

        ws.disconnect();
        audio->setMicEnabled(false);
        audio->clearPlayback();
        running.store(false);
        task.store(nullptr);
        vTaskDelete(nullptr);
    }

    static void taskEntry(void *arg) {
        static_cast<Impl *>(arg)->run();
    }

    void start() {
        if (running.load() || task.load() != nullptr) {
            return;
        }
        if (config == nullptr || audio == nullptr) {
            return;
        }
        if (!audio->ok()) {
            state.store(AssistantState::Error);
            setStatus("Audio indisponivel");
            return;
        }
        if (!config->hasApi()) {
            state.store(AssistantState::Idle);
            setStatus("Configure a API");
            return;
        }

        apiKey = config->apiKey();
        model = config->model();
        activeModel = model;
        fallbackAttempted = false;
        useModelEndpoint = false;
        needRebegin = false;
        if (apiKey.isEmpty() || model.isEmpty()) {
            state.store(AssistantState::Error);
            setStatus("Configuracao incompleta");
            return;
        }

        resetTranscript();
        audio->clearPlayback();
        audio->setMicEnabled(false);
        stopRequested.store(false);
        setupComplete.store(false);
        serverSpeaking.store(false);
        turnComplete.store(true);
        micAllowed.store(false);
        muted.store(false);
        level.store(0);
        errorUntil.store(0);
        lastAudioMs.store(0);
        lastSetupMs.store(0);
        wakeActive.store(false);
        lastWakeActivity.store(0);
        voiceActivityUntil.store(0);
        speechActiveUntil.store(0);
        sendEndRequested.store(false);
        state.store(AssistantState::Connecting);
        setStatus("Conectando...");

        running.store(true);
        TaskHandle_t handle = nullptr;
        const BaseType_t created = xTaskCreatePinnedToCore(
            taskEntry, "assistant", TASK_STACK, this, 3, &handle, 0);
        if (created != pdPASS) {
            running.store(false);
            state.store(AssistantState::Error);
            setStatus("Sem memoria para a task");
            Serial.println("[gemini] falha ao criar task");
            return;
        }
        task.store(handle);
        Serial.println("[gemini] task iniciada");
    }

    void stop() {
        if (!running.load() && task.load() == nullptr) {
            return;
        }

        stopRequested.store(true);
        const uint32_t startMs = millis();
        while (task.load() != nullptr && millis() - startMs < 2500) {
            vTaskDelay(pdMS_TO_TICKS(20));
        }

        if (task.load() == nullptr) {
            running.store(false);
            stopRequested.store(false);
            state.store(AssistantState::Idle);
            setStatus("Desligado");
            Serial.println("[gemini] task encerrada");
        } else {
            Serial.println("[gemini] timeout ao encerrar task");
        }
    }

    void resetTranscript() {
        lock();
        userText = "";
        aiText = "";
        userAccum = "";
        aiAccum = "";
        unlock();
        userTurnActive = false;
    }
};

void Assistant::begin(DeviceConfig &config, AudioIO &audio) {
    if (_impl != nullptr) {
        return;
    }

    _impl = new Impl();
    _impl->config = &config;
    _impl->audio = &audio;
    _impl->mutex = xSemaphoreCreateMutex();
    _impl->setStatus("Aguardando configuracao");
}

void Assistant::start() {
    if (_impl != nullptr) {
        _impl->start();
    }
}

void Assistant::stop() {
    if (_impl != nullptr) {
        _impl->stop();
    }
}

bool Assistant::running() const {
    return _impl != nullptr && _impl->running.load();
}

AssistantState Assistant::state() const {
    return _impl != nullptr ? _impl->state.load() : AssistantState::Idle;
}

String Assistant::statusText() const {
    if (_impl == nullptr) {
        return String("Aguardando configuracao");
    }
    _impl->lock();
    String value = _impl->status;
    _impl->unlock();
    return value;
}

String Assistant::userText() const {
    if (_impl == nullptr) {
        return String();
    }
    _impl->lock();
    String value = _impl->userText;
    _impl->unlock();
    return value;
}

String Assistant::aiText() const {
    if (_impl == nullptr) {
        return String();
    }
    _impl->lock();
    String value = _impl->aiText;
    _impl->unlock();
    return value;
}

String Assistant::providerName() const {
    if (_impl == nullptr || _impl->config == nullptr) {
        return String("Google Gemini Live");
    }
    if (_impl->config->provider() == "google") {
        return String("Google Gemini Live");
    }
    return _impl->config->provider();
}

uint8_t Assistant::level() const {
    return _impl != nullptr ? _impl->level.load() : 0;
}

bool Assistant::muted() const {
    return _impl != nullptr && _impl->muted.load();
}

void Assistant::toggleMute() {
    if (_impl != nullptr) {
        const bool next = !_impl->muted.load();
        _impl->muted.store(next);
        if (next) {
            // O WebSocket so pode ser tocado pela task do assistente.
            _impl->sendEndRequested.store(true);
            _impl->micAllowed.store(false);
            _impl->audio->setMicEnabled(false);
            _impl->setStatus("Microfone pausado");
        } else {
            _impl->setStatus("Ouvindo...");
        }
    }
}

void Assistant::wake() {
    if (_impl != nullptr) {
        _impl->wakeActive.store(true);
        _impl->lastWakeActivity.store(millis());
        _impl->wakeFlashUntil.store(millis() + 1500);
        Serial.println("[jarvis] wake manual");
    }
}

void Assistant::setVolume(uint8_t percent) {
    if (_impl != nullptr && _impl->audio != nullptr) {
        _impl->audio->setVolume(percent);
    }
}

void Assistant::resetTranscript() {
    if (_impl != nullptr) {
        _impl->resetTranscript();
    }
}
