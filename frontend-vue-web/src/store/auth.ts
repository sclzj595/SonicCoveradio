import axios from 'axios'
import { defineStore } from 'pinia'
import { ref, computed } from 'vue'
import { login as loginApi, register as registerApi, getProfile } from '@/api/modules/auth'
import type { User, LoginData, RegisterData, LoginResponse } from '@/api/modules/auth'

export const useAuthStore = defineStore('auth', () => {
  const accessToken = ref(localStorage.getItem('accessToken') || '')
  const refreshToken = ref(localStorage.getItem('refreshToken') || '')
  const user = ref<User | null>(null)
  const isRefreshing = ref(false)
  let refreshQueue: Array<(ok: boolean) => void> = []

  const isLoggedIn = computed(() => !!accessToken.value)

  function persist(token: string, refresh: string, userId?: number): void {
    accessToken.value = token
    refreshToken.value = refresh
    localStorage.setItem('accessToken', token)
    localStorage.setItem('refreshToken', refresh)
    if (userId != null) {
      localStorage.setItem('userId', String(userId))
    }
  }

  async function login(dto: LoginData): Promise<void> {
    const data = await loginApi(dto)
    persist(data.accessToken, data.refreshToken, data.userId)
    user.value = { id: String(data.userId), username: data.username, nickname: data.nickname, avatar: data.avatar }
  }

  async function register(dto: RegisterData): Promise<void> {
    const data = await registerApi(dto)
    persist(data.accessToken, data.refreshToken, data.userId)
    user.value = { id: String(data.userId), username: data.username, nickname: data.nickname, avatar: data.avatar }
  }

  async function fetchProfile(): Promise<void> {
    if (!accessToken.value) return
    try {
      const data = await getProfile()
      user.value = data
    } catch {
    }
  }

  async function tryRefreshToken(): Promise<boolean> {
    if (!refreshToken.value) return false
    if (isRefreshing.value) {
      return new Promise(resolve => refreshQueue.push(resolve))
    }
    isRefreshing.value = true
    try {
      const { data } = await axios.post('/api/auth/refresh', { refreshToken: refreshToken.value })
      const newToken = data.data?.accessToken || data.accessToken
      if (newToken) {
        accessToken.value = newToken
        localStorage.setItem('accessToken', newToken)
        refreshQueue.forEach(resolve => resolve(true))
        return true
      }
      return false
    } catch {
      refreshQueue.forEach(resolve => resolve(false))
      return false
    } finally {
      refreshQueue = []
      isRefreshing.value = false
    }
  }

  function logout(): void {
    accessToken.value = ''
    refreshToken.value = ''
    user.value = null
    isRefreshing.value = false
    refreshQueue = []
    localStorage.removeItem('accessToken')
    localStorage.removeItem('refreshToken')
    localStorage.removeItem('userId')
  }

  return { accessToken, refreshToken, user, isLoggedIn, login, register, fetchProfile, logout, tryRefreshToken, isRefreshing }
})