import axios from 'axios'
import type { AxiosInstance, AxiosRequestConfig, AxiosResponse } from 'axios'
import { useAuthStore } from '@/store/auth'
import type { ApiResponse } from '@/types'

const api: AxiosInstance = axios.create({
  baseURL: import.meta.env.VITE_API_BASE_URL || '/api',
  timeout: 15000,
  headers: { 'Content-Type': 'application/json' }
})

api.interceptors.request.use(
  (config: AxiosRequestConfig) => {
    const token = localStorage.getItem('accessToken')
    if (token) {
      config.headers = config.headers || {}
      config.headers.Authorization = `Bearer ${token}`
    }
    config.headers = config.headers || {}
    config.headers['Terminal-Type'] = 'web'
    
    const userId = localStorage.getItem('userId')
    if (userId) {
      config.headers['X-Platform-User-Id'] = userId
    }
    
    return config
  },
  (err) => Promise.reject(err)
)

api.interceptors.response.use(
  (resp: AxiosResponse<ApiResponse>) => {
    const { code, msg, data } = resp.data || {}
    if (code !== 200) {
      const err = new Error(msg || '请求失败')
      err.code = code
      return Promise.reject(err)
    }
    return data
  },
  async (err) => {
    const status = err.response?.status
    if (status === 401 && !err.config._retry) {
      err.config._retry = true
      const auth = useAuthStore()
      const ok = await auth.tryRefreshToken()
      if (ok) {
        const newToken = localStorage.getItem('accessToken')
        err.config.headers = err.config.headers || {}
        err.config.headers.Authorization = `Bearer ${newToken}`
        return api(err.config)
      }
      auth.logout()
      if (!window.location.pathname.startsWith('/login')) {
        window.location.replace('/login')
      }
      return Promise.reject(err)
    }
    if (status === 401 && err.config._retry) {
      const auth = useAuthStore()
      auth.logout()
      if (!window.location.pathname.startsWith('/login')) {
        window.location.replace('/login')
      }
      return Promise.reject(err)
    }
    return Promise.reject(err)
  }
)

export default api