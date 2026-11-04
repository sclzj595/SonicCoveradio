import { reactive } from "vue";
import type { Song } from "../types";
import { get, post, del } from "../utils/request";

interface HistoryState {
  songs: Song[];
  isLoading: boolean;
}

const state = reactive<HistoryState>({
  songs: [],
  isLoading: false,
});

export const historyStore = {
  state,

  async fetchHistory() {
    state.isLoading = true;
    try {
      state.songs = await get<Song[]>("/history/list");
    } catch (error) {
      console.error("Fetch history error:", error);
    } finally {
      state.isLoading = false;
    }
  },

  async addHistory(song: Song) {
    try {
      await post<void>("/history/add", {
        musicId: song.musicId,
        sourceId: song.sourceId,
        name: song.name,
        artist: song.artist,
        album: song.album,
        cover: song.cover,
      });
    } catch (error) {
      console.error("Add history error:", error);
    }
  },

  async removeHistory(musicId: string) {
    try {
      await del<void>(`/history/remove/${musicId}`);
      const index = state.songs.findIndex((s) => String(s.musicId) === musicId);
      if (index !== -1) {
        state.songs.splice(index, 1);
      }
    } catch (error) {
      console.error("Remove history error:", error);
    }
  },

  async clearHistory() {
    try {
      await del<void>("/history/clear");
      state.songs = [];
    } catch (error) {
      console.error("Clear history error:", error);
    }
  },

  isInHistory(musicId: string | number): boolean {
    return state.songs.some((s) => String(s.musicId) === String(musicId));
  },

  clear() {
    state.songs = [];
  },
};
