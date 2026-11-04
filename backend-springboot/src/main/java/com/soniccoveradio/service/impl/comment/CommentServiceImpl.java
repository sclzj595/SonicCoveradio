package com.soniccoveradio.service.impl.comment;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.soniccoveradio.core.common.exception.BizException;
import com.soniccoveradio.dto.comment.CreateCommentDTO;
import com.soniccoveradio.dto.vo.CommentVO;
import com.soniccoveradio.entity.business.CommentEntity;
import com.soniccoveradio.entity.business.UserEntity;
import com.soniccoveradio.mapper.business.CommentMapper;
import com.soniccoveradio.mapper.business.UserMapper;
import com.soniccoveradio.service.comment.CommentService;
import lombok.RequiredArgsConstructor;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.util.*;
import java.util.stream.Collectors;

@Service
@RequiredArgsConstructor
public class CommentServiceImpl implements CommentService {

    private final CommentMapper commentMapper;
    private final UserMapper userMapper;

    @Override
    @Transactional
    public CommentVO create(CreateCommentDTO dto, Long userId) {
        CommentEntity e = new CommentEntity();
        e.setTargetType(dto.getTargetType());
        e.setTargetId(dto.getTargetId());
        e.setUserId(userId);
        e.setParentId(dto.getParentId());
        e.setContent(dto.getContent());
        e.setLikeCount(0);
        commentMapper.insert(e);
        return toVO(e, userId);
    }

    @Override
    @Transactional
    public void delete(Long commentId, Long userId) {
        CommentEntity e = commentMapper.selectById(commentId);
        if (e == null) throw BizException.of(5001, "评论不存在");
        if (!userId.equals(e.getUserId())) throw BizException.of(5002, "只能删除自己的评论");
        commentMapper.deleteById(commentId);
    }

    @Override
    public List<CommentVO> list(int targetType, Long targetId, int page, int size) {
        int offset = (Math.max(page, 1) - 1) * size;
        int limit = Math.min(Math.max(size, 1), 50);
        // 查询顶级评论
        LambdaQueryWrapper<CommentEntity> w = new LambdaQueryWrapper<>();
        w.eq(CommentEntity::getTargetType, targetType)
                .eq(CommentEntity::getTargetId, targetId)
                .isNull(CommentEntity::getParentId)
                .orderByDesc(CommentEntity::getCreateTime)
                .last("LIMIT " + offset + "," + limit);
        List<CommentEntity> parents = commentMapper.selectList(w);
        if (parents.isEmpty()) return new ArrayList<>();

        // 查子回复：每个父评论预览前 3 条，并单独 count 总回复数
        Set<Long> userIds = parents.stream().map(CommentEntity::getUserId).collect(Collectors.toSet());
        Set<Long> parentIds = parents.stream().map(CommentEntity::getId).collect(Collectors.toSet());
        Map<Long, List<CommentEntity>> replyEntitiesMap = new HashMap<>();
        Map<Long, Long> replyCountMap = new HashMap<>();
        for (Long pid : parentIds) {
            LambdaQueryWrapper<CommentEntity> rw = new LambdaQueryWrapper<>();
            rw.eq(CommentEntity::getTargetType, targetType)
                    .eq(CommentEntity::getTargetId, targetId)
                    .eq(CommentEntity::getParentId, pid)
                    .orderByAsc(CommentEntity::getCreateTime)
                    .last("LIMIT 3");
            List<CommentEntity> replies = commentMapper.selectList(rw);
            replyEntitiesMap.put(pid, replies);
            userIds.addAll(replies.stream().map(CommentEntity::getUserId).collect(Collectors.toSet()));

            LambdaQueryWrapper<CommentEntity> cw = new LambdaQueryWrapper<>();
            cw.eq(CommentEntity::getTargetType, targetType)
                    .eq(CommentEntity::getTargetId, targetId)
                    .eq(CommentEntity::getParentId, pid);
            replyCountMap.put(pid, commentMapper.selectCount(cw));
        }

        Map<Long, UserEntity> userMap = userMapper.selectBatchIds(userIds).stream()
                .collect(Collectors.toMap(UserEntity::getId, u -> u));

        Map<Long, List<CommentVO>> replyMap = new HashMap<>();
        for (Map.Entry<Long, List<CommentEntity>> entry : replyEntitiesMap.entrySet()) {
            List<CommentVO> voList = entry.getValue().stream()
                    .map(r -> toVO(r, userMap))
                    .collect(Collectors.toList());
            replyMap.put(entry.getKey(), voList);
        }

        return parents.stream().map(p -> {
            CommentVO vo = toVO(p, userMap);
            vo.setReplies(replyMap.getOrDefault(p.getId(), new ArrayList<>()));
            vo.setReplyCount(replyCountMap.getOrDefault(p.getId(), 0L));
            return vo;
        }).collect(Collectors.toList());
    }

    @Override
    public void like(Long commentId) {
        int rows = commentMapper.incrementLike(commentId);
        if (rows == 0) throw BizException.of(5001, "评论不存在");
    }

    @Override
    public void unlike(Long commentId) {
        int rows = commentMapper.decrementLike(commentId);
        if (rows == 0) throw BizException.of(5003, "取消失败或点赞数为0");
    }

    @Override
    public long count(int targetType, Long targetId) {
        LambdaQueryWrapper<CommentEntity> w = new LambdaQueryWrapper<>();
        w.eq(CommentEntity::getTargetType, targetType).eq(CommentEntity::getTargetId, targetId);
        return commentMapper.selectCount(w);
    }

    private CommentVO toVO(CommentEntity e, Map<Long, UserEntity> userMap) {
        CommentVO v = new CommentVO();
        v.setId(e.getId()); v.setTargetType(e.getTargetType()); v.setTargetId(e.getTargetId());
        v.setUserId(e.getUserId()); v.setParentId(e.getParentId());
        v.setContent(e.getContent()); v.setLikeCount(e.getLikeCount());
        v.setCreateTime(e.getCreateTime() == null ? null : e.getCreateTime().toString());
        UserEntity u = userMap.get(e.getUserId());
        if (u != null) { v.setNickname(u.getNickname()); v.setAvatar(u.getAvatar()); }
        return v;
    }

    private CommentVO toVO(CommentEntity e, Long userId) {
        Map<Long, UserEntity> map = new HashMap<>();
        UserEntity u = userMapper.selectById(userId);
        if (u != null) map.put(userId, u);
        CommentVO v = toVO(e, map);
        v.setReplies(new ArrayList<>());
        return v;
    }
}
