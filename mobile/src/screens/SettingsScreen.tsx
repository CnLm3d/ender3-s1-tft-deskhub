import React, { useEffect, useState } from 'react';
import {
  FlatList,
  Modal,
  Pressable,
  ScrollView,
  StyleSheet,
  Text,
  TextInput,
  View,
} from 'react-native';
import { DeskHubClient } from '../api/client';
import { ThemeColors, sharedStyles } from '../theme';
import {
  AlarmItem,
  ButtonsConfig,
  DeviceState,
  HourlyConfig,
  MUSE_PIN_OPTIONS,
  NEWS_TOPICS,
  REPEAT_MODES,
  TrCityTuple,
} from '../types/deskhub';

interface Props {
  state: DeviceState | null;
  client: DeskHubClient | null;
  colors: ThemeColors;
  onRefresh: () => Promise<void>;
  onToast: (msg: string) => void;
}

export function SettingsScreen({ state, client, colors, onRefresh, onToast }: Props) {
  const [alarms, setAlarms] = useState<AlarmItem[]>(state?.alarms ?? []);
  const [hourly, setHourly] = useState<HourlyConfig>(state?.hourly ?? { en: false, s: 8, e: 22 });
  const [btns, setBtns] = useState<ButtonsConfig>(state?.btns ?? { volUp: 14, volDn: 13, ptt: 0 });
  const [city, setCity] = useState(state?.city ?? 'İstanbul');
  const [topic, setTopic] = useState(state?.topic ?? 0);
  const [nightEn, setNightEn] = useState(state?.nightEn ?? false);
  const [nightS, setNightS] = useState(String(state?.nightS ?? 23));
  const [nightE, setNightE] = useState(String(state?.nightE ?? 7));

  const [cities, setCities] = useState<TrCityTuple[]>([]);
  const [cityModal, setCityModal] = useState(false);
  const [cityFilter, setCityFilter] = useState('');
  const [pinPickerFor, setPinPickerFor] = useState<keyof ButtonsConfig | null>(null);
  const [newWifiSsid, setNewWifiSsid] = useState('');
  const [newWifiPass, setNewWifiPass] = useState('');

  useEffect(() => {
    if (!state) return;
    setAlarms(state.alarms.map((a) => ({ ...a })));
    if (state.hourly) setHourly(state.hourly);
    if (state.btns) setBtns(state.btns);
    setCity(state.city);
    setTopic(state.topic);
    setNightEn(state.nightEn);
    setNightS(String(state.nightS));
    setNightE(String(state.nightE));
  }, [state?.city, state?.topic, state?.nightEn, state?.nightS, state?.nightE]);

  if (!state || !client) {
    return (
      <View style={styles.empty}>
        <Text style={{ color: colors.muted }}>Cihaz bağlantısı bekleniyor...</Text>
      </View>
    );
  }

  const openCities = async () => {
    if (cities.length === 0) {
      try {
        const list = await client.getCities();
        setCities(list);
      } catch {
        onToast('Şehir listesi alınamadı');
        return;
      }
    }
    setCityFilter('');
    setCityModal(true);
  };

  const updateAlarm = (idx: number, patch: Partial<AlarmItem>) => {
    setAlarms((prev) => prev.map((a, i) => (i === idx ? { ...a, ...patch } : a)));
  };

  const saveAllSettings = async () => {
    try {
      await client.saveConfig({
        city,
        lat: 0,
        lon: 0,
        topic,
        batEn: state.batEn,
        wxSty: state.wxSty,
        rot: state.rot,
        nightEn,
        nightS: Math.max(0, Math.min(23, parseInt(nightS || '23', 10) || 0)),
        nightE: Math.max(0, Math.min(23, parseInt(nightE || '7', 10) || 0)),
        buzz: state.buzz,
        scrBri: state.scrBri ?? 100,
        hourly,
        alarms,
        world: state.world,
      });
      onToast('Tüm ayarlar kaydedildi!');
      await onRefresh();
    } catch (e) {
      onToast(e instanceof Error ? e.message : 'Kayıt hatası');
    }
  };

  const activePins = [btns.volUp, btns.volDn, btns.ptt].filter((p) => p !== 255);
  const dupPin = new Set(activePins).size !== activePins.length;
  const ledConflict = Boolean(state.led?.en && activePins.includes(state.led.pin));

  const pinLabel = (p: number) => MUSE_PIN_OPTIONS.find((o) => o.pin === p)?.label || `GPIO ${p}`;

  return (
    <ScrollView contentContainerStyle={styles.container}>
      {/* 3 Bağımsız Alarm */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>
          Alarmlar (Zil / Radyo + 120sn Fade + %70 Brifing)
        </Text>
        {alarms.map((a, idx) => {
          const stName =
            a.snd === 1 && state.radio.stations[a.stIdx ?? 0]
              ? `Radyo: ${state.radio.stations[a.stIdx ?? 0].n}`
              : 'Ses: Zil';
          return (
            <View key={idx} style={[styles.alarmBox, { backgroundColor: colors.input, borderColor: a.e ? colors.ok : colors.border }]}>
              <View style={styles.spaceBetween}>
                <Text style={{ color: colors.accent, fontWeight: '800', fontSize: 13 }}>Alarm {idx + 1}</Text>
                <Pressable
                  style={[sharedStyles.chip, { backgroundColor: a.e ? colors.ok : colors.card, borderColor: colors.border }]}
                  onPress={() => updateAlarm(idx, { e: !a.e })}>
                  <Text style={{ color: a.e ? '#fff' : colors.text, fontSize: 11, fontWeight: '700' }}>
                    {a.e ? 'AÇIK' : 'KAPALI'}
                  </Text>
                </Pressable>
              </View>

              <View style={[sharedStyles.row, { marginTop: 8 }]}>
                <TextInput
                  style={[sharedStyles.input, styles.timeInp, { backgroundColor: colors.card, borderColor: colors.border, color: colors.text }]}
                  value={String(a.h).padStart(2, '0')}
                  keyboardType="numeric"
                  maxLength={2}
                  onChangeText={(t) => updateAlarm(idx, { h: Math.max(0, Math.min(23, parseInt(t || '0', 10) || 0)) })}
                />
                <Text style={{ color: colors.text, fontWeight: '800', fontSize: 16 }}>:</Text>
                <TextInput
                  style={[sharedStyles.input, styles.timeInp, { backgroundColor: colors.card, borderColor: colors.border, color: colors.text }]}
                  value={String(a.m).padStart(2, '0')}
                  keyboardType="numeric"
                  maxLength={2}
                  onChangeText={(t) => updateAlarm(idx, { m: Math.max(0, Math.min(59, parseInt(t || '0', 10) || 0)) })}
                />
                <TextInput
                  style={[sharedStyles.input, { flex: 1, backgroundColor: colors.card, borderColor: colors.border, color: colors.text }]}
                  value={a.l}
                  maxLength={22}
                  onChangeText={(l) => updateAlarm(idx, { l })}
                />
              </View>

              <View style={[sharedStyles.wrapRow, { marginTop: 8 }]}>
                <Pressable
                  style={[sharedStyles.chip, { backgroundColor: colors.card, borderColor: colors.border }]}
                  onPress={() => updateAlarm(idx, { r: (a.r + 1) % 3 })}>
                  <Text style={{ color: colors.text, fontSize: 11 }}>{REPEAT_MODES[a.r % 3]}</Text>
                </Pressable>

                <Pressable
                  style={[sharedStyles.chip, { backgroundColor: a.snd === 1 ? colors.accent : colors.card, borderColor: colors.border }]}
                  onPress={() => {
                    const stCnt = state.radio.stations.length;
                    if (a.snd !== 1 && stCnt > 0) {
                      updateAlarm(idx, { snd: 1, stIdx: 0 });
                    } else if (stCnt > 0 && (a.stIdx ?? 0) + 1 < stCnt) {
                      updateAlarm(idx, { snd: 1, stIdx: (a.stIdx ?? 0) + 1 });
                    } else {
                      updateAlarm(idx, { snd: 0, stIdx: 0 });
                    }
                  }}>
                  <Text style={{ color: a.snd === 1 ? '#fff' : colors.text, fontSize: 11, fontWeight: '700' }}>
                    {stName}
                  </Text>
                </Pressable>

                <Pressable
                  style={[sharedStyles.chip, { backgroundColor: a.fade !== false ? colors.amber : colors.card, borderColor: colors.border }]}
                  onPress={() => updateAlarm(idx, { fade: a.fade === false })}>
                  <Text style={{ color: a.fade !== false ? '#fff' : colors.text, fontSize: 11 }}>
                    {a.fade !== false ? '120sn Fade' : 'Sabit Ses'}
                  </Text>
                </Pressable>

                <Pressable
                  style={[sharedStyles.chip, { backgroundColor: a.brief !== false ? colors.ok : colors.card, borderColor: colors.border }]}
                  onPress={() => updateAlarm(idx, { brief: a.brief === false })}>
                  <Text style={{ color: a.brief !== false ? '#fff' : colors.text, fontSize: 11 }}>
                    {a.brief !== false ? '%70 Brifing' : 'Brifingsiz'}
                  </Text>
                </Pressable>
              </View>
            </View>
          );
        })}
      </View>

      {/* Konuşan Saat (Saat Başı Anons) */}
      {state.muse && (
        <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
          <View style={styles.spaceBetween}>
            <Text style={[sharedStyles.sectionTitle, { color: colors.text, marginBottom: 0 }]}>
              Konuşan Saat (Saat Başı Anons)
            </Text>
            <Pressable
              style={[sharedStyles.chip, { backgroundColor: hourly.en ? colors.ok : colors.input, borderColor: colors.border }]}
              onPress={() => setHourly({ ...hourly, en: !hourly.en })}>
              <Text style={{ color: hourly.en ? '#fff' : colors.text, fontSize: 11, fontWeight: '700' }}>
                {hourly.en ? 'AÇIK' : 'KAPALI'}
              </Text>
            </Pressable>
          </View>
          <View style={[sharedStyles.row, { marginTop: 8 }]}>
            <View style={{ flex: 1 }}>
              <Text style={[sharedStyles.label, { color: colors.muted }]}>Başlangıç</Text>
              <TextInput
                style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
                value={String(hourly.s)}
                keyboardType="numeric"
                onChangeText={(t) => setHourly({ ...hourly, s: Math.max(0, Math.min(23, parseInt(t || '0', 10) || 0)) })}
              />
            </View>
            <View style={{ flex: 1 }}>
              <Text style={[sharedStyles.label, { color: colors.muted }]}>Bitiş</Text>
              <TextInput
                style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
                value={String(hourly.e)}
                keyboardType="numeric"
                onChangeText={(t) => setHourly({ ...hourly, e: Math.max(0, Math.min(23, parseInt(t || '0', 10) || 0)) })}
              />
            </View>
          </View>
          <Pressable
            style={[sharedStyles.btn, { marginTop: 10, backgroundColor: colors.amber }]}
            onPress={async () => {
              try {
                await client.testHourly();
                onToast('Saat başı anonsu başlatıldı');
              } catch (e) {
                onToast(e instanceof Error ? e.message : 'Test hatası');
              }
            }}>
            <Text style={sharedStyles.btnText}>Saat Anonsunu Test Et</Text>
          </Pressable>
        </View>
      )}

      {/* Şehir, Haber & Gece Modu */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>Konum, Haber & Gece Modu</Text>

        <Text style={[sharedStyles.label, { color: colors.muted }]}>Şehir (81 İl)</Text>
        <Pressable
          style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border }]}
          onPress={openCities}>
          <Text style={{ color: colors.text, fontWeight: '700' }}>{city} (Değiştir)</Text>
        </Pressable>

        <Text style={[sharedStyles.label, { color: colors.muted }]}>Haber Kategorisi</Text>
        <View style={sharedStyles.wrapRow}>
          {NEWS_TOPICS.map((t, i) => (
            <Pressable
              key={t}
              style={[sharedStyles.chip, { backgroundColor: topic === i ? colors.accent : colors.input, borderColor: colors.border }]}
              onPress={() => setTopic(i)}>
              <Text style={{ color: topic === i ? '#fff' : colors.text, fontSize: 12 }}>{t}</Text>
            </Pressable>
          ))}
        </View>

        <View style={[styles.spaceBetween, { marginTop: 12 }]}>
          <Text style={{ color: colors.text, fontWeight: '700' }}>Gece Modu</Text>
          <Pressable
            style={[sharedStyles.chip, { backgroundColor: nightEn ? colors.ok : colors.input, borderColor: colors.border }]}
            onPress={() => setNightEn(!nightEn)}>
            <Text style={{ color: nightEn ? '#fff' : colors.text, fontSize: 11, fontWeight: '700' }}>
              {nightEn ? 'AÇIK' : 'KAPALI'}
            </Text>
          </Pressable>
        </View>
        <View style={sharedStyles.row}>
          <View style={{ flex: 1 }}>
            <Text style={[sharedStyles.label, { color: colors.muted }]}>Başlangıç Saat</Text>
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
              value={nightS}
              keyboardType="numeric"
              onChangeText={setNightS}
            />
          </View>
          <View style={{ flex: 1 }}>
            <Text style={[sharedStyles.label, { color: colors.muted }]}>Bitiş Saat</Text>
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
              value={nightE}
              keyboardType="numeric"
              onChangeText={setNightE}
            />
          </View>
        </View>

        <Pressable style={[sharedStyles.btn, { marginTop: 14, backgroundColor: colors.ok }]} onPress={saveAllSettings}>
          <Text style={sharedStyles.btnText}>Tüm Ayarları Kaydet & Uygula</Text>
        </Pressable>
      </View>

      {/* Fiziksel Buton Pinleri */}
      {state.muse && (
        <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
          <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>
            Fiziksel Buton Pinleri (Pin ↔ GND)
          </Text>
          {(['volUp', 'volDn', 'ptt'] as (keyof ButtonsConfig)[]).map((k) => {
            const title = k === 'volUp' ? 'Ses Artır (VOL+)' : k === 'volDn' ? 'Ses Azalt (VOL-)' : 'Global AI Bas-Konuş (PTT)';
            return (
              <Pressable
                key={k}
                style={[styles.pinRow, { backgroundColor: colors.input, borderColor: colors.border }]}
                onPress={() => setPinPickerFor(k)}>
                <Text style={{ color: colors.text, fontSize: 13 }}>{title}</Text>
                <Text style={{ color: colors.accent, fontWeight: '700', fontSize: 12 }}>{pinLabel(btns[k])}</Text>
              </Pressable>
            );
          })}
          {(ledConflict || dupPin) && (
            <Text style={{ color: colors.err, fontSize: 11, marginTop: 4 }}>
              {ledConflict ? `UYARI: WLED (GPIO ${state.led.pin}) ile çakışıyor!` : 'UYARI: Aynı pin iki butona atanamaz!'}
            </Text>
          )}
          <Pressable
            style={[sharedStyles.btn, { marginTop: 10, backgroundColor: colors.accent }]}
            onPress={async () => {
              try {
                await client.saveButtons(btns);
                onToast('Buton pinleri kaydedildi');
                await onRefresh();
              } catch (e) {
                onToast(e instanceof Error ? e.message : 'Pin kayıt hatası');
              }
            }}>
            <Text style={sharedStyles.btnText}>Buton Pinlerini Kaydet</Text>
          </Pressable>
        </View>
      )}

      {/* Kayıtlı Wi-Fi Ağları */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>
          Kayıtlı Wi-Fi Ağları ({state.wifis?.length ?? 0}/6)
        </Text>
        <Text style={{ color: colors.muted, fontSize: 11, marginBottom: 8 }}>
          Ev ve ofis ağlarını buraya ekleyin; cihaz açılışta veya ağ gidince menzildekine otomatik geçer.
        </Text>
        {(state.wifis ?? []).map((ss, idx) => (
          <View
            key={`${ss}-${idx}`}
            style={[
              styles.pinRow,
              {
                backgroundColor: colors.input,
                borderColor: ss === state.ssid ? colors.ok : colors.border,
              },
            ]}>
            <Text style={{ color: colors.text, fontSize: 13, fontWeight: ss === state.ssid ? '700' : '500' }}>
              {idx + 1}. {ss} {ss === state.ssid ? '• Bağlı' : ''}
            </Text>
            <Pressable
              style={[styles.miniBtn, { backgroundColor: colors.err }]}
              onPress={async () => {
                try {
                  await client.deleteSavedWifi(idx);
                  onToast('Wi-Fi silindi');
                  await onRefresh();
                } catch (e) {
                  onToast(e instanceof Error ? e.message : 'Silme hatası');
                }
              }}>
              <Text style={{ color: '#fff', fontSize: 11, fontWeight: '700' }}>Sil</Text>
            </Pressable>
          </View>
        ))}

        <View style={[sharedStyles.row, { marginTop: 6 }]}>
          <TextInput
            style={[sharedStyles.input, { flex: 1, backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
            value={newWifiSsid}
            onChangeText={setNewWifiSsid}
            placeholder="Wi-Fi Adı (SSID)"
            placeholderTextColor={colors.muted}
            autoCapitalize="none"
          />
          <TextInput
            style={[sharedStyles.input, { flex: 1, backgroundColor: colors.input, borderColor: colors.border, color: colors.text }]}
            value={newWifiPass}
            onChangeText={setNewWifiPass}
            placeholder="Şifre"
            placeholderTextColor={colors.muted}
            secureTextEntry
            autoCapitalize="none"
          />
        </View>
        <Pressable
          style={[sharedStyles.btn, { marginTop: 8, backgroundColor: colors.ok }]}
          onPress={async () => {
            const s = newWifiSsid.trim();
            if (!s) {
              onToast('Wi-Fi adı girin');
              return;
            }
            try {
              await client.addSavedWifi(s, newWifiPass);
              setNewWifiSsid('');
              setNewWifiPass('');
              onToast('Wi-Fi ağı kaydedildi!');
              await onRefresh();
            } catch (e) {
              onToast(e instanceof Error ? e.message : 'Kayıt hatası');
            }
          }}>
          <Text style={sharedStyles.btnText}>Wi-Fi Ağı Ekle</Text>
        </Pressable>
      </View>

      {/* Sistem İşlemleri */}
      <View style={sharedStyles.row}>
        <Pressable
          style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.amber }]}
          onPress={() => client.doAction('refresh').then(() => onToast('Veriler yenileniyor'))}>
          <Text style={sharedStyles.btnText}>Verileri Yenile</Text>
        </Pressable>
        <Pressable
          style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.err }]}
          onPress={() => client.doAction('restart').then(() => onToast('ESP32 yeniden başlatılıyor'))}>
          <Text style={sharedStyles.btnText}>Yeniden Başlat</Text>
        </Pressable>
      </View>

      {/* Şehir Seçici Modal */}
      <Modal visible={cityModal} transparent animationType="slide">
        <View style={styles.modalBackdrop}>
          <View style={[styles.modalCard, { backgroundColor: colors.card, borderColor: colors.border, maxHeight: '75%' }]}>
            <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>İl Seçin (81 İl)</Text>
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text, marginBottom: 8 }]}
              value={cityFilter}
              onChangeText={setCityFilter}
              placeholder="İl ara..."
              placeholderTextColor={colors.muted}
            />
            <FlatList
              data={cities.filter((c) => c[1].toLowerCase().includes(cityFilter.toLowerCase()))}
              keyExtractor={(c) => String(c[0])}
              renderItem={({ item }) => (
                <Pressable
                  style={[styles.modalItem, { borderBottomColor: colors.border }]}
                  onPress={() => {
                    setCity(item[1]);
                    setCityModal(false);
                  }}>
                  <Text style={{ color: colors.text, fontSize: 14 }}>
                    {String(item[0]).padStart(2, '0')} - {item[1]}
                  </Text>
                </Pressable>
              )}
            />
            <Pressable
              style={[sharedStyles.btn, { marginTop: 8, backgroundColor: colors.input, borderColor: colors.border, borderWidth: 1 }]}
              onPress={() => setCityModal(false)}>
              <Text style={{ color: colors.text, fontWeight: '700' }}>Kapat</Text>
            </Pressable>
          </View>
        </View>
      </Modal>

      {/* Pin Seçici Modal */}
      <Modal visible={pinPickerFor !== null} transparent animationType="fade">
        <View style={styles.modalBackdrop}>
          <View style={[styles.modalCard, { backgroundColor: colors.card, borderColor: colors.border }]}>
            <Text style={[sharedStyles.sectionTitle, { color: colors.text }]}>Muse Proto Pin Seç</Text>
            {MUSE_PIN_OPTIONS.map((opt) => (
              <Pressable
                key={opt.pin}
                style={[styles.modalItem, { borderBottomColor: colors.border }]}
                onPress={() => {
                  if (pinPickerFor) {
                    setBtns({ ...btns, [pinPickerFor]: opt.pin });
                  }
                  setPinPickerFor(null);
                }}>
                <Text style={{ color: colors.text, fontSize: 14 }}>{opt.label}</Text>
              </Pressable>
            ))}
            <Pressable
              style={[sharedStyles.btn, { marginTop: 8, backgroundColor: colors.input, borderColor: colors.border, borderWidth: 1 }]}
              onPress={() => setPinPickerFor(null)}>
              <Text style={{ color: colors.text, fontWeight: '700' }}>İptal</Text>
            </Pressable>
          </View>
        </View>
      </Modal>
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  container: { padding: 14, paddingBottom: 90 },
  empty: { flex: 1, justifyContent: 'center', alignItems: 'center' },
  spaceBetween: { flexDirection: 'row', justifyContent: 'space-between', alignItems: 'center' },
  alarmBox: { borderWidth: 1, borderRadius: 10, padding: 10, marginBottom: 10 },
  timeInp: { width: 52, textAlign: 'center', fontWeight: '700' },
  pinRow: { flexDirection: 'row', justifyContent: 'space-between', alignItems: 'center', borderWidth: 1, borderRadius: 10, padding: 11, marginBottom: 6 },
  miniBtn: { borderRadius: 8, paddingHorizontal: 10, paddingVertical: 5 },
  modalBackdrop: { flex: 1, backgroundColor: 'rgba(0,0,0,0.65)', justifyContent: 'center', padding: 20 },
  modalCard: { borderWidth: 1, borderRadius: 14, padding: 16 },
  modalItem: { paddingVertical: 11, borderBottomWidth: 1 },
});
