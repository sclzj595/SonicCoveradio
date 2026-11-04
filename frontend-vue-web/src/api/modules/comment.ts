import api from '../request'

export interface Comment {
  id: string
  content: string
  username: string
  avatar?: string
  createdAt: string
  likes?: number
}

export function getComments(musicId: string, params?: { page?: number; pageSize?: number }): Promise<{ comments: Comment[]; total: number }> {
  return api.get(/comment/, { params })
}

export function addComment(musicId: string, content: string): Promise<Comment> {
  return api.post('/comment', { musicId, content })
}

export function likeComment(commentId: string): Promise<void> {
  return api.post(/comment//like)
}

export function deleteComment(commentId: string): Promise<void> {
  return api.delete(/comment/)
}