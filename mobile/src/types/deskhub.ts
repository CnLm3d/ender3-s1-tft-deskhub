export interface RadioStation {
  n: string;
  u: string;
}

export interface RadioState {
  playing: boolean;
  conn: boolean;
  idx: number;
  vol: number;
  name: string;
  title: string;
  status: string;
  stations: RadioStation[];
}

export interface AlarmItem {
  h: number;
  m: number;
  e: boolean;
  r: number; // 0=Her Gün, 1=Hafta İçi, 2=Hafta Sonu
  l: string;
  snd?: number; // 0=Zil, 1=Radyo
  stIdx?: number;
  fade?: boolean;
  brief?: boolean;
}

export interface LedState {
  en: boolean;
  pin: number;
  cnt: number;
  spd: number;
  bri: number;
  mode: number;
  col: string;
}

export interface HourlyConfig {
  en: boolean;
  s: number;
  e: number;
}

export interface ButtonsConfig {
  volUp: number;
  volDn: number;
  ptt: number;
}

export interface WorldCity {
  n: string;
  o: number;
}

export interface MarketState {
  valid: boolean;
  usd: number;
  eur: number;
  gbp: number;
  gram: number;
  ons: number;
}

export interface DeviceState {
  ssid: string;
  wifis?: string[];
  ip: string;
  rssi: number;
  heap: number;
  batEn: boolean;
  batOk: boolean;
  batPct: number;
  batV: number;
  theme: number;
  tjc?: boolean;
  muse?: boolean;
  aiProv?: number;
  aiKeySet?: boolean;
  aiKeyMask?: string;
  aiMod?: string;
  aiVoi?: string;
  aiSys?: string;
  aiTts?: boolean;
  aiSt?: number;
  aiMsg?: string;
  aiQ?: string;
  aiA?: string;
  page: number;
  ringing?: number;
  scrBri?: number;
  light: boolean;
  cyc: boolean;
  otaEn: boolean;
  city: string;
  lat: number;
  lon: number;
  topic: number;
  wxSty: number;
  rot: number;
  nightEn: boolean;
  nightS: number;
  nightE: number;
  buzz: number;
  blPct: number;
  hourly?: HourlyConfig;
  btns?: ButtonsConfig;
  led: LedState;
  radio: RadioState;
  alarms: AlarmItem[];
  world: WorldCity[];
  market: MarketState;
}

export type TrCityTuple = [number, string, number, number];

export const PAGE_ITEMS = [
  { id: 0, label: 'Saat' },
  { id: 1, label: 'Hava' },
  { id: 2, label: 'Piyasa' },
  { id: 3, label: 'Dünya' },
  { id: 4, label: 'Alarm' },
  { id: 5, label: 'Haber' },
  { id: 7, label: 'Radyo' },
  { id: 8, label: 'Menü' },
  { id: 9, label: 'Ayar' },
  { id: 10, label: 'Gece' },
  { id: 11, label: 'AI Sohbet' },
];

export const CLOCK_THEMES = [
  { id: 0, label: 'Yaprak Saat' },
  { id: 1, label: 'Nixie Tüp' },
  { id: 2, label: 'Dijital LED' },
  { id: 5, label: 'Mario' },
  { id: 6, label: 'Tetris' },
];

export const LED_MODES = [
  { id: 0, label: 'Otomatik' },
  { id: 1, label: 'Sabit Renk' },
  { id: 2, label: 'Nefes Alma' },
  { id: 3, label: 'Gökkuşağı' },
  { id: 4, label: 'Akıcı Gökkuşağı' },
  { id: 5, label: 'Renk Süpürme' },
  { id: 6, label: 'Tarayıcı' },
  { id: 7, label: 'Kuyruklu Yıldız' },
  { id: 8, label: 'Tiyatro Işığı' },
  { id: 9, label: 'Ateş 2012' },
  { id: 10, label: 'Parıltı' },
  { id: 11, label: 'Meteor' },
  { id: 12, label: 'Kuzey Işıkları' },
  { id: 13, label: 'Stroboskop' },
  { id: 14, label: 'Radyo VU' },
  { id: 15, label: 'Gece Modu' },
  { id: 16, label: 'Kapalı' },
];

export const NEWS_TOPICS = ['Gündem', 'Teknoloji', 'Ekonomi', 'Bilim', 'Spor'];
export const REPEAT_MODES = ['Her Gün', 'Hafta İçi', 'Hafta Sonu'];

export const MUSE_PIN_OPTIONS = [
  { pin: 255, label: 'Kapalı (255)' },
  { pin: 0, label: 'GPIO 0 (Kart IO0)' },
  { pin: 14, label: 'GPIO 14 (Sağ Header)' },
  { pin: 13, label: 'GPIO 13 (Sağ Header)' },
  { pin: 15, label: 'GPIO 15 (Sol Header)' },
  { pin: 2, label: 'GPIO 2 (Sol Header)' },
  { pin: 27, label: 'GPIO 27 (Sağ • WLED boşsa)' },
];

export const AI_STATUS_LABELS: Record<number, { text: string; tone: 'muted' | 'err' | 'amb' | 'cyan' }> = {
  0: { text: 'Hazır', tone: 'muted' },
  1: { text: 'Dinliyor...', tone: 'err' },
  2: { text: 'Düşünüyor...', tone: 'amb' },
  3: { text: 'Sesli Yanıtlıyor', tone: 'cyan' },
  4: { text: 'Uyarı / Hata', tone: 'err' },
};
