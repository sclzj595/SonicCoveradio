import { reactive, computed } from "vue";
import type { Song } from "../types";
import { get, post, del } from "../utils/request";

interface LikesState {
  songs: Song[];
  isLoading: boolean;
  error: string | null;
}

const state = reactive<LikesState>({
  songs: [],
  isLoading: false,
  error: null,
});

export const likesStore = {
  state,
  count: computed(() => state.songs.length),

  async fetchLikes() {
    state.isLoading = true;
    state.error = null;
    try {
      state.songs = await get<Song[]>("/likes/list");
    } catch (error) {
      state.error = (error as Error).message;
    } finally {
      state.isLoading = false;
    }
  },

  async addLike(song: Song) {
    try {
      const result = await post<{ success: boolean }>("/likes/add", {
        musicId: song.musicId,
        sourceId: song.sourceId,
        name: song.name,
        artist: song.artist,
        album: song.album,
        cover: song.cover,
      });
      if (result.success) {
        state.songs.push(song);
      }
      return result.success;
    } catch (error) {
      console.error("Add like error:", error);
      return false;
    }
  },

  async removeLike(musicId: string) {
    try {
      await del<void>(`/likes/remove/${musicId}`);
      const index = state.songs.findIndex((s) => String(s.musicId) === musicId);
      if (index !== -1) {
        state.songs.splice(index, 1);
      }
      return true;
    } catch (error) {
      console.error("Remove like error:", error);
      return false;
    }
  },

  isLiked(musicId: string | number): boolean {
    return state.songs.some((s) => String(s.musicId) === String(musicId));
  },

  toggleLike(song: Song) {
    const musicId = String(song.musicId);
    if (this.isLiked(musicId)) {
      return this.removeLike(musicId);
    } else {
      return this.addLike(song);
    }
  },

  clear() {
    state.songs = [];
  },
};
