"""Presentable video fixture through the unchanged paired USB audio pipeline."""
import usb_session_vectors
from usb_audio_native_vectors import create as original
from phone_preview_vectors import create as dashboard

def create(share,rtsp_oracle,plist_oracle):
 saved=usb_session_vectors.create_video
 try:
  usb_session_vectors.create_video=dashboard
  return original(share,rtsp_oracle,plist_oracle)
 finally:usb_session_vectors.create_video=saved
