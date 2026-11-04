import { getCurrentInstance } from 'vue'

interface ToastApi {
  show: (msg: string, type?: 'info' | 'success' | 'error', duration?: number) => void
  info: (msg: string, duration?: number) => void
  success: (msg: string, duration?: number) => void
  error: (msg: string, duration?: number) => void
}

declare global {
  interface Window {
    toast?: (msg: string, type?: 'info' | 'success' | 'error', duration?: number) => void
  }
}

export function useToast(): ToastApi {
  const instance = getCurrentInstance()
  const globalToast = instance?.proxy?.toast || window?.toast

  function show(msg: string, type: 'info' | 'success' | 'error' = 'info', duration?: number): void {
    if (!globalToast) {
      console.warn('[Toast] toast not mounted')
      return
    }
    globalToast(msg, type, duration)
  }

  function info(msg: string, duration?: number): void   { show(msg, 'info', duration) }
  function success(msg: string, duration?: number): void { show(msg, 'success', duration) }
  function error(msg: string, duration?: number): void   { show(msg, 'error', duration) }

  return { show, info, success, error }
}