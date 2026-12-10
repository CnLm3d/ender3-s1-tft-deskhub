import React, { useEffect, useState } from 'react';
import { Pressable, ScrollView, StyleSheet, Text, TextInput, View } from 'react-native';
import Slider from '@react-native-community/slider';
import { DeskHubClient } from '../api/client';
import { ThemeColors, sharedStyles } from '../theme';
import { DeviceState, LED_MODES, LedState } from '../types/deskhub';

interface Props {
  state: DeviceState | null;
  client: DeskHubClient | null;
  colors: ThemeColors;
  onRefresh: () => Promise<void>;
  onToast: (msg: string) => void;
}

const COLOR_PRESETS = [
  '#3893ff',
  '#2dd264',
  '#ffa400',
  '#e51f1f',
  '#c026d3',
  '#22d3ee',
  '#f2c448',
  '#ffffff',
];

export function LedScreen({ state, client, colors, onRefresh, onToast }: Props) {
  const [led, setLed] = useState<LedState>(
    state?.led ?? { en: true, pin: 22, cnt: 1, spd: 60, bri: 40, mode: 0, col: '#3893ff' },
  );

  useEffect(() => {
    if (state?.led) setLed(state.led);
  }, [
    state?.led?.en,
    state?.led?.pin,
    state?.led?.cnt,
    state?.led?.spd,
    state?.led?.bri,
    state?.led?.mode,
    state?.led?.col,
  ]);

  if (!state || !client) {
    return (
      <View style={styles.empty}>
        <Text style={{ color: colors.muted }}>Cihaz bağlantısı bekleniyor...</Text>
      </View>
    );
  }

  const save = async (nextLed = led) => {
    try {
      await client.saveLed(nextLed);
      onToast('LED ayarları kaydedildi');
      await onRefresh();
    } catch (e) {
      onToast(e instanceof Error ? e.message : 'LED kayıt hatası');
    }
  };

  return (
    <ScrollView contentContainerStyle={styles.container}>
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <View style={styles.spaceBetween}>
          <Text style={[sharedStyles.sectionTitle, { color: colors.text, marginBottom: 0 }]}>
            WLED / WS2812B Kontrol
          </Text>
          <Pressable
            style={[sharedStyles.chip, { backgroundColor: led.en ? colors.ok : colors.input, borderColor: colors.border }]}
            onPress={() => {
              const next = { ...led, en: !led.en };
              setLed(next);
              save(next);
            }}>
            <Text style={{ color: led.en ? '#fff' : colors.text, fontWeight: '700', fontSize: 12 }}>
              {led.en ? 'LED AÇIK' : 'LED KAPALI'}
            </Text>
          </Pressable>
        </View>

        <Text style={[sharedStyles.label, { color: colors.muted }]}>Parlaklık: %{led.bri}</Text>
        <Slider
          minimumValue={10}
          maximumValue={80}
          step={2}
          value={led.bri}
          minimumTrackTintColor={colors.accent}
          maximumTrackTintColor={colors.border}
          thumbTintColor={colors.accent}
          onValueChange={(v) => setLed({ ...led, bri: Math.round(v) })}
        />

        <Text style={[sharedStyles.label, { color: colors.muted }]}>Efekt Hızı: %{led.spd}</Text>
        <Slider
          minimumValue={10}
          maximumValue={100}
          step={5}
          value={led.spd}
          minimumTrackTintColor={colors.amber}
          maximumTrackTintColor={colors.border}
          thumbTintColor={colors.amber}
          onValueChange={(v) => setLed({ ...led, spd: Math.round(v) })}
        />

        <Text style={[sharedStyles.label, { color: colors.muted }]}>Renk Seçimi</Text>
        <View style={[sharedStyles.wrapRow, { marginBottom: 8 }]}>
          {COLOR_PRESETS.map((c) => (
            <Pressable
              key={c}
              style={[
                styles.swatch,
                {
                  backgroundColor: c,
                  borderColor: led.col.toLowerCase() === c.toLowerCase() ? '#fff' : colors.border,
                  borderWidth: led.col.toLowerCase() === c.toLowerCase() ? 3 : 1,
                },
              ]}
              onPress={() => setLed({ ...led, col: c })}
            />
          ))}
        </View>
        <TextInput
          style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
          value={led.col}
          onChangeText={(col) => setLed({ ...led, col })}
          placeholder="#3893ff"
          placeholderTextColor={colors.muted}
          autoCapitalize="none"
        />

        <View style={[sharedStyles.row, { marginTop: 8 }]}>
          <View style={{ flex: 2 }}>
            <Text style={[sharedStyles.label, { color: colors.muted }]}>GPIO Pini</Text>
            <View style={sharedStyles.row}>
              {[22, 27, 13].map((p) => (
                <Pressable
                  key={p}
                  style={[
                    sharedStyles.chip,
                    {
                      flex: 1,
                      alignItems: 'center',
                      backgroundColor: led.pin === p ? colors.accent : colors.input,
                      borderColor: led.pin === p ? colors.accent : colors.border,
                    },
                  ]}
                  onPress={() => setLed({ ...led, pin: p })}>
                  <Text style={{ color: led.pin === p ? '#fff' : colors.text, fontSize: 12, fontWeight: '700' }}>
                    IO{p}
                  </Text>
                </Pressable>
              ))}
            </View>
          </View>
          <View style={{ flex: 1 }}>
            <Text style={[sharedStyles.label, { color: colors.muted }]}>LED Sayısı</Text>
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
              value={String(led.cnt)}
              onChangeText={(t) => setLed({ ...led, cnt: Math.max(1, Math.min(60, parseInt(t || '1', 10) || 1)) })}
              keyboardType="numeric"
            />
          </View>
        </View>
      </View>

      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>Efektler (17 Mod)</Text>
        <View style={sharedStyles.wrapRow}>
          {LED_MODES.map((m) => {
            const active = led.mode === m.id;
            return (
              <Pressable
                key={m.id}
                style={[
                  sharedStyles.chip,
                  {
                    backgroundColor: active ? colors.accent : colors.input,
                    borderColor: active ? colors.accent : colors.border,
                  },
                ]}
                onPress={() => {
                  const next = { ...led, mode: m.id };
                  setLed(next);
                  save(next);
                }}>
                <Text style={{ color: active ? '#fff' : colors.text, fontSize: 12, fontWeight: '700' }}>
                  {m.label}
                </Text>
              </Pressable>
            );
          })}
        </View>
      </View>

      <View style={sharedStyles.row}>
        <Pressable
          style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.amber }]}
          onPress={async () => {
            try {
              await client.testLed();
              onToast('Gökkuşağı testi başladı');
            } catch (e) {
              onToast(e instanceof Error ? e.message : 'Test hatası');
            }
          }}>
          <Text style={sharedStyles.btnText}>Gökkuşağı Testi</Text>
        </Pressable>
        <Pressable style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.ok }]} onPress={() => save()}>
          <Text style={sharedStyles.btnText}>LED Ayarını Kaydet</Text>
        </Pressable>
      </View>
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  container: { padding: 14, paddingBottom: 90 },
  empty: { flex: 1, justifyContent: 'center', alignItems: 'center' },
  spaceBetween: { flexDirection: 'row', justifyContent: 'space-between', alignItems: 'center' },
  swatch: { width: 32, height: 32, borderRadius: 16 },
});
