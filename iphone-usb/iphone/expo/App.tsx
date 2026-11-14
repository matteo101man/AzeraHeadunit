import React, { useEffect, useState } from 'react';
import { AppState, ScrollView, Text, TextInput, Pressable, StyleSheet, View } from 'react-native';
import { StatusBar } from 'expo-status-bar';
import Usb, { UsbStatus } from './modules/azera-usb';

export default function App() {
  const [reply, setReply] = useState('Hello from iPhone 13');
  const [state, setState] = useState<UsbStatus>({ status: Usb ? 'Ready. Start the USB listener.' : 'Expo Go preview: the native USB listener is unavailable. Install the Azera EAS build.', listening: false, requests: 0 });
  const [busy, setBusy] = useState(false);
  const bytes = Array.from(reply).reduce((sum, ch) => { const cp = ch.codePointAt(0)!; return sum + (cp < 128 ? 1 : cp < 2048 ? 2 : cp < 65536 ? 3 : 4); }, 0);
  useEffect(() => {
    const subscription = Usb?.addListener('onStatus', setState);
    Usb?.getStatus().then(setState).catch(() => {});
    const lifecycle = AppState.addEventListener('change', next => { if (next !== 'active') Usb?.stop().then(setState).catch(() => {}); });
    return () => { subscription?.remove(); lifecycle.remove(); Usb?.stop().catch(() => {}); };
  }, []);
  async function toggle() {
    if (!Usb || busy) return;
    setBusy(true);
    try { setState(state.listening ? await Usb.stop() : await Usb.start(reply)); }
    catch (error) { setState(s => ({ ...s, status: String(error) })); }
    finally { setBusy(false); }
  }
  return <ScrollView contentContainerStyle={styles.page} keyboardShouldPersistTaps="handled">
    <StatusBar style="dark" />
    <Text style={styles.brand}>G Market</Text>
    <Text style={styles.title}>Azera USB companion</Text>
    <View style={styles.card}><Text style={styles.heading}>{state.listening ? 'Listening for your Azera' : 'Connection setup'}</Text><Text style={styles.body}>{state.status}</Text><Text style={styles.body}>Replies sent: {state.requests}</Text></View>
    <View style={styles.card}><Text style={styles.heading}>Text for the factory screen</Text><TextInput style={styles.input} multiline value={reply} onChangeText={setReply} editable={!state.listening} accessibilityLabel="Reply text" /><Text style={styles.body}>{bytes}/192 UTF-8 bytes</Text></View>
    <Pressable style={[styles.button, (!Usb || busy || bytes > 192) && styles.disabled]} disabled={!Usb || busy || bytes > 192} onPress={toggle}><Text style={styles.heading}>{busy ? 'Please wait...' : state.listening ? 'Stop listener' : 'Start USB listener'}</Text></Pressable>
    <Text style={styles.body}>Keep this app open and your iPhone unlocked. Start listening before connecting to the car. A listener alone does not confirm delivery: the Hyundai screen must show your reply.</Text>
    <Text style={styles.body}>The preview build contains its own app code and can run without the PC or Metro. Background operation and screen mirroring are not included in this test.</Text>
  </ScrollView>;
}
const styles = StyleSheet.create({
  page: { flexGrow: 1, backgroundColor: '#b1cccf', padding: 24, paddingTop: 64, gap: 18 },
  brand: { fontSize: 34, fontWeight: '700', color: '#1d3d63' }, title: { fontSize: 24, color: '#1d3d63' },
  card: { backgroundColor: '#e3fffb', borderRadius: 20, borderWidth: 2, borderColor: '#4875ab', padding: 18, gap: 12 },
  heading: { fontSize: 20, fontWeight: '600', color: '#1d3d63' }, body: { fontSize: 16, lineHeight: 24, color: '#1d3d63' },
  input: { minHeight: 110, backgroundColor: '#fffde6', borderRadius: 12, padding: 14, fontSize: 20, color: '#1d3d63' },
  button: { backgroundColor: '#d8f3f9', borderRadius: 18, borderWidth: 2, borderColor: '#4875ab', padding: 22, alignItems: 'center' }, disabled: { opacity: 0.5 },
});
