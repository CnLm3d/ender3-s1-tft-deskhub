#include "ai_assistant.h"

#ifdef ESP_MUSE_PROTO

#include "audio_radio.h"
#include "config.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <MP3DecoderHelix.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <math.h>
#include <string.h>

namespace {

constexpr uint32_t AI_REC_RATE      = 16000;
constexpr uint32_t AI_MAX_REC_MS    = 10000;
constexpr uint32_t AI_MIN_REC_MS    = 350;
constexpr size_t   AI_MAX_FRAMES    = (AI_REC_RATE * AI_MAX_REC_MS) / 1000;
constexpr size_t   AI_HISTORY_TURNS = 3;

struct AiTurn {
    char q[192];
    char a[512];
};

SemaphoreHandle_t g_aiStateMux = nullptr;
SemaphoreHandle_t g_aiCfgMux   = nullptr;

AiState g_aiState{};
uint8_t g_cfgProvider = 0;
char g_cfgApiKey[200]{};
char g_cfgModel[48]{};
char g_cfgVoice[24]{};
char g_cfgSystem[160]{};
bool g_cfgTtsEnabled = true;

AiTurn g_history[AI_HISTORY_TURNS]{};
uint8_t g_historyCount = 0;

volatile bool g_cmdStartRec = false;
volatile bool g_recActive   = false;
volatile bool g_sendOnStop  = true;
volatile bool g_cancelReq   = false;
volatile uint8_t g_aiAudioLevel = 0;

void ensureMuxes() {
    if (!g_aiStateMux) g_aiStateMux = xSemaphoreCreateMutex();
    if (!g_aiCfgMux) g_aiCfgMux = xSemaphoreCreateMutex();
}

void setAiStatus(AiStatus st, const char* msg, const char* q = nullptr, const char* a = nullptr) {
    ensureMuxes();
    if (xSemaphoreTake(g_aiStateMux, pdMS_TO_TICKS(80))) {
        g_aiState.status = st;
        if (st != AiStatus::RECORDING && st != AiStatus::SPEAKING) {
            g_aiState.level = 0;
            g_aiAudioLevel = 0;
        }
        if (msg) strlcpy(g_aiState.statusMsg, msg, sizeof(g_aiState.statusMsg));
        if (q) strlcpy(g_aiState.question, q, sizeof(g_aiState.question));
        if (a) strlcpy(g_aiState.answer, a, sizeof(g_aiState.answer));
        g_aiState.updatedAtMs = millis();
        xSemaphoreGive(g_aiStateMux);
    }
}

void setAiLevel(uint8_t lv, uint32_t recMs) {
    g_aiAudioLevel = lv;
    if (xSemaphoreTake(g_aiStateMux, pdMS_TO_TICKS(20))) {
        g_aiState.level = lv;
        g_aiState.recMs = recMs;
        xSemaphoreGive(g_aiStateMux);
    }
}

void pushHistory(const char* q, const char* a) {
    if (!q || !q[0] || !a || !a[0]) return;
    if (g_historyCount < AI_HISTORY_TURNS) {
        strlcpy(g_history[g_historyCount].q, q, sizeof(g_history[g_historyCount].q));
        strlcpy(g_history[g_historyCount].a, a, sizeof(g_history[g_historyCount].a));
        ++g_historyCount;
    } else {
        for (size_t i = 0; i + 1 < AI_HISTORY_TURNS; ++i) {
            g_history[i] = g_history[i + 1];
        }
        strlcpy(g_history[AI_HISTORY_TURNS - 1].q, q, sizeof(g_history[AI_HISTORY_TURNS - 1].q));
        strlcpy(g_history[AI_HISTORY_TURNS - 1].a, a, sizeof(g_history[AI_HISTORY_TURNS - 1].a));
    }
}

int readByteWithTimeout(WiFiClientSecure& cli, uint32_t timeoutMs) {
    const uint32_t deadline = millis() + timeoutMs;
    while (millis() < deadline) {
        if (g_cancelReq) return -2;
        if (cli.available() > 0) {
            return cli.read();
        }
        if (!cli.connected()) {
            return (cli.available() > 0) ? cli.read() : -1;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    return -1;
}

bool readLineWithTimeout(WiFiClientSecure& cli, String& out, uint32_t timeoutMs) {
    out = "";
    const uint32_t deadline = millis() + timeoutMs;
    while (millis() < deadline) {
        if (g_cancelReq) return false;
        while (cli.available() > 0) {
            const int c = cli.read();
            if (c < 0) break;
            if (c == '\n') {
                if (out.endsWith("\r")) out.remove(out.length() - 1);
                return true;
            }
            if (out.length() < 512) {
                out += static_cast<char>(c);
            }
        }
        if (!cli.connected() && cli.available() == 0) {
            return out.length() > 0;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    return false;
}

class HttpStreamReader {
public:
    bool begin(WiFiClientSecure& cli, int& httpCodeOut, uint32_t timeoutMs = 25000) {
        m_cli = &cli;
        m_chunked = false;
        m_chunkRem = 0;
        m_chunkEof = false;
        m_contentLen = -1;
        m_totalRead = 0;
        httpCodeOut = 0;

        String statusLine;
        if (!readLineWithTimeout(cli, statusLine, timeoutMs)) return false;
        const int sp = statusLine.indexOf(' ');
        if (sp > 0) {
            httpCodeOut = statusLine.substring(sp + 1).toInt();
        }

        String line;
        while (readLineWithTimeout(cli, line, timeoutMs)) {
            if (line.length() == 0) break;
            String low = line;
            low.toLowerCase();
            if (low.startsWith("transfer-encoding:") && low.indexOf("chunked") >= 0) {
                m_chunked = true;
            } else if (low.startsWith("content-length:")) {
                m_contentLen = low.substring(15).toInt();
            }
        }
        return (httpCodeOut > 0);
    }

    // Returns >0 bytes read, 0 on clean EOF, -1 on timeout/cancel
    int read(uint8_t* dst, size_t maxLen, uint32_t timeoutMs = 20000) {
        if (!m_cli || !dst || maxLen == 0) return 0;
        if (g_cancelReq) return -1;

        if (m_chunked) {
            if (m_chunkEof) return 0;
            if (m_chunkRem == 0) {
                String szLine;
                do {
                    if (!readLineWithTimeout(*m_cli, szLine, timeoutMs)) return -1;
                    szLine.trim();
                } while (szLine.length() == 0);
                const int semi = szLine.indexOf(';');
                if (semi >= 0) szLine.remove(semi);
                m_chunkRem = static_cast<size_t>(strtoul(szLine.c_str(), nullptr, 16));
                if (m_chunkRem == 0) {
                    m_chunkEof = true;
                    return 0;
                }
            }
            const size_t want = min(maxLen, m_chunkRem);
            const uint32_t deadline = millis() + timeoutMs;
            while (m_cli->available() == 0) {
                if (g_cancelReq) return -1;
                if (!m_cli->connected()) return 0;
                if (millis() >= deadline) return -1;
                vTaskDelay(pdMS_TO_TICKS(2));
            }
            const int got = m_cli->read(dst, want);
            if (got > 0) {
                m_chunkRem -= static_cast<size_t>(got);
                if (m_chunkRem == 0) {
                    // Consume trailing CRLF after chunk data
                    readByteWithTimeout(*m_cli, 1000);
                    readByteWithTimeout(*m_cli, 1000);
                }
                return got;
            }
            return 0;
        }

        if (m_contentLen >= 0) {
            if (m_totalRead >= static_cast<size_t>(m_contentLen)) return 0;
            maxLen = min(maxLen, static_cast<size_t>(m_contentLen) - m_totalRead);
        }

        const uint32_t deadline = millis() + timeoutMs;
        while (m_cli->available() == 0) {
            if (g_cancelReq) return -1;
            if (!m_cli->connected()) return 0;
            if (millis() >= deadline) return -1;
            vTaskDelay(pdMS_TO_TICKS(2));
        }
        const int got = m_cli->read(dst, maxLen);
        if (got > 0) m_totalRead += static_cast<size_t>(got);
        return got;
    }

    String readAllString(size_t maxBytes = 24576) {
        String out;
        uint8_t buf[512];
        while (out.length() < maxBytes) {
            const int n = read(buf, min<size_t>(sizeof(buf), maxBytes - out.length()));
            if (n <= 0) break;
            out.concat(reinterpret_cast<const char*>(buf), static_cast<unsigned int>(n));
        }
        return out;
    }

private:
    WiFiClientSecure* m_cli = nullptr;
    bool m_chunked = false;
    size_t m_chunkRem = 0;
    bool m_chunkEof = false;
    long m_contentLen = -1;
    size_t m_totalRead = 0;
};

size_t writeAll(WiFiClientSecure& cli, const uint8_t* data, size_t len) {
    size_t sent = 0;
    while (sent < len && !g_cancelReq) {
        const size_t chunk = min<size_t>(1024U, len - sent);
        const size_t w = cli.write(data + sent, chunk);
        if (w == 0) {
            if (!cli.connected()) break;
            vTaskDelay(pdMS_TO_TICKS(2));
            continue;
        }
        sent += w;
    }
    return sent;
}

size_t base64EncodeChunk(const uint8_t* src, size_t len, char* dst) {
    static constexpr char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t o = 0;
    for (size_t i = 0; i < len; i += 3) {
        const uint32_t a = src[i];
        const uint32_t b = (i + 1 < len) ? src[i + 1] : 0;
        const uint32_t c = (i + 2 < len) ? src[i + 2] : 0;
        const uint32_t triple = (a << 16) | (b << 8) | c;
        dst[o++] = B64[(triple >> 18) & 0x3F];
        dst[o++] = B64[(triple >> 12) & 0x3F];
        dst[o++] = (i + 1 < len) ? B64[(triple >> 6) & 0x3F] : '=';
        dst[o++] = (i + 2 < len) ? B64[triple & 0x3F] : '=';
    }
    return o;
}

int8_t b64Val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

void writeWavHeader(uint8_t* hdr, uint32_t pcmBytes, uint32_t sampleRate) {
    const uint32_t riffSz = 36U + pcmBytes;
    const uint32_t byteRate = sampleRate * 2U;
    memcpy(hdr + 0, "RIFF", 4);
    memcpy(hdr + 4, &riffSz, 4);
    memcpy(hdr + 8, "WAVEfmt ", 8);
    const uint32_t fmtSz = 16;
    const uint16_t fmtCode = 1;
    const uint16_t chans = 1;
    const uint16_t blkAlign = 2;
    const uint16_t bps = 16;
    memcpy(hdr + 16, &fmtSz, 4);
    memcpy(hdr + 20, &fmtCode, 2);
    memcpy(hdr + 22, &chans, 2);
    memcpy(hdr + 24, &sampleRate, 4);
    memcpy(hdr + 28, &byteRate, 4);
    memcpy(hdr + 32, &blkAlign, 2);
    memcpy(hdr + 34, &bps, 2);
    memcpy(hdr + 36, "data", 4);
    memcpy(hdr + 40, &pcmBytes, 4);
}

// Record push-to-talk audio into a normalized 16-bit mono WAV buffer allocated in PSRAM
uint8_t* recordPttWav(size_t& wavBytesOut, uint32_t& durMsOut) {
    wavBytesOut = 0;
    durMsOut = 0;

    if (!audioAcquireI2S(2500)) {
        setAiStatus(AiStatus::ERROR, "Ses donanımı meşgul");
        return nullptr;
    }

    const size_t rawMaxBytes = AI_MAX_FRAMES * 2U * sizeof(int32_t);
    int32_t* rawBuf = static_cast<int32_t*>(ps_malloc(rawMaxBytes));
    if (!rawBuf) {
        audioReleaseI2S();
        setAiStatus(AiStatus::ERROR, "PSRAM bellek yetersiz");
        return nullptr;
    }

    if (!audioStartMicRx(AI_REC_RATE)) {
        free(rawBuf);
        audioReleaseI2S();
        setAiStatus(AiStatus::ERROR, "Mikrofon açılamadı");
        return nullptr;
    }

    // Discard 80 ms initial mic clock settle
    int32_t warm[256]{};
    for (int w = 0; w < 10; ++w) {
        audioReadMicBytes(reinterpret_cast<uint8_t*>(warm), sizeof(warm));
    }

    const uint32_t startMs = millis();
    size_t frames = 0;
    constexpr size_t CHUNK_FRAMES = 512; // 32 ms per chunk at 16 kHz
    while (g_recActive && !g_cancelReq && frames + CHUNK_FRAMES <= AI_MAX_FRAMES) {
        const size_t got = audioReadMicBytes(
            reinterpret_cast<uint8_t*>(rawBuf + frames * 2U),
            CHUNK_FRAMES * 2U * sizeof(int32_t));
        const size_t gotFrames = got / (2U * sizeof(int32_t));
        if (gotFrames == 0) break;

        int32_t blkPeak = 0;
        for (size_t i = 0; i < gotFrames; ++i) {
            const int32_t aL = abs(rawBuf[(frames + i) * 2U] >> 14);
            const int32_t aR = abs(rawBuf[(frames + i) * 2U + 1U] >> 14);
            const int32_t a = max(aL, aR);
            if (a > blkPeak) blkPeak = a;
        }
        float lv = (blkPeak > 80) ? powf(min(1.0f, static_cast<float>(blkPeak) / 14000.0f), 0.55f) * 100.0f : 0.0f;
        setAiLevel(static_cast<uint8_t>(constrain(static_cast<int>(lv + 0.5f), 0, 100)), millis() - startMs);
        frames += gotFrames;
    }

    audioStopMicRx();
    audioReleaseI2S();

    durMsOut = (frames * 1000UL) / AI_REC_RATE;
    if (g_cancelReq || !g_sendOnStop) {
        free(rawBuf);
        setAiStatus(AiStatus::IDLE, "İptal edildi");
        return nullptr;
    }
    if (durMsOut < AI_MIN_REC_MS || frames < 4000) {
        free(rawBuf);
        setAiStatus(AiStatus::ERROR, "Kayıt çok kısa — basılı tutup konuşun");
        return nullptr;
    }

    int64_t sumL = 0;
    int64_t sumR = 0;
    for (size_t i = 0; i < frames; ++i) {
        sumL += (rawBuf[i * 2U] >> 14);
        sumR += (rawBuf[i * 2U + 1U] >> 14);
    }
    const int32_t meanL = static_cast<int32_t>(sumL / static_cast<int64_t>(frames));
    const int32_t meanR = static_cast<int32_t>(sumR / static_cast<int64_t>(frames));

    int32_t peakL = 0;
    int32_t peakR = 0;
    for (size_t i = 0; i < frames; ++i) {
        const int32_t al = abs((rawBuf[i * 2U] >> 14) - meanL);
        const int32_t ar = abs((rawBuf[i * 2U + 1U] >> 14) - meanR);
        if (al > peakL) peakL = al;
        if (ar > peakR) peakR = ar;
    }

    const bool useLeft = (peakL >= peakR);
    const int32_t useMean = useLeft ? meanL : meanR;
    const int32_t usePeak = useLeft ? peakL : peakR;
    const size_t chOff = useLeft ? 0U : 1U;

    float gain = (usePeak > 80) ? (18000.0f / static_cast<float>(usePeak)) : 1.0f;
    if (gain > 18.0f) gain = 18.0f;
    if (gain < 0.5f) gain = 0.5f;

    const size_t pcmBytes = frames * sizeof(int16_t);
    const size_t totalWav = 44U + pcmBytes;
    uint8_t* wavBuf = static_cast<uint8_t*>(ps_malloc(totalWav));
    if (!wavBuf) {
        free(rawBuf);
        setAiStatus(AiStatus::ERROR, "PSRAM WAV bellek hatası");
        return nullptr;
    }

    writeWavHeader(wavBuf, static_cast<uint32_t>(pcmBytes), AI_REC_RATE);
    int16_t* pcmOut = reinterpret_cast<int16_t*>(wavBuf + 44U);
    for (size_t i = 0; i < frames; ++i) {
        const int32_t v = (rawBuf[i * 2U + chOff] >> 14) - useMean;
        int32_t scaled = static_cast<int32_t>(static_cast<float>(v) * gain);
        if (scaled > 32767) scaled = 32767;
        else if (scaled < -32768) scaled = -32768;
        pcmOut[i] = static_cast<int16_t>(scaled);
    }
    free(rawBuf);

    wavBytesOut = totalWav;
    return wavBuf;
}

bool g_ttsI2sReady = false;
void onTtsMp3Pcm(MP3FrameInfo& info, short* pcm, size_t len, void* ref) {
    (void)ref;
    if (g_cancelReq || !pcm || len == 0) return;
    const uint32_t rate = (info.samprate > 0) ? static_cast<uint32_t>(info.samprate) : 24000UL;
    if (!g_ttsI2sReady) {
        g_ttsI2sReady = audioStartTxStream(rate);
    }
    if (!g_ttsI2sReady) return;

    int32_t pk = 0;
    for (size_t i = 0; i < len; ++i) {
        const int32_t a = (pcm[i] < 0) ? -pcm[i] : pcm[i];
        if (a > pk) pk = a;
    }
    const uint8_t lv = static_cast<uint8_t>(constrain(static_cast<int>((pk * 100) / 20000), 0, 100));
    g_aiAudioLevel = lv;

    if (info.nChans == 1) {
        audioWriteTxMono16(pcm, len);
    } else {
        audioWriteTxStereo16(pcm, len);
    }
}

void formatHttpErr(int code, const char* body, char* out, size_t outSz) {
    if (code == 401 || code == 403) {
        snprintf(out, outSz, "HTTP %d: API anahtarı geçersiz/yetkisiz", code);
        return;
    }
    if (code == 429) {
        snprintf(out, outSz, "HTTP 429: Kota / hız sınırı aşıldı");
        return;
    }
    if (body && body[0]) {
        JsonDocument errDoc;
        if (!deserializeJson(errDoc, body)) {
            const char* em = errDoc["error"]["message"] | "";
            if (em[0]) {
                snprintf(out, outSz, "HTTP %d: %s", code, em);
                return;
            }
        }
    }
    snprintf(out, outSz, "HTTP hata %d", code);
}

// ---------------- OpenAI Provider ----------------

bool openAiWhisper(const char* apiKey, const uint8_t* wav, size_t wavLen, String& questionOut, char* errOut, size_t errSz) {
    WiFiClientSecure cli;
    cli.setInsecure();
    cli.setTimeout(25000);
    if (!cli.connect("api.openai.com", 443)) {
        strlcpy(errOut, "OpenAI bağlantısı başarısız", errSz);
        return false;
    }

    static constexpr char BOUNDARY[] = "----DeskHubAiBoundary7d9a";
    String head;
    head += "--" + String(BOUNDARY) + "\r\n";
    head += "Content-Disposition: form-data; name=\"model\"\r\n\r\nwhisper-1\r\n";
    head += "--" + String(BOUNDARY) + "\r\n";
    head += "Content-Disposition: form-data; name=\"language\"\r\n\r\ntr\r\n";
    head += "--" + String(BOUNDARY) + "\r\n";
    head += "Content-Disposition: form-data; name=\"file\"; filename=\"ask.wav\"\r\n";
    head += "Content-Type: audio/wav\r\n\r\n";

    String tail = "\r\n--" + String(BOUNDARY) + "--\r\n";
    const size_t totalLen = head.length() + wavLen + tail.length();

    cli.printf("POST /v1/audio/transcriptions HTTP/1.1\r\n");
    cli.printf("Host: api.openai.com\r\n");
    cli.printf("Authorization: Bearer %s\r\n", apiKey);
    cli.printf("Content-Type: multipart/form-data; boundary=%s\r\n", BOUNDARY);
    cli.printf("Content-Length: %u\r\n", static_cast<unsigned>(totalLen));
    cli.print("Connection: close\r\n\r\n");

    writeAll(cli, reinterpret_cast<const uint8_t*>(head.c_str()), head.length());
    writeAll(cli, wav, wavLen);
    writeAll(cli, reinterpret_cast<const uint8_t*>(tail.c_str()), tail.length());
    cli.flush();

    HttpStreamReader reader;
    int code = 0;
    if (!reader.begin(cli, code)) {
        cli.stop();
        strlcpy(errOut, "Whisper yanıt vermedi", errSz);
        return false;
    }
    String body = reader.readAllString(8192);
    cli.stop();

    if (code < 200 || code >= 300) {
        formatHttpErr(code, body.c_str(), errOut, errSz);
        return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, body)) {
        strlcpy(errOut, "Whisper JSON hatası", errSz);
        return false;
    }
    const char* txt = doc["text"] | "";
    questionOut = String(txt);
    questionOut.trim();
    if (questionOut.length() == 0) {
        strlcpy(errOut, "Ses anlaşılamadı, tekrar deneyin", errSz);
        return false;
    }
    return true;
}

bool openAiChat(const char* apiKey, const char* model, const char* sysPrompt,
                const String& question, String& answerOut, char* errOut, size_t errSz) {
    JsonDocument req;
    req["model"] = (model && model[0]) ? model : "gpt-4o-mini";
    req["max_tokens"] = 240;
    JsonArray msgs = req["messages"].to<JsonArray>();

    if (sysPrompt && sysPrompt[0]) {
        JsonObject m = msgs.add<JsonObject>();
        m["role"] = "system";
        m["content"] = sysPrompt;
    }
    for (uint8_t i = 0; i < g_historyCount; ++i) {
        JsonObject u = msgs.add<JsonObject>();
        u["role"] = "user";
        u["content"] = g_history[i].q;
        JsonObject a = msgs.add<JsonObject>();
        a["role"] = "assistant";
        a["content"] = g_history[i].a;
    }
    {
        JsonObject u = msgs.add<JsonObject>();
        u["role"] = "user";
        u["content"] = question;
    }

    String payload;
    serializeJson(req, payload);

    WiFiClientSecure cli;
    cli.setInsecure();
    cli.setTimeout(25000);
    if (!cli.connect("api.openai.com", 443)) {
        strlcpy(errOut, "OpenAI Chat bağlantısı başarısız", errSz);
        return false;
    }

    cli.print("POST /v1/chat/completions HTTP/1.1\r\n");
    cli.print("Host: api.openai.com\r\n");
    cli.printf("Authorization: Bearer %s\r\n", apiKey);
    cli.print("Content-Type: application/json\r\n");
    cli.printf("Content-Length: %u\r\n", static_cast<unsigned>(payload.length()));
    cli.print("Connection: close\r\n\r\n");
    writeAll(cli, reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length());
    cli.flush();

    HttpStreamReader reader;
    int code = 0;
    if (!reader.begin(cli, code)) {
        cli.stop();
        strlcpy(errOut, "OpenAI Chat yanıt vermedi", errSz);
        return false;
    }
    String body = reader.readAllString(16384);
    cli.stop();

    if (code < 200 || code >= 300) {
        formatHttpErr(code, body.c_str(), errOut, errSz);
        return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, body)) {
        strlcpy(errOut, "Chat JSON hatası", errSz);
        return false;
    }
    const char* ans = doc["choices"][0]["message"]["content"] | "";
    answerOut = String(ans);
    answerOut.trim();
    if (answerOut.length() == 0) {
        strlcpy(errOut, "Boş yanıt döndü", errSz);
        return false;
    }
    return true;
}

void openAiSpeak(const char* apiKey, const char* voice, const String& text) {
    JsonDocument req;
    req["model"] = "tts-1";
    req["input"] = text;
    req["voice"] = (voice && voice[0]) ? voice : "nova";
    req["response_format"] = "mp3";
    String payload;
    serializeJson(req, payload);

    WiFiClientSecure cli;
    cli.setInsecure();
    cli.setTimeout(25000);
    if (!cli.connect("api.openai.com", 443)) return;

    cli.print("POST /v1/audio/speech HTTP/1.1\r\n");
    cli.print("Host: api.openai.com\r\n");
    cli.printf("Authorization: Bearer %s\r\n", apiKey);
    cli.print("Content-Type: application/json\r\n");
    cli.printf("Content-Length: %u\r\n", static_cast<unsigned>(payload.length()));
    cli.print("Connection: close\r\n\r\n");
    writeAll(cli, reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length());
    cli.flush();

    HttpStreamReader reader;
    int code = 0;
    if (!reader.begin(cli, code) || code < 200 || code >= 300) {
        cli.stop();
        return;
    }

    if (!audioAcquireI2S(2500)) {
        cli.stop();
        return;
    }

    auto* mp3 = new libhelix::MP3DecoderHelix(onTtsMp3Pcm);
    if (mp3) {
        g_ttsI2sReady = false;
        mp3->begin();
        uint8_t buf[512];
        while (!g_cancelReq) {
            const int n = reader.read(buf, sizeof(buf), 15000);
            if (n <= 0) break;
            mp3->write(buf, static_cast<size_t>(n));
        }
        mp3->end();
        delete mp3;
    }
    audioStopTxStream();
    audioReleaseI2S();
    g_ttsI2sReady = false;
    cli.stop();
}

// ---------------- Google Gemini Provider ----------------

bool geminiAskAudio(const char* apiKey, const char* model, const char* sysPrompt,
                    const uint8_t* wav, size_t wavLen,
                    String& questionOut, String& answerOut, char* errOut, size_t errSz) {
    const char* useModel = (model && model[0]) ? model : "gemini-2.5-flash";

    String promptText;
    if (sysPrompt && sysPrompt[0]) {
        promptText += String(sysPrompt) + " ";
    }
    if (g_historyCount > 0) {
        promptText += "Önceki sohbet: ";
        for (uint8_t i = 0; i < g_historyCount; ++i) {
            promptText += "Soru: ";
            promptText += g_history[i].q;
            promptText += " | Cevap: ";
            promptText += g_history[i].a;
            promptText += " ; ";
        }
    }
    promptText += "Kullanıcının sesli sorusunu dinle ve YALNIZCA geçerli JSON döndür: {\"q\":\"kullanıcının sorusu\",\"a\":\"kısa net Türkçe cevap\"}";

    JsonDocument metaDoc;
    metaDoc["prompt"] = promptText;
    String escPrompt;
    serializeJson(metaDoc["prompt"], escPrompt); // Includes surrounding quotes

    String prefix = "{\"contents\":[{\"role\":\"user\",\"parts\":[{\"text\":";
    prefix += escPrompt;
    prefix += "},{\"inline_data\":{\"mime_type\":\"audio/wav\",\"data\":\"";

    static constexpr char SUFFIX[] = "\"}}]}],\"generationConfig\":{\"temperature\":0.6,\"maxOutputTokens\":350}}";
    const size_t b64Len = ((wavLen + 2U) / 3U) * 4U;
    const size_t totalLen = prefix.length() + b64Len + strlen(SUFFIX);

    WiFiClientSecure cli;
    cli.setInsecure();
    cli.setTimeout(30000);
    if (!cli.connect("generativelanguage.googleapis.com", 443)) {
        strlcpy(errOut, "Gemini bağlantısı başarısız", errSz);
        return false;
    }

    cli.printf("POST /v1beta/models/%s:generateContent?key=%s HTTP/1.1\r\n", useModel, apiKey);
    cli.print("Host: generativelanguage.googleapis.com\r\n");
    cli.print("Content-Type: application/json\r\n");
    cli.printf("Content-Length: %u\r\n", static_cast<unsigned>(totalLen));
    cli.print("Connection: close\r\n\r\n");

    writeAll(cli, reinterpret_cast<const uint8_t*>(prefix.c_str()), prefix.length());

    // Stream base64 WAV in multiples of 3 bytes (768 bytes raw -> 1024 bytes b64)
    char b64Buf[1028];
    size_t pos = 0;
    while (pos < wavLen && !g_cancelReq) {
        const size_t chunk = min<size_t>(768U, wavLen - pos);
        const size_t enc = base64EncodeChunk(wav + pos, chunk, b64Buf);
        writeAll(cli, reinterpret_cast<const uint8_t*>(b64Buf), enc);
        pos += chunk;
    }
    writeAll(cli, reinterpret_cast<const uint8_t*>(SUFFIX), strlen(SUFFIX));
    cli.flush();

    HttpStreamReader reader;
    int code = 0;
    if (!reader.begin(cli, code, 30000)) {
        cli.stop();
        strlcpy(errOut, "Gemini yanıt vermedi", errSz);
        return false;
    }
    String body = reader.readAllString(16384);
    cli.stop();

    if (code < 200 || code >= 300) {
        formatHttpErr(code, body.c_str(), errOut, errSz);
        return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, body)) {
        strlcpy(errOut, "Gemini JSON hatası", errSz);
        return false;
    }
    const char* rawTxt = doc["candidates"][0]["content"]["parts"][0]["text"] | "";
    String txt(rawTxt);
    txt.trim();
    if (txt.startsWith("```")) {
        const int nl = txt.indexOf('\n');
        if (nl >= 0) txt.remove(0, nl + 1);
        const int endFence = txt.lastIndexOf("```");
        if (endFence >= 0) txt.remove(endFence);
        txt.trim();
    }

    JsonDocument qaDoc;
    if (!deserializeJson(qaDoc, txt)) {
        const char* q = qaDoc["q"] | "";
        const char* a = qaDoc["a"] | "";
        questionOut = String(q);
        answerOut = String(a);
    } else {
        questionOut = "Sesli Soru";
        answerOut = txt;
    }
    questionOut.trim();
    answerOut.trim();
    if (questionOut.length() == 0) questionOut = "Sesli Soru";
    if (answerOut.length() == 0) {
        strlcpy(errOut, "Gemini boş yanıt döndü", errSz);
        return false;
    }
    return true;
}

void geminiSpeak(const char* apiKey, const char* voice, const String& text) {
    JsonDocument req;
    JsonArray contents = req["contents"].to<JsonArray>();
    JsonObject c0 = contents.add<JsonObject>();
    c0["role"] = "user";
    JsonArray parts = c0["parts"].to<JsonArray>();
    JsonObject p0 = parts.add<JsonObject>();
    p0["text"] = text;
    JsonObject gc = req["generationConfig"].to<JsonObject>();
    JsonArray mods = gc["responseModalities"].to<JsonArray>();
    mods.add("AUDIO");
    JsonObject pvo = gc["speechConfig"]["voiceConfig"]["prebuiltVoiceConfig"].to<JsonObject>();
    pvo["voiceName"] = (voice && voice[0]) ? voice : "Kore";

    String payload;
    serializeJson(req, payload);

    WiFiClientSecure cli;
    cli.setInsecure();
    cli.setTimeout(30000);
    if (!cli.connect("generativelanguage.googleapis.com", 443)) return;

    cli.printf("POST /v1beta/models/gemini-2.5-flash-preview-tts:generateContent?key=%s HTTP/1.1\r\n", apiKey);
    cli.print("Host: generativelanguage.googleapis.com\r\n");
    cli.print("Content-Type: application/json\r\n");
    cli.printf("Content-Length: %u\r\n", static_cast<unsigned>(payload.length()));
    cli.print("Connection: close\r\n\r\n");
    writeAll(cli, reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length());
    cli.flush();

    HttpStreamReader reader;
    int code = 0;
    if (!reader.begin(cli, code, 30000) || code < 200 || code >= 300) {
        cli.stop();
        return;
    }

    if (!audioAcquireI2S(2500)) {
        cli.stop();
        return;
    }
    if (!audioStartTxStream(24000)) {
        audioReleaseI2S();
        cli.stop();
        return;
    }

    // Stream-scan JSON for "data":"<base64>" and decode L16 24kHz mono PCM on the fly
    enum ParseStage { FIND_KEY, FIND_COLON, FIND_QUOTE, IN_B64, DONE };
    ParseStage st = FIND_KEY;
    const char KEY[] = "\"data\"";
    uint8_t keyIdx = 0;

    char b4[4];
    uint8_t b4Len = 0;
    uint8_t pcmByteLo = 0;
    bool haveLoByte = false;
    int16_t pcmChunk[128];
    size_t pcmCount = 0;
    int32_t pk = 0;

    auto flushPcm = [&]() {
        if (pcmCount > 0) {
            const uint8_t lv = static_cast<uint8_t>(constrain(static_cast<int>((pk * 100) / 20000), 0, 100));
            g_aiAudioLevel = lv;
            pk = 0;
            audioWriteTxMono16(pcmChunk, pcmCount);
            pcmCount = 0;
        }
    };

    auto pushDecodedByte = [&](uint8_t b) {
        if (!haveLoByte) {
            pcmByteLo = b;
            haveLoByte = true;
        } else {
            const int16_t s = static_cast<int16_t>(static_cast<uint16_t>(pcmByteLo) | (static_cast<uint16_t>(b) << 8));
            haveLoByte = false;
            const int32_t a = (s < 0) ? -s : s;
            if (a > pk) pk = a;
            pcmChunk[pcmCount++] = s;
            if (pcmCount >= 128) flushPcm();
        }
    };

    uint8_t rx[512];
    while (st != DONE && !g_cancelReq) {
        const int n = reader.read(rx, sizeof(rx), 20000);
        if (n <= 0) break;
        for (int i = 0; i < n && st != DONE; ++i) {
            const char c = static_cast<char>(rx[i]);
            if (st == FIND_KEY) {
                if (c == KEY[keyIdx]) {
                    ++keyIdx;
                    if (keyIdx == 6) {
                        st = FIND_COLON;
                        keyIdx = 0;
                    }
                } else {
                    keyIdx = (c == KEY[0]) ? 1 : 0;
                }
            } else if (st == FIND_COLON) {
                if (c == ':') st = FIND_QUOTE;
                else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') st = FIND_KEY;
            } else if (st == FIND_QUOTE) {
                if (c == '"') st = IN_B64;
                else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') st = FIND_KEY;
            } else if (st == IN_B64) {
                if (c == '"') {
                    st = DONE;
                    break;
                }
                if (c == '=') {
                    b4[b4Len++] = c;
                } else {
                    const int8_t v = b64Val(c);
                    if (v >= 0) {
                        b4[b4Len++] = c;
                    }
                }
                if (b4Len == 4) {
                    const int8_t v0 = b64Val(b4[0]);
                    const int8_t v1 = b64Val(b4[1]);
                    const int8_t v2 = (b4[2] == '=') ? 0 : b64Val(b4[2]);
                    const int8_t v3 = (b4[3] == '=') ? 0 : b64Val(b4[3]);
                    if (v0 >= 0 && v1 >= 0) {
                        pushDecodedByte(static_cast<uint8_t>((v0 << 2) | (v1 >> 4)));
                        if (b4[2] != '=' && v2 >= 0) {
                            pushDecodedByte(static_cast<uint8_t>(((v1 & 0x0F) << 4) | (v2 >> 2)));
                            if (b4[3] != '=' && v3 >= 0) {
                                pushDecodedByte(static_cast<uint8_t>(((v2 & 0x03) << 6) | v3));
                            }
                        }
                    }
                    b4Len = 0;
                }
            }
        }
    }

    flushPcm();
    audioStopTxStream();
    audioReleaseI2S();
    cli.stop();
}

void runAiConversation() {
    uint8_t prov = 0;
    char apiKey[200]{};
    char model[48]{};
    char voice[24]{};
    char sysPrompt[160]{};
    bool ttsEn = true;

    if (xSemaphoreTake(g_aiCfgMux, pdMS_TO_TICKS(50))) {
        prov = g_cfgProvider;
        strlcpy(apiKey, g_cfgApiKey, sizeof(apiKey));
        strlcpy(model, g_cfgModel, sizeof(model));
        strlcpy(voice, g_cfgVoice, sizeof(voice));
        strlcpy(sysPrompt, g_cfgSystem, sizeof(sysPrompt));
        ttsEn = g_cfgTtsEnabled;
        xSemaphoreGive(g_aiCfgMux);
    }

    if (apiKey[0] == '\0') {
        setAiStatus(AiStatus::ERROR, "Web UI'dan API Anahtarı girin");
        return;
    }
    if (WiFi.status() != WL_CONNECTED) {
        setAiStatus(AiStatus::ERROR, "Wi-Fi bağlı değil");
        return;
    }

    size_t wavLen = 0;
    uint32_t durMs = 0;
    setAiStatus(AiStatus::RECORDING, "Dinleniyor... (konuşun)");
    uint8_t* wav = recordPttWav(wavLen, durMs);
    if (!wav) return;

    char errMsg[96]{};
    String question;
    String answer;
    bool ok = false;

    if (prov == 0) {
        setAiStatus(AiStatus::THINKING, "Ses yazıya çevriliyor...");
        if (openAiWhisper(apiKey, wav, wavLen, question, errMsg, sizeof(errMsg))) {
            setAiStatus(AiStatus::THINKING, "Yanıt hazırlanıyor...", question.c_str(), nullptr);
            ok = openAiChat(apiKey, model, sysPrompt, question, answer, errMsg, sizeof(errMsg));
        }
    } else {
        setAiStatus(AiStatus::THINKING, "Gemini dinliyor & düşünüyor...");
        ok = geminiAskAudio(apiKey, model, sysPrompt, wav, wavLen, question, answer, errMsg, sizeof(errMsg));
    }
    free(wav);

    if (!ok) {
        setAiStatus(AiStatus::ERROR, errMsg[0] ? errMsg : "API hatası");
        return;
    }

    pushHistory(question.c_str(), answer.c_str());

    if (ttsEn && !g_cancelReq) {
        setAiStatus(AiStatus::SPEAKING, "Sesli yanıtlanıyor...", question.c_str(), answer.c_str());
        if (prov == 0) {
            openAiSpeak(apiKey, voice, answer);
        } else {
            geminiSpeak(apiKey, voice, answer);
        }
    }

    setAiStatus(AiStatus::IDLE, "Hazır • Basılı Tut & Konuş", question.c_str(), answer.c_str());
}

void aiTask(void* param) {
    (void)param;
    for (;;) {
        if (g_cmdStartRec) {
            g_cmdStartRec = false;
            g_cancelReq = false;
            runAiConversation();
            g_recActive = false;
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}

} // namespace

void aiInit(const DeviceConfig& cfg) {
    ensureMuxes();
    aiUpdateConfig(cfg);
    setAiStatus(AiStatus::IDLE, cfg.aiApiKey[0] ? "Hazır • Basılı Tut & Konuş" : "Web UI'dan API Key girin", "", "");
}

void aiUpdateConfig(const DeviceConfig& cfg) {
    ensureMuxes();
    if (xSemaphoreTake(g_aiCfgMux, pdMS_TO_TICKS(50))) {
        g_cfgProvider = cfg.aiProvider % 2;
        strlcpy(g_cfgApiKey, cfg.aiApiKey, sizeof(g_cfgApiKey));
        strlcpy(g_cfgModel, cfg.aiModel, sizeof(g_cfgModel));
        strlcpy(g_cfgVoice, cfg.aiVoice, sizeof(g_cfgVoice));
        strlcpy(g_cfgSystem, cfg.aiSystem, sizeof(g_cfgSystem));
        g_cfgTtsEnabled = cfg.aiTtsEnabled;
        xSemaphoreGive(g_aiCfgMux);
    }
    if (xSemaphoreTake(g_aiStateMux, pdMS_TO_TICKS(50))) {
        g_aiState.hasApiKey = (cfg.aiApiKey[0] != '\0');
        g_aiState.provider = cfg.aiProvider % 2;
        if (g_aiState.status == AiStatus::IDLE) {
            strlcpy(g_aiState.statusMsg,
                    g_aiState.hasApiKey ? "Hazır • Basılı Tut & Konuş" : "Web UI'dan API Key girin",
                    sizeof(g_aiState.statusMsg));
        }
        g_aiState.updatedAtMs = millis();
        xSemaphoreGive(g_aiStateMux);
    }
}

void aiStartTask() {
    xTaskCreatePinnedToCore(aiTask, "aiTask", 12288, nullptr, 2, nullptr, 0);
}

void aiStartRecording() {
    if (g_recActive || aiGetStatus() == AiStatus::THINKING || aiGetStatus() == AiStatus::SPEAKING) {
        return;
    }
    g_cancelReq = false;
    g_sendOnStop = true;
    g_recActive = true;
    g_cmdStartRec = true;
}

void aiStopRecording(bool sendToApi) {
    g_sendOnStop = sendToApi;
    g_recActive = false;
}

void aiCancel() {
    g_cancelReq = true;
    g_sendOnStop = false;
    g_recActive = false;
    g_cmdStartRec = false;
}

bool aiCopyState(AiState& out) {
    ensureMuxes();
    if (xSemaphoreTake(g_aiStateMux, pdMS_TO_TICKS(30))) {
        out = g_aiState;
        xSemaphoreGive(g_aiStateMux);
        return true;
    }
    return false;
}

AiStatus aiGetStatus() {
    return g_aiState.status;
}

uint8_t aiGetAudioLevel() {
    return g_aiAudioLevel;
}

#else

void aiInit(const DeviceConfig&) {}
void aiUpdateConfig(const DeviceConfig&) {}
void aiStartTask() {}
void aiStartRecording() {}
void aiStopRecording(bool) {}
void aiCancel() {}
bool aiCopyState(AiState& out) {
    memset(&out, 0, sizeof(out));
    return false;
}
AiStatus aiGetStatus() { return AiStatus::IDLE; }
uint8_t aiGetAudioLevel() { return 0; }

#endif
