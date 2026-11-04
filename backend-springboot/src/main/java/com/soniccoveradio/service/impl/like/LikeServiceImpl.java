package com.soniccoveradio.service.impl.like;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.extension.plugins.pagination.Page;
import com.soniccoveradio.core.common.exception.BizException;
import com.soniccoveradio.dto.vo.LikeVO;
import com.soniccoveradio.dto.vo.SearchPageVO;
import com.soniccoveradio.entity.business.MusicEntity;
import com.soniccoveradio.entity.business.UserLikeEntity;
import com.soniccoveradio.mapper.business.MusicMapper;
import com.soniccoveradio.mapper.business.UserLikeMapper;
import com.soniccoveradio.service.like.LikeService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.dao.DuplicateKeyException;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.util.*;
import java.util.stream.Collectors;

@Slf4j
@Service
@RequiredArgsConstructor
public class LikeServiceImpl implements LikeService {

    private final UserLikeMapper userLikeMapper;
    private final MusicMapper musicMapper;

    @Override
    @Transactional
    public void like(Long userId, Long musicId) {
        if (musicMapper.selectById(musicId) == null) throw BizException.of(2001, "歌曲不存在");
        // C-2 修复：直接 insert，依赖唯一键 uk_user_music 保证幂等
        UserLikeEntity e = new UserLikeEntity();
        e.setUserId(userId); e.setMusicId(musicId);
        try {
            userLikeMapper.insert(e);
        } catch (DuplicateKeyException ex) {
            // 已点赞，幂等返回
            log.debug("[Like] duplicate like ignored userId={} musicId={}", userId, musicId);
        }
    }

    @Override
    @Transactional
    public void unlike(Long userId, Long musicId) {
        LambdaQueryWrapper<UserLikeEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserLikeEntity::getUserId, userId).eq(UserLikeEntity::getMusicId, musicId);
        userLikeMapper.delete(w);
    }

    @Override
    public boolean isLiked(Long userId, Long musicId) {
        LambdaQueryWrapper<UserLikeEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserLikeEntity::getUserId, userId).eq(UserLikeEntity::getMusicId, musicId);
        return userLikeMapper.selectOne(w) != null;
    }

    @Override
    public SearchPageVO list(Long userId, int page, int size) {
        int p = Math.max(page, 1);
        int s = Math.min(Math.max(size, 1), 50);
        Page<UserLikeEntity> pg = new Page<>(p, s);
        LambdaQueryWrapper<UserLikeEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserLikeEntity::getUserId, userId).orderByDesc(UserLikeEntity::getCreateTime);
        Page<UserLikeEntity> result = userLikeMapper.selectPage(pg, w);

        List<LikeVO> vos = new ArrayList<>();
        if (!result.getRecords().isEmpty()) {
            Set<Long> ids = result.getRecords().stream().map(UserLikeEntity::getMusicId).collect(Collectors.toSet());
            Map<Long, MusicEntity> map = musicMapper.selectBatchIds(ids).stream()
                    .collect(Collectors.toMap(MusicEntity::getId, m -> m));
            for (UserLikeEntity like : result.getRecords()) {
                MusicEntity m = map.get(like.getMusicId());
                if (m == null) continue;
                LikeVO vo = new LikeVO();
                vo.setMusicId(m.getId()); vo.setName(m.getName()); vo.setArtist(m.getArtist());
                vo.setAlbum(m.getAlbum()); vo.setCover(m.getCover()); vo.setDuration(m.getDuration());
                vo.setSource(m.getSource()); vo.setSourceId(m.getSourceId());
                vo.setIsLiked(true); vo.setCreateTime(like.getCreateTime() == null ? null : like.getCreateTime().toString());
                vos.add(vo);
            }
        }
        SearchPageVO sv = new SearchPageVO();
        sv.setTotal(result.getTotal()); sv.setPage(p); sv.setSize(s);
        sv.setList(new ArrayList<>(vos));
        return sv;
    }
}
