import { get, post, put, del } from "../utils/request";
import type { Playlist, Song } from "../types";

export async function getPlaylists(page = 1, pageSize = 20): Promise<Playlist[]> {
  return get<Playlist[]>("/playlist", { page, pageSize });
}

export async function getPlaylistDetail(id: string): Promise<{ playlist: Playlist; songs: Song[] }> {
  return get<{ playlist: Playlist; songs: Song[] }>(`/playlist/${id}`);
}

export async function createPlaylist(name: string, description?: string): Promise<Playlist> {
  return post<Playlist>("/playlist", { name, description });
}

export async function updatePlaylist(id: string, name?: string, description?: string): Promise<Playlist> {
  return put<Playlist>(`/playlist/${id}`, { name, description });
}

export async function deletePlaylist(id: string): Promise<void> {
  return del<void>(`/playlist/${id}`);
}

export async function addSongToPlaylist(playlistId: string, musicId: string): Promise<void> {
  return post<void>(`/playlist/${playlistId}/tracks/${musicId}`, {});
}

export async function removeSongFromPlaylist(playlistId: string, musicId: string): Promise<void> {
  return del<void>(`/playlist/${playlistId}/tracks/${musicId}`);
}
