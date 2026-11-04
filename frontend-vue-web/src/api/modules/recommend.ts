import api from '../request'
import type { Song, Playlist } from '@/types'

export function getDailyRecommend(): Promise<{ songs: Song[] }> {
  return api.get('/recommend/daily')
}

export function getWeeklyRecommend(): Promise<{ songs: Song[] }> {
  return api.get('/recommend/daily')
}

export function getHotPlaylists(): Promise<Playlist[]> {
  return api.get('/recommend/home')
}

export function getNewSongs(): Promise<{ songs: Song[] }> {
  return api.get('/recommend/home')
}

export function getSimilarSongs(musicId: string): Promise<{ songs: Song[] }> {
  return api.get('/recommend/similar', { params: { songId: musicId } })
}

export function getHomeFeed(): Promise<{ loggedIn: boolean; sections: Array<{ type: string; title: string; subtitle?: string; songs?: Song[]; playlists?: Playlist[]; rankings?: Array<{ id: number; name: string; cover: string; trackCount: number }> }>; errors: string[] }> {
  return api.get('/recommend/home')
}

export function getToplistDetail(id: string): Promise<{ playlist: Playlist; songs: Song[] }> {
  return api.get('/recommend/toplist/detail', { params: { id } })
}