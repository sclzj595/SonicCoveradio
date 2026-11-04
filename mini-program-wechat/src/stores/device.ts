import { reactive } from "vue";
import type { DeviceInfo, SyncState, Song } from "../types";
import { get, post } from "../utils/request";

interface DeviceState {
  devices: DeviceInfo[];
  currentDeviceId: string;
  currentDeviceName: string;
  lastSyncTime: number;
}

const state = reactive<DeviceState>({
  devices: [],
  currentDeviceId: "",
  currentDeviceName: "微信小程序",
  lastSyncTime: 0,
});

export const deviceStore = {
  state,

  async fetchDevices() {
    try {
      state.devices = await get<DeviceInfo[]>("/device/list");
    } catch (error) {
      console.error("Fetch devices error:", error);
    }
  },

  async syncState(song: Song, isPlaying: boolean, positionMs: number, durationMs: number, playMode: string) {
    try {
      const syncData: Omit<SyncState, "clientTimestamp" | "deviceId" | "deviceName"> = {
        musicId: String(song.musicId || ""),
        positionMs,
        durationMs,
        isPlaying,
        playMode,
        musicName: song.name,
        artist: song.artist,
        coverUrl: song.cover || song.coverUrl,
      };

      await post<void>("/sync/state", {
        ...syncData,
        deviceId: state.currentDeviceId || "miniprogram",
        deviceName: state.currentDeviceName,
        clientTimestamp: Date.now(),
      });
      state.lastSyncTime = Date.now();
    } catch (error) {
      console.error("Sync state error:", error);
    }
  },

  async fetchRemoteState(): Promise<SyncState | null> {
    try {
      const result = await get<SyncState>("/sync/state/current");
      return result;
    } catch (error) {
      console.error("Fetch remote state error:", error);
      return null;
    }
  },

  setCurrentDevice(id: string, name: string) {
    state.currentDeviceId = id;
    state.currentDeviceName = name;
  },

  init() {
    const savedDeviceId = uni.getStorageSync("deviceId");
    if (savedDeviceId) {
      state.currentDeviceId = savedDeviceId;
    }
    const savedDeviceName = uni.getStorageSync("deviceName");
    if (savedDeviceName) {
      state.currentDeviceName = savedDeviceName;
    }
  },

  saveDevice() {
    if (state.currentDeviceId) {
      uni.setStorageSync("deviceId", state.currentDeviceId);
      uni.setStorageSync("deviceName", state.currentDeviceName);
    }
  },
};
