import { get, post } from "../utils/request";

export interface Comment {
  id: string;
  userId: string;
  username: string;
  avatar?: string;
  content: string;
  createdAt: string;
  likeCount?: number;
  liked?: boolean;
}

export async function getComments(musicId: string | number, page = 1, pageSize = 20): Promise<{ comments: Comment[]; total: number }> {
  return get<{ comments: Comment[]; total: number }>("/comment/list", { musicId, page, pageSize });
}

export async function addComment(musicId: string | number, content: string): Promise<{ id: string }> {
  return post<{ id: string }>("/comment/add", { musicId, content });
}

export async function likeComment(commentId: string): Promise<void> {
  return post<void>(`/comment/${commentId}/like`);
}

export async function deleteComment(commentId: string): Promise<void> {
  return post<void>(`/comment/${commentId}/delete`);
}
