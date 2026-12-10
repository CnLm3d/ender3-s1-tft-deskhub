import { useCallback, useEffect, useRef, useState } from 'react';
import {
  AudioQuality,
  IOSOutputFormat,
  RecordingOptions,
  RecordingPresets,
  requestRecordingPermissionsAsync,
  setAudioModeAsync,
  useAudioRecorder,
} from 'expo-audio';
import { DeskHubClient } from '../api/client';

const VOICE_RECORD_OPTIONS: RecordingOptions = {
  ...RecordingPresets.HIGH_QUALITY,
  extension: '.m4a',
  sampleRate: 16000,
  numberOfChannels: 1,
  bitRate: 32000,
  android: {
    outputFormat: 'mpeg4',
    audioEncoder: 'aac',
  },
  ios: {
    extension: '.m4a',
    outputFormat: IOSOutputFormat.MPEG4AAC,
    audioQuality: AudioQuality.LOW,
    linearPCMBitDepth: 16,
    linearPCMIsBigEndian: false,
    linearPCMIsFloat: false,
  },
};

export function useVoiceCommand(
  client: DeskHubClient | null,
  onUploaded?: () => void,
  onToast?: (msg: string) => void,
) {
  const recorder = useAudioRecorder(VOICE_RECORD_OPTIONS);
  const [recording, setRecording] = useState(false);
  const [sending, setSending] = useState(false);
  const [elapsedMs, setElapsedMs] = useState(0);
  const startedAtRef = useRef<number>(0);

  useEffect(() => {
    if (!recording) {
      setElapsedMs(0);
      return;
    }
    const id = setInterval(() => {
      setElapsedMs(Date.now() - startedAtRef.current);
    }, 100);
    return () => clearInterval(id);
  }, [recording]);

  const startRecording = useCallback(async () => {
    if (recording || sending) return;
    if (!client) {
      onToast?.('Önce DeskHub bağlantısı kurun');
      return;
    }
    try {
      const perm = await requestRecordingPermissionsAsync();
      if (!perm.granted) {
        onToast?.('Mikrofon izni verilmedi');
        return;
      }
      await setAudioModeAsync({
        allowsRecording: true,
        playsInSilentMode: true,
      });
      await recorder.prepareToRecordAsync();
      startedAtRef.current = Date.now();
      setRecording(true);
      recorder.record();
    } catch (e) {
      setRecording(false);
      onToast?.(`Kayıt başlatılamadı: ${e instanceof Error ? e.message : 'hata'}`);
    }
  }, [client, onToast, recorder, recording, sending]);

  const stopAndSend = useCallback(async () => {
    if (!recording) return;
    const dur = Date.now() - startedAtRef.current;
    setRecording(false);
    try {
      await recorder.stop();
      await setAudioModeAsync({ allowsRecording: false });
      const uri = recorder.uri;
      if (dur < 350 || !uri) {
        onToast?.('Kayıt çok kısa — basılı tutup konuşun');
        return;
      }
      if (!client) return;
      setSending(true);
      await client.uploadAiAudio(uri, 'audio/mp4');
      onToast?.('Sesli komut ESP32’ye gönderildi!');
      onUploaded?.();
    } catch (e) {
      onToast?.(`Ses gönderilemedi: ${e instanceof Error ? e.message : 'hata'}`);
    } finally {
      setSending(false);
    }
  }, [client, onToast, onUploaded, recorder, recording]);

  return {
    recording,
    sending,
    elapsedMs,
    startRecording,
    stopAndSend,
  };
}
