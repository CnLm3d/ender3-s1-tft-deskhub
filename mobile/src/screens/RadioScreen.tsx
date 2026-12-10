import React, { useEffect, useState } from 'react';
import { Pressable, ScrollView, StyleSheet, Text, TextInput, View } from 'react-native';
import Slider from '@react-native-community/slider';
import { DeskHubClient } from '../api/client';
import { ThemeColors, sharedStyles } from '../theme';
import { DeviceState } from '../types/deskhub';

interface Props {
  state: DeviceState | null;
  client: DeskHubClient | null;
  colors: ThemeColors;
  onRefresh: () => Promise<void>;
  onToast: (msg: string) => void;
}

export function RadioScreen({ state, client, colors, onRefresh, onToast }: Props) {
  const [vol, setVol] = useState(state?.radio?.vol ?? 70);
  const [showAdd, setShowAdd] = useState(false);
  const [newName, setNewName] = useState('');
  const [newUrl, setNewUrl] = useState('');

  useEffect(() => {
    if (state?.radio?.vol !== undefined) setVol(state.radio.vol);
  }, [state?.radio?.vol]);

  if (!state || !client) {
    return (
      <View style={styles.empty}>
        <Text style={{ color: colors.muted }}>Cihaz bağlantısı bekleniyor...</Text>
      </View>
    );
  }

  const r = state.radio;
  const active = r.playing || r.conn;

  const run = async (fn: () => Promise<unknown>, msg?: string) => {
    try {
      await fn();
      if (msg) onToast(msg);
      setTimeout(() => {
        onRefresh().catch(() => {});
      }, 250);
    } catch (e) {
      onToast(e instanceof Error ? e.message : 'Radyo hatası');
    }
  };

  return (
    <ScrollView contentContainerStyle={styles.container}>
      {/* Şimdi Çalıyor */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: active ? colors.ok : colors.border }]}>
        <Text style={{ color: colors.muted, fontSize: 11, fontWeight: '700' }}>
          {r.playing ? 'CANLI YAYIN' : r.conn ? 'BAĞLANIYOR...' : 'DURDURULDU'}
        </Text>
        <Text style={{ color: colors.text, fontSize: 19, fontWeight: '800', marginTop: 2 }}>
          {r.name || 'İnternet Radyosu'}
        </Text>
        <Text style={{ color: colors.cyan, fontSize: 13, marginTop: 4 }} numberOfLines={2}>
          {r.title || r.status || 'Hazır'}
        </Text>

        <View style={[sharedStyles.row, { marginTop: 14 }]}>
          <Pressable
            style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.input, borderColor: colors.border, borderWidth: 1 }]}
            onPress={() => run(() => client.radioAction('prev'))}>
            <Text style={{ color: colors.text, fontWeight: '700' }}>Önceki</Text>
          </Pressable>
          <Pressable
            style={[sharedStyles.btn, { flex: 2, backgroundColor: active ? colors.err : colors.ok }]}
            onPress={() => run(() => client.radioAction(active ? 'stop' : 'play', r.idx))}>
            <Text style={sharedStyles.btnText}>{active ? 'Durdur' : 'Çal'}</Text>
          </Pressable>
          <Pressable
            style={[sharedStyles.btn, { flex: 1, backgroundColor: colors.input, borderColor: colors.border, borderWidth: 1 }]}
            onPress={() => run(() => client.radioAction('next'))}>
            <Text style={{ color: colors.text, fontWeight: '700' }}>Sonraki</Text>
          </Pressable>
        </View>

        <Text style={[sharedStyles.label, { color: colors.muted, marginTop: 12 }]}>Ses Seviyesi: %{vol}</Text>
        <Slider
          minimumValue={0}
          maximumValue={100}
          step={5}
          value={vol}
          minimumTrackTintColor={colors.ok}
          maximumTrackTintColor={colors.border}
          thumbTintColor={colors.ok}
          onValueChange={setVol}
          onSlidingComplete={(v) => run(() => client.setVolume(v))}
        />
      </View>

      {/* İstasyon Listesi */}
      <View style={[sharedStyles.card, { backgroundColor: colors.card, borderColor: colors.border }]}>
        <View style={styles.spaceBetween}>
          <Text style={[sharedStyles.sectionTitle, { color: colors.text, marginBottom: 0 }]}>
            İstasyonlar ({r.stations.length}/16)
          </Text>
          <Pressable onPress={() => setShowAdd(!showAdd)}>
            <Text style={{ color: colors.accent, fontSize: 12, fontWeight: '700' }}>
              {showAdd ? 'Kapat' : '+ Yeni Ekle'}
            </Text>
          </Pressable>
        </View>

        {showAdd && (
          <View style={{ marginTop: 10, paddingTop: 10, borderTopWidth: 1, borderTopColor: colors.border }}>
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text, marginBottom: 8 }]}
              value={newName}
              onChangeText={setNewName}
              placeholder="Kanal Adı (ör. Alem FM)"
              placeholderTextColor={colors.muted}
            />
            <TextInput
              style={[sharedStyles.input, { backgroundColor: colors.input, borderColor: colors.border, color: colors.text, marginBottom: 8 }]}
              value={newUrl}
              onChangeText={setNewUrl}
              placeholder="http(s)://... MP3 akış adresi"
              placeholderTextColor={colors.muted}
              autoCapitalize="none"
              autoCorrect={false}
            />
            <Pressable
              style={[sharedStyles.btn, { backgroundColor: colors.accent }]}
              onPress={() => {
                if (!newName.trim() || !newUrl.trim()) {
                  onToast('Ad ve URL girin');
                  return;
                }
                run(async () => {
                  await client.addRadioStation(newName.trim(), newUrl.trim());
                  setNewName('');
                  setNewUrl('');
                  setShowAdd(false);
                }, 'Kanal eklendi');
              }}>
              <Text style={sharedStyles.btnText}>İstasyon Ekle</Text>
            </Pressable>
          </View>
        )}

        <View style={{ marginTop: 10, gap: 8 }}>
          {r.stations.map((st, idx) => {
            const isCur = r.idx === idx;
            return (
              <View
                key={`${st.n}-${idx}`}
                style={[
                  styles.stRow,
                  {
                    backgroundColor: colors.input,
                    borderColor: isCur ? colors.ok : colors.border,
                  },
                ]}>
                <Pressable style={{ flex: 1 }} onPress={() => run(() => client.radioAction('play', idx), st.n)}>
                  <Text style={{ color: colors.text, fontWeight: '700', fontSize: 13 }}>
                    {idx + 1}. {st.n} {isCur && r.playing ? '• Çalıyor' : ''}
                  </Text>
                  <Text style={{ color: colors.muted, fontSize: 11 }} numberOfLines={1}>
                    {st.u}
                  </Text>
                </Pressable>
                <Pressable
                  style={[styles.miniBtn, { backgroundColor: colors.err }]}
                  onPress={() => run(() => client.radioAction('del', idx), 'Kanal silindi')}>
                  <Text style={{ color: '#fff', fontSize: 11, fontWeight: '700' }}>Sil</Text>
                </Pressable>
              </View>
            );
          })}
        </View>

        <Pressable
          style={[sharedStyles.btn, { marginTop: 12, backgroundColor: colors.amber }]}
          onPress={() => run(() => client.radioAction('reset'), 'Varsayılan kanallar yüklendi')}>
          <Text style={sharedStyles.btnText}>Varsayılan Kanalları Geri Yükle</Text>
        </Pressable>
      </View>
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  container: { padding: 14, paddingBottom: 90 },
  empty: { flex: 1, justifyContent: 'center', alignItems: 'center' },
  spaceBetween: { flexDirection: 'row', justifyContent: 'space-between', alignItems: 'center' },
  stRow: { flexDirection: 'row', alignItems: 'center', borderWidth: 1, borderRadius: 10, padding: 10, gap: 8 },
  miniBtn: { borderRadius: 8, paddingHorizontal: 10, paddingVertical: 6 },
});
