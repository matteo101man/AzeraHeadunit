import { NativeModule, requireOptionalNativeModule } from 'expo-modules-core';
export type UsbStatus = { status: string; listening: boolean; requests: number };
type UsbEvents = { onStatus: (event: UsbStatus) => void };
declare class AzeraUsbNative extends NativeModule<UsbEvents> {
  start(text: string): Promise<UsbStatus>;
  stop(): Promise<UsbStatus>;
  getStatus(): Promise<UsbStatus>;
}
export default requireOptionalNativeModule<AzeraUsbNative>('AzeraUsb');
