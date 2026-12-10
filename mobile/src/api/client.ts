import AsyncStorage from '@react-native-async-storage/async-storage';
import {
  ButtonsConfig,
  DeviceState,
  HourlyConfig,
  LedState,
  TrCityTuple,
} from '../types/deskhub';

const STORAGE_HOST_KEY = 'deskhub_host_v1';
const STORAGE_HOSTS_KEY = 'deskhub_hosts_v1';
const CANDIDATE_HOSTS = ['deskhub.local', '192.168.1.57'];

export function normalizeBaseUrl(hostOrUrl: string): string {
  let s = hostOrUrl.trim().replace(/\/+$/, '');
  if (!s) return 'http://192.168.1.57';
  if (!/^https?:\/\//i.test(s)) {
    s = 'http://' + s;
  }
  return s;
}

export async function getSavedHost(): Promise<string> {
  const saved = await AsyncStorage.getItem(STORAGE_HOST_KEY);
  return saved ? normalizeBaseUrl(saved) : 'http://192.168.1.57';
}

async function rememberHost(base: string) {
  await AsyncStorage.setItem(STORAGE_HOST_KEY, base);
  try {
    const raw = await AsyncStorage.getItem(STORAGE_HOSTS_KEY);
    const list: string[] = raw ? (JSON.parse(raw) as string[]) : [];
    const next = [base, ...list.filter((h) => h !== base)].slice(0, 4);
    await AsyncStorage.setItem(STORAGE_HOSTS_KEY, JSON.stringify(next));
  } catch {
    // ignore storage parse failure
  }
}

export async function saveHost(hostOrUrl: string): Promise<string> {
  const norm = normalizeBaseUrl(hostOrUrl);
  await rememberHost(norm);
  return norm;
}

async function fetchWithTimeout(url: string, init: RequestInit = {}, timeoutMs = 4500): Promise<Response> {
  const ctrl = new AbortController();
  const timer = setTimeout(() => ctrl.abort(), timeoutMs);
  try {
    return await fetch(url, { ...init, signal: ctrl.signal });
  } finally {
    clearTimeout(timer);
  }
}

export async function discoverDeviceHost(): Promise<{ baseUrl: string; state: DeviceState }> {
  const saved = await AsyncStorage.getItem(STORAGE_HOST_KEY);
  let known: string[] = [];
  try {
    const raw = await AsyncStorage.getItem(STORAGE_HOSTS_KEY);
    if (raw) known = JSON.parse(raw) as string[];
  } catch {
    known = [];
  }
  const candidates = [
    ...(saved ? [normalizeBaseUrl(saved)] : []),
    ...known.map(normalizeBaseUrl),
    ...CANDIDATE_HOSTS.map(normalizeBaseUrl),
  ];
  const unique = Array.from(new Set(candidates));
  let lastErr: unknown = null;

  for (const base of unique) {
    try {
      const r = await fetchWithTimeout(`${base}/api/state`, { method: 'GET' }, 3000);
      if (r.ok) {
        const state = (await r.json()) as DeviceState;
        await rememberHost(base);
        return { baseUrl: base, state };
      }
    } catch (e) {
      lastErr = e;
    }
  }
  throw lastErr instanceof Error ? lastErr : new Error('DeskHub yerel ağda bulunamadı');
}

export class DeskHubClient {
  constructor(public baseUrl: string) {}

  private async reqText(path: string, init: RequestInit = {}, timeoutMs = 5000): Promise<string> {
    const r = await fetchWithTimeout(`${this.baseUrl}${path}`, init, timeoutMs);
    const txt = await r.text();
    if (!r.ok) {
      throw new Error(txt || `HTTP ${r.status}`);
    }
    return txt;
  }

  private async postJson(path: string, body: unknown, timeoutMs = 6000): Promise<string> {
    return this.reqText(
      path,
      {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(body),
      },
      timeoutMs,
    );
  }

  async getState(): Promise<DeviceState> {
    const r = await fetchWithTimeout(`${this.baseUrl}/api/state`, { method: 'GET' }, 3500);
    if (!r.ok) throw new Error(`HTTP ${r.status}`);
    return (await r.json()) as DeviceState;
  }

  async getCities(): Promise<TrCityTuple[]> {
    const r = await fetchWithTimeout(`${this.baseUrl}/api/cities`, { method: 'GET' }, 5000);
    if (!r.ok) throw new Error(`HTTP ${r.status}`);
    return (await r.json()) as TrCityTuple[];
  }

