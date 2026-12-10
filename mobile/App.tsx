import React, { useCallback, useEffect, useRef, useState } from 'react';
import { Pressable, StatusBar, StyleSheet, Text, View } from 'react-native';
import { SafeAreaProvider, SafeAreaView } from 'react-native-safe-area-context';
import { DeskHubClient, discoverDeviceHost, getSavedHost, saveHost } from './src/api/client';
import { useVoiceCommand } from './src/hooks/useVoiceCommand';
import { AiScreen } from './src/screens/AiScreen';
import { DashboardScreen } from './src/screens/DashboardScreen';
import { LedScreen } from './src/screens/LedScreen';
import { RadioScreen } from './src/screens/RadioScreen';
import { SettingsScreen } from './src/screens/SettingsScreen';
import { getPalette } from './src/theme';
import { DeviceState } from './src/types/deskhub';

type TabKey = 'dashboard' | 'radio' | 'ai' | 'led' | 'settings';

const TABS: { key: TabKey; label: string }[] = [
  { key: 'dashboard', label: 'Panel' },
  { key: 'radio', label: 'Radyo' },
  { key: 'ai', label: 'AI Ses' },
  { key: 'led', label: 'WLED' },
  { key: 'settings', label: 'Ayarlar' },
];

export default function App() {
  const [tab, setTab] = useState<TabKey>('dashboard');
  const [client, setClient] = useState<DeskHubClient | null>(null);
  const [connectedUrl, setConnectedUrl] = useState('http://deskhub.local');
  const [state, setState] = useState<DeviceState | null>(null);
  const [connError, setConnError] = useState<string | null>(null);
  const [toastMsg, setToastMsg] = useState<string | null>(null);
  const toastTimerRef = useRef<ReturnType<typeof setTimeout> | null>(null);

  const showToast = useCallback((msg: string) => {
    setToastMsg(msg);
    if (toastTimerRef.current) clearTimeout(toastTimerRef.current);
    toastTimerRef.current = setTimeout(() => setToastMsg(null), 2600);
  }, []);

  const refreshState = useCallback(async () => {
    if (!client) return;
    try {
      const s = await client.getState();
      setState(s);
      setConnError(null);
    } catch (e) {
      setConnError(e instanceof Error ? e.message : 'Bağlantı kesildi');
    }
  }, [client]);

  useEffect(() => {
    let mounted = true;
    (async () => {
      try {
        const res = await discoverDeviceHost();
        if (!mounted) return;
        setConnectedUrl(res.baseUrl);
        setClient(new DeskHubClient(res.baseUrl));
        setState(res.state);
        setConnError(null);
      } catch (e) {
        const fallback = await getSavedHost();
        if (!mounted) return;
        setConnectedUrl(fallback);
        setClient(new DeskHubClient(fallback));
        setConnError(e instanceof Error ? e.message : 'Cihaz bulunamadı');
      }
    })();
    return () => {
      mounted = false;
    };
  }, []);

  const aiBusy = Boolean(state?.aiSt && state.aiSt !== 0);
  useEffect(() => {
    if (!client) return;
    const intervalMs = aiBusy ? 800 : 2500;
    const id = setInterval(() => {
      refreshState().catch(() => {});
    }, intervalMs);
    return () => clearInterval(id);
  }, [client, aiBusy, refreshState]);

  const handleChangeHost = useCallback(
    async (hostInput: string) => {
      try {
        const url = await saveHost(hostInput);
        setConnectedUrl(url);
        const nextClient = new DeskHubClient(url);
        setClient(nextClient);
        const s = await nextClient.getState();
        setState(s);
        setConnError(null);
        showToast(`Bağlandı: ${s.ip}`);
      } catch (e) {
        setConnError(e instanceof Error ? e.message : 'Bağlantı hatası');
        showToast('Bağlanılamadı — IP veya Wi-Fi kontrol edin');
      }
    },
    [showToast],
  );

  const voice = useVoiceCommand(
    client,
    () => {
      setTimeout(() => {
        refreshState().catch(() => {});
      }, 600);
    },
    showToast,
  );

  const colors = getPalette(Boolean(state?.light));

  return (
    <SafeAreaProvider>
      <SafeAreaView style={[styles.root, { backgroundColor: colors.bg }]}>
        <StatusBar barStyle={state?.light ? 'dark-content' : 'light-content'} />

        {/* Üst Başlık */}
        <View style={[styles.header, { backgroundColor: colors.card, borderBottomColor: colors.border }]}>
          <View style={styles.headerLeft}>
            <View style={[styles.dot, { backgroundColor: connError ? colors.err : state ? colors.ok : colors.amber }]} />
            <Text style={[styles.headerTitle, { color: colors.text }]}>DeskHub</Text>
          </View>
          <Text style={{ color: colors.muted, fontSize: 12 }}>
            {state ? state.ip : connectedUrl.replace(/^https?:\/\//, '')}
          </Text>
        </View>

        {/* Ana İçerik */}
        <View style={styles.body}>
          {tab === 'dashboard' && (
            <DashboardScreen
              state={state}
              client={client}
              connectedUrl={connectedUrl}
              connError={connError}
              colors={colors}
              onRefresh={refreshState}
              onChangeHost={handleChangeHost}
              onToast={showToast}
            />
          )}
          {tab === 'radio' && (
            <RadioScreen
              state={state}
              client={client}
              colors={colors}
              onRefresh={refreshState}
              onToast={showToast}
            />
          )}
          {tab === 'ai' && (
            <AiScreen
              state={state}
              client={client}
              colors={colors}
              voice={voice}
              onRefresh={refreshState}
              onToast={showToast}
            />
          )}
          {tab === 'led' && (
            <LedScreen
              state={state}
              client={client}
              colors={colors}
              onRefresh={refreshState}
              onToast={showToast}
            />
          )}
          {tab === 'settings' && (
            <SettingsScreen
              state={state}
              client={client}
              colors={colors}
              onRefresh={refreshState}
              onToast={showToast}
            />
          )}

          {/* Yüzen Global Bas-Konuş Mikrofon Tuşu */}
          {tab !== 'ai' && Boolean(state?.muse) && (
            <Pressable
              onPressIn={voice.startRecording}
              onPressOut={voice.stopAndSend}
              style={[
                styles.fab,
                {
                  backgroundColor: voice.recording ? colors.err : voice.sending ? colors.amber : colors.accent,
                  borderColor: colors.card,
                },
              ]}>
              <Text style={styles.fabText}>
                {voice.recording ? `${(voice.elapsedMs / 1000).toFixed(1)}s` : voice.sending ? '...' : 'PTT'}
              </Text>
            </Pressable>
          )}
        </View>

        {/* Toast Bildirimi */}
        {toastMsg && (
          <View style={[styles.toast, { backgroundColor: colors.ok }]}>
            <Text style={styles.toastText}>{toastMsg}</Text>
          </View>
        )}

        {/* Alt Sekme Çubuğu */}
        <View style={[styles.tabBar, { backgroundColor: colors.card, borderTopColor: colors.border }]}>
          {TABS.map((t) => {
            const active = tab === t.key;
            return (
              <Pressable key={t.key} style={styles.tabBtn} onPress={() => setTab(t.key)}>
                <Text style={{ color: active ? colors.accent : colors.muted, fontSize: 12, fontWeight: active ? '800' : '600' }}>
                  {t.label}
                </Text>
              </Pressable>
            );
          })}
        </View>
      </SafeAreaView>
    </SafeAreaProvider>
  );
}

const styles = StyleSheet.create({
  root: { flex: 1 },
  header: {
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
    paddingHorizontal: 16,
    paddingVertical: 10,
    borderBottomWidth: 1,
  },
  headerLeft: { flexDirection: 'row', alignItems: 'center', gap: 8 },
  dot: { width: 9, height: 9, borderRadius: 5 },
  headerTitle: { fontSize: 17, fontWeight: '800' },
  body: { flex: 1 },
  fab: {
    position: 'absolute',
    right: 16,
    bottom: 14,
    width: 58,
    height: 58,
    borderRadius: 29,
    borderWidth: 2,
    justifyContent: 'center',
    alignItems: 'center',
    elevation: 6,
  },
  fabText: { color: '#ffffff', fontSize: 13, fontWeight: '800' },
  toast: {
    position: 'absolute',
    bottom: 72,
    left: 24,
    right: 24,
    borderRadius: 10,
    paddingHorizontal: 14,
    paddingVertical: 10,
    alignItems: 'center',
  },
  toastText: { color: '#ffffff', fontSize: 13, fontWeight: '700' },
  tabBar: {
    flexDirection: 'row',
    borderTopWidth: 1,
    paddingVertical: 10,
  },
  tabBtn: {
    flex: 1,
    alignItems: 'center',
    justifyContent: 'center',
    paddingVertical: 4,
  },
});
