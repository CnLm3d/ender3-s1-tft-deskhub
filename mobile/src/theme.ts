import { StyleSheet } from 'react-native';

export const PALETTE = {
  dark: {
    bg: '#0b0e14',
    card: '#141821',
    input: '#0d1118',
    border: '#283040',
    accent: '#3893ff',
    amber: '#ffa400',
    ok: '#2dd264',
    err: '#fa3e3e',
    gold: '#f2c448',
    cyan: '#22d3ee',
    text: '#f5f7fa',
    muted: '#8e95a2',
    onAccent: '#ffffff',
  },
  light: {
    bg: '#e4ebf2',
    card: '#ffffff',
    input: '#eef3f8',
    border: '#9fb0c4',
    accent: '#0b5ed7',
    amber: '#c46a00',
    ok: '#0e8a38',
    err: '#c91c1c',
    gold: '#9a6b00',
    cyan: '#0891b2',
    text: '#081421',
    muted: '#4a596b',
    onAccent: '#ffffff',
  },
};

export type ThemeColors = typeof PALETTE.dark;

export function getPalette(isLight: boolean): ThemeColors {
  return isLight ? PALETTE.light : PALETTE.dark;
}

export const sharedStyles = StyleSheet.create({
  card: {
    borderRadius: 14,
    borderWidth: 1,
    padding: 14,
    marginBottom: 12,
  },
  sectionTitle: {
    fontSize: 15,
    fontWeight: '700',
    marginBottom: 10,
  },
  label: {
    fontSize: 12,
    fontWeight: '600',
    marginBottom: 4,
    marginTop: 8,
  },
  row: {
    flexDirection: 'row',
    alignItems: 'center',
    gap: 8,
  },
  wrapRow: {
    flexDirection: 'row',
    flexWrap: 'wrap',
    gap: 8,
  },
  input: {
    borderWidth: 1,
    borderRadius: 10,
    paddingHorizontal: 12,
    paddingVertical: 10,
    fontSize: 14,
  },
  btn: {
    borderRadius: 10,
    paddingHorizontal: 14,
    paddingVertical: 11,
    alignItems: 'center',
    justifyContent: 'center',
  },
  btnText: {
    fontSize: 13,
    fontWeight: '700',
    color: '#ffffff',
  },
  chip: {
    borderWidth: 1,
    borderRadius: 10,
    paddingHorizontal: 12,
    paddingVertical: 8,
  },
});