  setPage(id: number) {
    return this.reqText(`/api/page?id=${id}`, { method: 'POST' });
  }

  setTheme(id: number) {
    return this.reqText(`/api/theme?id=${id}`, { method: 'POST' });
  }

  setBrightness(pct: number) {
    return this.reqText(`/api/brightness?v=${Math.round(pct)}`, { method: 'POST' });
  }

  setUiQuick(key: 'light' | 'cyc', val: boolean) {
    return this.reqText(`/api/ui?${key}=${val ? 1 : 0}`, { method: 'POST' });
  }

  radioAction(act: 'play' | 'stop' | 'toggle' | 'next' | 'prev' | 'del' | 'reset', idx?: number) {
    const q = idx !== undefined ? `&idx=${idx}` : '';
    return this.reqText(`/api/radio?act=${act}${q}`, { method: 'POST' });
  }

  setVolume(vol: number) {
    return this.reqText(`/api/radio?act=vol&v=${Math.round(vol)}`, { method: 'POST' });
  }

  addRadioStation(name: string, url: string) {
    return this.postJson('/api/radio?act=add', { name, url });
  }

  saveLed(led: LedState) {
    return this.postJson('/api/led', led);
  }

  testLed() {
    return this.reqText('/api/led?test=1', { method: 'POST' });
  }

  saveConfig(cfg: Record<string, unknown>) {
    return this.postJson('/api/config', cfg);
  }

  saveButtons(btns: ButtonsConfig) {
    return this.postJson('/api/buttons', btns);
  }

  saveHourly(hr: HourlyConfig) {
    return this.postJson('/api/hourly', hr);
  }

  testHourly() {
    return this.reqText('/api/hourly?test=1', { method: 'POST' });
  }

  triggerBriefing() {
    return this.reqText('/api/briefing', { method: 'POST' });
  }

  stopAlarm() {
    return this.reqText('/api/alarm/stop', { method: 'POST' });
  }

  snoozeAlarm() {
    return this.reqText('/api/alarm/snooze', { method: 'POST' });
  }

  doAction(cmd: 'refresh' | 'portal' | 'restart') {
    return this.reqText(`/api/action?cmd=${cmd}`, { method: 'POST' });
  }

  addSavedWifi(ssid: string, pass: string) {
    return this.postJson('/api/wifi?act=add', { ssid, pass });
  }

  deleteSavedWifi(idx: number) {
    return this.reqText(`/api/wifi?act=del&idx=${idx}`, { method: 'POST' });
  }

  saveAi(payload: { prov: number; tts: boolean; key?: string; mod: string; voi: string; sys: string }) {
    return this.postJson('/api/ai', payload);
  }

  askAiText(text: string) {
    return this.postJson('/api/ai/ask', { text });
  }

  async uploadAiAudio(uri: string, mime = 'audio/mp4'): Promise<{ ok: boolean; bytes?: number }> {
    const form = new FormData();
    const fileName = mime.includes('wav') ? 'voice.wav' : 'voice.m4a';
    form.append('audio', {
      uri,
      name: fileName,
      type: mime,
    } as unknown as Blob);

    const url = `${this.baseUrl}/api/ai/audio?mime=${encodeURIComponent(mime)}`;
    return await new Promise((resolve, reject) => {
      const xhr = new XMLHttpRequest();
      xhr.open('POST', url);
      xhr.timeout = 15000;
      xhr.onload = () => {
        if (xhr.status >= 200 && xhr.status < 300) {
          try {
            resolve(JSON.parse(xhr.responseText || '{"ok":true}') as { ok: boolean; bytes?: number });
          } catch {
            resolve({ ok: true });
          }
        } else {
          let errMsg = xhr.responseText || `HTTP ${xhr.status}`;
          try {
            const parsed = JSON.parse(xhr.responseText) as { err?: string };
            if (parsed.err) errMsg = parsed.err;
          } catch {
            // keep raw text
          }
          reject(new Error(errMsg));
        }
      };
      xhr.onerror = () => reject(new Error('Ağ yükleme hatası'));
      xhr.ontimeout = () => reject(new Error('Yükleme zaman aşımına uğradı'));
      xhr.send(form);
    });
  }

  async runMicTest(): Promise<{ ok: boolean; chan?: string; peakL?: number; peakR?: number }> {
    const r = await fetchWithTimeout(`${this.baseUrl}/api/mictest`, { method: 'POST' }, 10000);
    const data = (await r.json()) as { ok: boolean; chan?: string; peakL?: number; peakR?: number };
    return data;
  }
}
