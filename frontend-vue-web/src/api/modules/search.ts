import api from '../request'
import type { SearchResult } from '@/types'

export interface SearchParams {
  keywords: string
  page?: number
  pageSize?: number
  type?: 'song' | 'playlist'
}

export function search(params: SearchParams): Promise<SearchResult> {
  return api.get('/search', { params })
}

export function getHotSearch(): Promise<Array<{ keyword: string; count: number }>> {
  return api.get('/search/hot')
}

export function getSuggestions(keywords: string): Promise<{ suggestions: string[] }> {
  return api.get('/search/suggest', { params: { keywords } })
}

export function getSearchHistory(limit = 30): Promise<{ history: string[] }> {
  return api.get('/search/history', { params: { limit } })
}

export function saveSearchHistory(keyword: string): Promise<void> {
  return api.post('/search/history', { keyword })
}

export function clearSearchHistory(): Promise<void> {
  return api.delete('/search/history')
}

export function deleteSearchHistory(keyword: string): Promise<void> {
  return api.delete('/search/history/' + encodeURIComponent(keyword))
}