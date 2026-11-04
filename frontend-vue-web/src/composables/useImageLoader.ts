import { ref, onMounted, onUnmounted } from 'vue'

class LRUCache {
  private max: number
  private map: Map<string, string>

  constructor(maxSize = 200) {
    this.max = maxSize
    this.map = new Map()
  }

  get(key: string): string | undefined {
    if (!this.map.has(key)) return undefined
    const value = this.map.get(key)!
    this.map.delete(key)
    this.map.set(key, value)
    return value
  }

  set(key: string, value: string): void {
    if (this.map.has(key)) {
      this.map.delete(key)
    } else if (this.map.size >= this.max) {
      const first = this.map.keys().next().value
      this.map.delete(first)
    }
    this.map.set(key, value)
  }

  has(key: string): boolean { return this.map.has(key) }
  size(): number { return this.map.size }
}

export const imageCache = new LRUCache(200)

export function preloadImage(url: string): Promise<string> {
  if (!url) return Promise.reject(new Error('empty url'))
  const cached = imageCache.get(url)
  if (cached) return Promise.resolve(cached)

  return new Promise((resolve) => {
    const img = new Image()
    img.crossOrigin = 'anonymous'
    img.onload = () => {
      imageCache.set(url, url)
      resolve(url)
    }
    img.onerror = () => resolve('')
    img.src = url
  })
}

let globalObserver: IntersectionObserver | null = null

function getObserver(): IntersectionObserver {
  if (!globalObserver) {
    globalObserver = new IntersectionObserver(
      (entries) => {
        entries.forEach((entry) => {
          if (!entry.isIntersecting) return
          const el = entry.target as HTMLElement
          const cb = el.__imgLoaderCallback
          if (typeof cb === 'function') {
            cb()
            el.__imgLoaderCallback = null
          }
          globalObserver!.unobserve(el)
        })
      },
      { rootMargin: '200px 0px' }
    )
  }
  return globalObserver
}

interface ImageLoaderResult {
  loaded: ReturnType<typeof ref<boolean>>
  targetRef: ReturnType<typeof ref<HTMLElement | null>>
  start: () => void
}

export function useImageLoader(): ImageLoaderResult {
  const loaded = ref(false)
  const targetRef = ref<HTMLElement | null>(null)

  function start(): void {
    if (!targetRef.value) return
    const el = targetRef.value instanceof Element ? targetRef.value : targetRef.value. || targetRef.value
    if (!(el instanceof Element)) return

    (el as HTMLElement).__imgLoaderCallback = () => { loaded.value = true }
    getObserver().observe(el)
  }

  onMounted(() => { start() })
  onUnmounted(() => {
    if (targetRef.value instanceof Element) {
      getObserver().unobserve(targetRef.value)
    }
  })

  return { loaded, targetRef, start }
}