import api from '../request'
import type { User } from '@/types'

export interface LoginData {
  username: string
  password: string
}

export interface RegisterData {
  username: string
  password: string
  email?: string
}

export interface LoginResponse {
  accessToken: string
  refreshToken: string
  userId: number
  username: string
  nickname?: string
  avatar?: string
}

export function register(data: RegisterData): Promise<User> {
  return api.post('/auth/register', data)
}

export function login(data: LoginData): Promise<LoginResponse> {
  return api.post('/auth/login', data)
}

export function refreshToken(refreshToken: string): Promise<LoginResponse> {
  return api.post('/auth/refresh', { refreshToken })
}

export function getProfile(): Promise<User> {
  return api.get('/auth/profile')
}