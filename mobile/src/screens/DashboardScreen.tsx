import React, { useEffect, useState } from 'react';
import {
  Modal,
  Pressable,
  ScrollView,
  StyleSheet,
  Text,
  TextInput,
  View,
} from 'react-native';
import Slider from '@react-native-community/slider';
import { DeskHubClient } from '../api/client';
import { ThemeColors, sharedStyles } from '../theme';
import { CLOCK_THEMES, DeviceState, PAGE_ITEMS } from '../types/deskhub';

interface Props {
  state: DeviceState | null;
  client: DeskHubClient | null;
  connectedUrl: string;
  connError: string | null;
  colors: ThemeColors;
  onRefresh: () => Promise<void>;
  onChangeHost: (host: string) => Promise<void>;
  onToast: (msg: string) => void;
}

export function DashboardScreen({
  state,
  client,
  connectedUrl,
  connError,
  colors,
  onRefresh,
  onChangeHost,
  onToast,
}: Props) {
  const [hostModal, setHostModal] = useState(false);
  const [hostInput, setHostInput] = useState(connectedUrl.replace(/^https?:\/\//, ''));
  const [briVal, setBriVal] = useState(state?.scrBri ?? 100);
  const [volVal, setVolVal] = useState(state?.radio?.vol ?? 70);

  useEffect(() => {
    if (state?.scrBri !== undefined) setBriVal(state.scrBri);
  }, [state?.scrBri]);

  useEffect(() => {
    if (state?.radio?.vol !== undefined) setVolVal(state.radio.vol);
  }, [state?.radio?.vol]);

  const runCmd = async (fn: () => Promise<unknown>, okMsg?: string) => {
    if (!client) return;
    try {
      await fn();
      if (okMsg) onToast(okMsg);
      await onRefresh();
    } catch (e) {
      onToast(e instanceof Error ? e.message : 'İşlem başarısız');
    }
  };

  const ringingIdx = state?.ringing ?? -1;
  const ringingAlarm = ringingIdx >= 0 && state?.alarms[ringingIdx] ? state.alarms[ringingIdx] : null;

  return (
    <ScrollView contentContainerStyle={styles.container}>
      {/* Bağlantı Kartı */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: connError ? colors.err : colors.border }]}>
        <View style={styles.spaceBetween}>
          <View>
            <Text style={[styles.title, { color: colors.accent }]}>ESP32 DeskHub</Text>
            <Text style={{ color: colors.muted, fontSize: 12 }}>
              {state ? `${state.ssid} • ${state.ip} (${state.rssi} dBm)` : connError || 'Bağlanıyor...'}
            </Text>
          </View>
          <Pressable
            style={[sharedStyles.chip, { borderColor: colors.accent }]}
            onPress={() => {
              setHostInput(connectedUrl.replace(/^https?:\/\//, ''));
              setHostModal(true);
            }}>
            <Text style={{ color: colors.accent, fontSize: 12, fontWeight: '700' }}>IP Ayarla</Text>
          </Pressable>
        </View>
        {state && (
          <View style={[sharedStyles.wrapRow, { marginTop: 10 }]}>
            <View style={[styles.pill, { backgroundColor: colors.input, borderColor: colors.border }]}>
              <Text style={{ color: colors.text, fontSize: 11 }}>
                {state.batEn ? (state.batOk ? `Pil %${state.batPct} (${state.batV.toFixed(2)}V)` : 'USB Güç') : 'Pil Kapalı'}
              </Text>
            </View>
            <View style={[styles.pill, { backgroundColor: colors.input, borderColor: colors.border }]}>
              <Text style={{ color: colors.text, fontSize: 11 }}>RAM {Math.round(state.heap / 1024)} KB</Text>
            </View>
            <View style={[styles.pill, { backgroundColor: colors.input, borderColor: colors.border }]}>
              <Text style={{ color: colors.text, fontSize: 11 }}>{state.city}</Text>
            </View>
          </View>
        )}
      </View>

      {/* Çalan Alarm Uyarısı */}
      {ringingAlarm && (
        <View style={[sharedStyles.card, { backgroundColor: '#2a0f14', borderColor: colors.err }]}>
          <Text style={{ color: colors.err, fontSize: 16, fontWeight: '800', marginBottom: 4 }}>
            ALARM ÇALIYOR! ({String(ringingAlarm.h).padStart(2, '0')}:{String(ringingAlarm.m).padStart(2, '0')})
          </Text>
          <Text style={{ color: '#f5f7fa', fontSize: 13, marginBottom: 10 }}>{ringingAlarm.l}</Text>
          <View style={sharedStyles.row}>
            <Pressable
              style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.err }]}
              onPress={() => runCmd(() => client!.stopAlarm(), 'Alarm durduruldu')}>
              <Text style={sharedStyles.btnText}>DURDUR</Text>
            </Pressable>
            <Pressable
              style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.amber }]}
              onPress={() => runCmd(() => client!.snoozeAlarm(), '5 dk ertelendi')}>
              <Text style={sharedStyles.btnText}>5 DK ERTELE</Text>
            </Pressable>
          </View>
        </View>
      )}

      {state && (
        <>
          {/* Hızlı Kontroller: Işık & Ses */}
          <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
            <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>Hızlı Ayarlar</Text>

            <Text style={[sharedStyles.label, { color: colors.muted }]}>
              Ekran Parlaklığı (TJC): %{briVal}
            </Text>
            <Slider
              minimumValue={10}
              maximumValue={100}
              step={5}
              value={briVal}
              minimumTrackTintColor={colors.accent}
              maximumTrackTintColor={colors.border}
              thumbTintColor={colors.accent}
              onValueChange={setBriVal}
              onSlidingComplete={(v) => runCmd(() => client!.setBrightness(v), `Ekran %${Math.round(v)}`)}
            />

            <Text style={[sharedStyles.label, { color: colors.muted }]}>Ses Seviyesi: %{volVal}</Text>
            <Slider
              minimumValue={0}
              maximumValue={100}
              step={5}
              value={volVal}
              minimumTrackTintColor={colors.ok}
              maximumTrackTintColor={colors.border}
              thumbTintColor={colors.ok}
              onValueChange={setVolVal}
              onSlidingComplete={(v) => runCmd(() => client!.setVolume(v), `Ses %${Math.round(v)}`)}
            />

            <View style={[sharedStyles.row, { marginTop: 8 }]}>
              <Pressable
                style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.input, borderColor: colors.border, borderWidth: 1 }]}
                onPress={() => runCmd(() => client!.setUiQuick('light', !state.light))}>
                <Text style={{ color: colors.text, fontWeight: '700', fontSize: 12 }}>
                  {state.light ? 'Koyu Tema' : 'Aydınlık Tema'}
                </Text>
              </Pressable>
              <Pressable
                style={[sharedStyles.btn, { flex: 1, backgroundColor: state.cyc ? colors.ok : colors.input, borderColor: colors.border, borderWidth: 1 }]}
                onPress={() => runCmd(() => client!.setUiQuick('cyc', !state.cyc))}>
                <Text style={{ color: state.cyc ? '#fff' : colors.text, fontWeight: '700', fontSize: 12 }}>
                  45sn Döngü: {state.cyc ? 'AÇIK' : 'KAPALI'}
                </Text>
              </Pressable>
            </View>

            {state.muse && (
              <Pressable
                style={[sharedStyles.btn, { marginTop: 10, backgroundColor: colors.amber }]}
                onPress={() => runCmd(() => client!.triggerBriefing(), 'Günlük brifing başladı (%70)')}>
                <Text style={sharedStyles.btnText}>Günlük Brifing Oku (%70)</Text>
              </Pressable>
            )}
          </View>

          {/* Sayfa Seçimi */}
          <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
            <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>Aktif Ekran</Text>
            <View style={sharedStyles.wrapRow}>
              {PAGE_ITEMS.filter((p) => state.muse || p.id !== 11).map((p) => {
                const active = state.page === p.id;
                return (
                  <Pressable
                    key={p.id}
                    style={[
                      sharedStyles.chip,
                      {
                        backgroundColor: active ? colors.accent : colors.input,
                        borderColor: active ? colors.accent : colors.border,
                      },
                    ]}
                    onPress={() => runCmd(() => client!.setPage(p.id), `${p.label} açıldı`)}>
                    <Text style={{ color: active ? '#fff' : colors.text, fontSize: 12, fontWeight: '700' }}>
                      {p.label}
                    </Text>
                  </Pressable>
                );
              })}
            </View>

            <Text style={[sharedStyles.sectionTitle, { color: colors.text, marginTop: 14 }]}>Saat Teması</Text>
            <View style={sharedStyles.wrapRow}>
              {CLOCK_THEMES.map((t) => {
                const active = state.theme === t.id;
                return (
                  <Pressable
                    key={t.id}
                    style={[
                      sharedStyles.chip,
                      {
                        backgroundColor: active ? colors.amber : colors.input,
                        borderColor: active ? colors.amber : colors.border,
                      },
                    ]}
                    onPress={() => runCmd(() => client!.setTheme(t.id), `${t.label} seçildi`)}>
                    <Text style={{ color: active ? '#fff' : colors.text, fontSize: 12, fontWeight: '700' }}>
                      {t.label}
                    </Text>
                  </Pressable>
                );
              })}
            </View>
          </View>

          {/* Piyasa Özeti */}
          <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
            <View style={styles.spaceBetween}>
              <Text style={[sharedStyles.sectionTitle, { color: colors.text, marginBottom: 0 }]}>
                Anlık Piyasa (TCMB & Altın)
              </Text>
              <Pressable onPress={() => runCmd(() => client!.doAction('refresh'), 'Veriler yenileniyor')}>
                <Text style={{ color: colors.accent, fontSize: 12, fontWeight: '700' }}>Yenile</Text>
              </Pressable>
            </View>
            <View style={[styles.mktGrid, { marginTop: 10 }]}>
              <View style={[styles.mktBox, { backgroundColor: colors.input, borderColor: colors.border }]}>
                <Text style={{ color: colors.muted, fontSize: 11 }}>USD / TRY</Text>
                <Text style={{ color: colors.text, fontSize: 16, fontWeight: '800' }}>
                  {state.market.valid ? `${state.market.usd.toFixed(2)} ₺` : '--'}
                </Text>
              </View>
              <View style={[styles.mktBox, { backgroundColor: colors.input, borderColor: colors.border }]}>
                <Text style={{ color: colors.muted, fontSize: 11 }}>EUR / TRY</Text>
                <Text style={{ color: colors.text, fontSize: 16, fontWeight: '800' }}>
                  {state.market.valid ? `${state.market.eur.toFixed(2)} ₺` : '--'}
                </Text>
              </View>
              <View style={[styles.mktBox, { backgroundColor: colors.input, borderColor: colors.border }]}>
                <Text style={{ color: colors.muted, fontSize: 11 }}>Gram Altın</Text>
                <Text style={{ color: colors.gold, fontSize: 16, fontWeight: '800' }}>
                  {state.market.valid ? `${Math.round(state.market.gram)} ₺` : '--'}
                </Text>
              </View>
              <View style={[styles.mktBox, { backgroundColor: colors.input, borderColor: colors.border }]}>
                <Text style={{ color: colors.muted, fontSize: 11 }}>Ons Altın</Text>
                <Text style={{ color: colors.gold, fontSize: 16, fontWeight: '800' }}>
                  {state.market.valid ? `${Math.round(state.market.ons)} $` : '--'}
                </Text>
              </View>
            </View>
          </View>
        </>
      )}

      {/* Bağlantı Ayar Modalı */}
      <Modal visible={hostModal} transparent animationType="fade">
        <View style={styles.modalBackdrop}>
          <View style={[styles.modalCard, { backgroundColor: colors.card, borderColor: colors.border }]}>
            <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>DeskHub Adresi</Text>
            <Text style={{ color: colors.muted, fontSize: 12, marginBottom: 8 }}>
              Yerel Wi-Fi ağında IP adresi veya deskhub.local girin:
            </Text>
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
              value={hostInput}
              onChangeText={setHostInput}
              placeholder="192.168.1.57 veya deskhub.local"
              placeholderTextColor={colors.muted}
              autoCapitalize="none"
              autoCorrect={false}
            />
            <View style={[sharedStyles.row, { marginTop: 12 }]}>
              <Pressable
                style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.input, borderColor: colors.border, borderWidth: 1 }]}
                onPress={() => setHostModal(false)}>
                <Text style={{ color: colors.text, fontWeight: '700' }}>İptal</Text>
              </Pressable>
              <Pressable
                style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.accent }]}
                onPress={async () => {
                  setHostModal(false);
                  await onChangeHost(hostInput);
                }}>
                <Text style={sharedStyles.btnText}>Bağlan</Text>
              </Pressable>
            </View>
          </View>
        </View>
      </Modal>
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  container: { padding: 14, paddingBottom: 90 },
  spaceBetween: { flexDirection: 'row', justifyContent: 'space-between', alignItems: 'center' },
  title: { fontSize: 18, fontWeight: '800' },
  pill: { borderWidth: 1, borderRadius: 99, paddingHorizontal: 10, paddingVertical: 4 },
  mktGrid: { flexDirection: 'row', flexWrap: 'wrap', gap: 8 },
  mktBox: { width: '48%', borderWidth: 1, borderRadius: 10, padding: 10 },
  modalBackdrop: { flex: 1, backgroundColor: 'rgba(0,0,0,0.65)', justifyContent: 'center', padding: 20 },
  modalCard: { borderWidth: 1, borderRadius: 14, padding: 16 },
});
