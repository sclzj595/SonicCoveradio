import api from '../request'
import type { Playlist, Song } from '@/types'

export interface CreatePlaylistData {
  name: string
  description?: string
}

export function createPlaylist(data: CreatePlaylistData): Promise<Playlist> {
  return api.post('/playlist', data)
}

export function updatePlaylist(id: string, params: Partial<CreatePlaylistData>): Promise<Playlist> {
  return api.put('/playlist/' + id, null, { params })
}

export function deletePlaylist(id: string): Promise<void> {
  return api.delete('/playlist/' + id)
}

export function getPlaylistDetail(id: string): Promise<{ playlist: Playlist; songs: Song[] }> {
  return api.get('/playlist/' + id)
}

export function getPlaylists(): Promise<Playlist[]> {
  return api.get('/playlist')
}

export function addTrack(playlistId: string, musicId: string): Promise<void> {
  return api.post('/playlist/' + playlistId + '/tracks/' + musicId)
}

export function removeTrack(playlistId: string, musicId: string): Promise<void> {
  return api.delete('/playlist/' + playlistId + '/tracks/' + musicId)
}