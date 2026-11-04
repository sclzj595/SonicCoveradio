package com.soniccoveradio.service.playlist;

import com.soniccoveradio.dto.playlist.CreatePlaylistDTO;
import com.soniccoveradio.dto.vo.PlaylistDetailVO;
import com.soniccoveradio.dto.vo.PlaylistVO;

import java.util.List;

public interface PlaylistService {
    PlaylistVO create(Long userId, CreatePlaylistDTO dto);
    PlaylistVO update(Long playlistId, Long userId, String name, String cover, String description);
    void delete(Long playlistId, Long userId);
    PlaylistDetailVO detail(Long playlistId);
    List<PlaylistVO> list(Long userId);
    void addTrack(Long playlistId, Long userId, Long musicId);
    void removeTrack(Long playlistId, Long userId, Long musicId);
    void reorderTracks(Long playlistId, Long userId, List<Long> trackIds);
}
