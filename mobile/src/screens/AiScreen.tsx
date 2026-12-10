import React, { useEffect, useState } from 'react';
import { Pressable, ScrollView, StyleSheet, Text, TextInput, View } from 'react-native';
import { DeskHubClient } from '../api/client';
import { ThemeColors, sharedStyles } from '../theme';
import { AI_STATUS_LABELS, DeviceState } from '../types/deskhub';

interface VoiceControls {
  recording: boolean;
  sending: boolean;
  elapsedMs: number;
  startRecording: () => Promise<void>;
  stopAndSend: () => Promise<void>;
}

interface Props {
  state: DeviceState | null;
  client: DeskHubClient | null;
  colors: ThemeColors;
  voice: VoiceControls;
  onRefresh: () => Promise<void>;
  onToast: (msg: string) => void;
}

const QUICK_COMMANDS = [
  'Günlük brifing oku',
  'Radyoyu aç',
  'Radyoyu kapat',
  'Piyasa sayfasını aç',
  'Hava durumunu aç',
  'Ekran ışığını %40 yap',
  'LED’i kırmızı yap',
  'Gece modunu aç',
];

export function AiScreen({ state, client, colors, voice, onRefresh, onToast }: Props) {
  const [textCmd, setTextCmd] = useState('');
  const [showCfg, setShowCfg] = useState(false);
  const [prov, setProv] = useState(state?.aiProv ?? 1);
  const [tts, setTts] = useState(state?.aiTts ?? true);
  const [apiKey, setApiKey] = useState('');
  const [model, setModel] = useState(state?.aiMod ?? '');
  const [aiVoice, setAiVoice] = useState(state?.aiVoi ?? '');
  const [sysPrompt, setSysPrompt] = useState(state?.aiSys ?? '');

  useEffect(() => {
    if (!state) return;
    setProv(state.aiProv ?? 1);
    setTts(state.aiTts ?? true);
    setModel(state.aiMod ?? '');
    setAiVoice(state.aiVoi ?? '');
    setSysPrompt(state.aiSys ?? '');
  }, [state?.aiProv, state?.aiTts, state?.aiMod, state?.aiVoi, state?.aiSys]);

  if (!state || !client) {
    return (
      <View style={styles.empty}>
        <Text style={{ color: colors.muted }}>Cihaz bağlantısı bekleniyor...</Text>
      </View>
    );
  }

  const aiSt = state.aiSt ?? 0;
  const stMeta = AI_STATUS_LABELS[aiSt] || AI_STATUS_LABELS[0];
  const toneColor =
    stMeta.tone === 'err'
      ? colors.err
      : stMeta.tone === 'amb'
        ? colors.amber
        : stMeta.tone === 'cyan'
          ? colors.cyan
          : colors.muted;

  const sendText = async (cmd: string) => {
    const trimmed = cmd.trim();
    if (!trimmed) return;
    try {
      await client.askAiText(trimmed);
      setTextCmd('');
      onToast('AI’ya gönderildi');
      setTimeout(() => {
        onRefresh().catch(() => {});
      }, 600);
    } catch (e) {
      onToast(e instanceof Error ? e.message : 'Gönderilemedi');
    }
  };

  return (
    <ScrollView contentContainerStyle={styles.container}>
      {/* Büyük Bas-Konuş Alanı */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: voice.recording ? colors.err : colors.border, alignItems: 'center' }]}>
        <Text style={{ color: colors.text, fontSize: 16, fontWeight: '800' }}>Sesli Komut (Bas-Konuş)</Text>
        <Text style={{ color: toneColor, fontSize: 12, fontWeight: '700', marginTop: 4 }}>
          {voice.recording
            ? `Kaydediliyor (${(voice.elapsedMs / 1000).toFixed(1)} sn)`
            : voice.sending
              ? 'ESP32’ye yükleniyor...'
              : state.aiMsg || stMeta.text}
        </Text>

        <Pressable
          onPressIn={voice.startRecording}
          onPressOut={voice.stopAndSend}
          style={[
            styles.pttCircle,
            {
              backgroundColor: voice.recording ? colors.err : voice.sending ? colors.amber : colors.accent,
              borderColor: voice.recording ? '#ffb4b4' : colors.cyan,
            },
          ]}>
          <Text style={styles.pttLabel}>
            {voice.recording ? 'BIRAK\n& GÖNDER' : voice.sending ? 'YÜKLENİYOR' : 'BASILI TUT\nKONUŞ'}
          </Text>
        </Pressable>

        <Text style={{ color: colors.muted, fontSize: 11, textAlign: 'center' }}>
          Ses telefonundan ESP32’ye gider; API anahtarı cihazda kalır, yanıt hoparlörden okunur.
        </Text>
      </View>

      {/* Son Soru & Cevap */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <Text style={{ color: colors.accent, fontSize: 11, fontWeight: '700' }}>SON SORU</Text>
        <Text style={{ color: colors.text, fontSize: 14, marginTop: 3, marginBottom: 10 }}>
          {state.aiQ || '--'}
        </Text>
        <Text style={{ color: colors.ok, fontSize: 11, fontWeight: '700' }}>ASİSTAN CEVABI</Text>
        <Text style={{ color: colors.text, fontSize: 14, lineHeight: 20, marginTop: 3 }}>
          {state.aiA || 'Henüz soru sorulmadı.'}
        </Text>
      </View>

      {/* Yazılı Komut + Hazır Kısayollar */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>Yazılı Komut / Soru</Text>
        <View style={sharedStyles.row}>
          <TextInput
            style={[sharedStyles.input, { flex: 1, backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
            value={textCmd}
            onChangeText={setTextCmd}
            placeholder="ör. 2. kanalı aç / Hava kaç derece?"
            placeholderTextColor={colors.muted}
            onSubmitEditing={() => sendText(textCmd)}
          />
          <Pressable
            style={[sharedStyles.btn, { backgroundColor: colors.accent }]}
            onPress={() => sendText(textCmd)}>
            <Text style={sharedStyles.btnText}>Gönder</Text>
          </Pressable>
        </View>
        <View style={[sharedStyles.wrapRow, { marginTop: 10 }]}>
          {QUICK_COMMANDS.map((q) => (
            <Pressable
              key={q}
              style={[sharedStyles.chip, { backgroundColor: colors.input, borderColor: colors.border }]}
              onPress={() => sendText(q)}>
              <Text style={{ color: colors.text, fontSize: 12 }}>{q}</Text>
            </Pressable>
          ))}
        </View>
      </View>

      {/* AI Sağlayıcı & Mikrofon Ayarları */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <Pressable style={styles.spaceBetween} onPress={() => setShowCfg(!showCfg)}>
          <Text style={[sharedStyles.sectionTitle, { color: colors.text, marginBottom: 0 }]}>
            AI Ayarları ({state.aiKeySet ? `Anahtar: ${state.aiKeyMask}` : 'Anahtar Yok'})
          </Text>
          <Text style={{ color: colors.accent, fontSize: 12, fontWeight: '700' }}>
            {showCfg ? 'Gizle' : 'Düzenle'}
          </Text>
        </Pressable>

        {showCfg && (
          <View style={{ marginTop: 10 }}>
            <Text style={[sharedStyles.label, { color: colors.muted }]}>Sağlayıcı</Text>
            <View style={sharedStyles.row}>
              {[
                { id: 0, label: 'OpenAI' },
                { id: 1, label: 'Google Gemini' },
              ].map((it) => (
                <Pressable
                  key={it.id}
                  style={[
                    sharedStyles.chip,
                    {
                      flex: 1,
                      alignItems: 'center',
                      backgroundColor: prov === it.id ? colors.accent : colors.input,
                      borderColor: prov === it.id ? colors.accent : colors.border,
                    },
                  ]}
                  onPress={() => setProv(it.id)}>
                  <Text style={{ color: prov === it.id ? '#fff' : colors.text, fontWeight: '700' }}>{it.label}</Text>
                </Pressable>
              ))}
            </View>

            <Text style={[sharedStyles.label, { color: colors.muted }]}>Yeni API Anahtarı (boş=koru)</Text>
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
              value={apiKey}
              onChangeText={setApiKey}
              secureTextEntry
              placeholder="sk-... veya AIza..."
              placeholderTextColor={colors.muted}
              autoCapitalize="none"
            />

            <View style={[sharedStyles.row, { marginTop: 4 }]}>
              <View style={{ flex: 1 }}>
                <Text style={[sharedStyles.label, { color: colors.muted }]}>Model</Text>
                <TextInput
                  style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
                  value={model}
                  onChangeText={setModel}
                  placeholder="Otomatik"
                  placeholderTextColor={colors.muted}
                />
              </View>
              <View style={{ flex: 1 }}>
                <Text style={[sharedStyles.label, { color: colors.muted }]}>Ses (Voice)</Text>
                <TextInput
                  style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
                  value={aiVoice}
                  onChangeText={setAiVoice}
                  placeholder="Kore / nova"
                  placeholderTextColor={colors.muted}
                />
              </View>
            </View>

            <Text style={[sharedStyles.label, { color: colors.muted }]}>Sistem Talimatı</Text>
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
              value={sysPrompt}
              onChangeText={setSysPrompt}
              maxLength={158}
            />

            <Pressable
              style={[sharedStyles.btn, { marginTop: 10, backgroundColor: tts ? colors.ok : colors.input, borderWidth: 1, borderColor: colors.border }]}
              onPress={() => setTts(!tts)}>
              <Text style={{ color: tts ? '#fff' : colors.text, fontWeight: '700' }}>
                Sesli Yanıt (TTS): {tts ? 'AÇIK' : 'KAPALI'}
              </Text>
            </Pressable>

            <View style={[sharedStyles.row, { marginTop: 10 }]}>
              <Pressable
                style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.ok }]}
                onPress={async () => {
                  try {
                    await client.saveAi({
                      prov,
                      tts,
                      key: apiKey.trim() || undefined,
                      mod: model.trim(),
                      voi: aiVoice.trim(),
                      sys: sysPrompt.trim(),
                    });
                    setApiKey('');
                    onToast('AI ayarları kaydedildi');
                    await onRefresh();
                  } catch (e) {
                    onToast(e instanceof Error ? e.message : 'Kayıt hatası');
                  }
                }}>
                <Text style={sharedStyles.btnText}>Kaydet</Text>
              </Pressable>
              <Pressable
                style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.amber }]}
                onPress={async () => {
                  onToast('2.5 sn mikrofona konuşun...');
                  try {
                    const res = await client.runMicTest();
                    onToast(res.ok ? `Mikrofon OK (L:${res.peakL})` : 'Mikrofon testi başarısız');
                  } catch {
                    onToast('Mikrofon testi hatası');
                  }
                }}>
                <Text style={sharedStyles.btnText}>Mic Test</Text>
              </Pressable>
            </View>
          </View>
        )}
      </View>
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  container: { padding: 14, paddingBottom: 90 },
  empty: { flex: 1, justifyContent: 'center', alignItems: 'center' },
  spaceBetween: { flexDirection: 'row', justifyContent: 'space-between', alignItems: 'center' },
  pttCircle: {
    width: 148,
    height: 148,
    borderRadius: 74,
    borderWidth: 4,
    justifyContent: 'center',
    alignItems: 'center',
    marginVertical: 14,
  },
  pttLabel: {
    color: '#ffffff',
    fontSize: 15,
    fontWeight: '800',
    textAlign: 'center',
  },
});
