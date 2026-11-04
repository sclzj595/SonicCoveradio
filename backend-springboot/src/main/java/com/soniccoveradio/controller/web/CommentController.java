package com.soniccoveradio.controller.web;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.dto.comment.CreateCommentDTO;
import com.soniccoveradio.dto.vo.CommentVO;
import com.soniccoveradio.service.comment.CommentService;
import lombok.RequiredArgsConstructor;
import org.springframework.web.bind.annotation.*;

import javax.validation.Valid;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

@RestController
@RequestMapping("/comment")
@RequiredArgsConstructor
public class CommentController {

    private final CommentService commentService;

    @PostMapping
    public Result<CommentVO> create(@Valid @RequestBody CreateCommentDTO dto,
                                    @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(commentService.create(dto, uid));
    }

    @DeleteMapping("/{id}")
    public Result<Void> delete(@PathVariable Long id,
                               @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        commentService.delete(id, uid);
        return Result.ok(null);
    }

    @GetMapping
    public Result<List<CommentVO>> list(@RequestParam int targetType,
                                        @RequestParam Long targetId,
                                        @RequestParam(defaultValue = "1") int page,
                                        @RequestParam(defaultValue = "20") int size) {
        return Result.ok(commentService.list(targetType, targetId, page, size));
    }

    @PostMapping("/{id}/like")
    public Result<Void> like(@PathVariable Long id) {
        commentService.like(id);
        return Result.ok(null);
    }

    @DeleteMapping("/{id}/like")
    public Result<Void> unlike(@PathVariable Long id) {
        commentService.unlike(id);
        return Result.ok(null);
    }

    @GetMapping("/count")
    public Result<Map<String, Long>> count(@RequestParam int targetType, @RequestParam Long targetId) {
        Map<String, Long> m = new HashMap<>();
        m.put("count", commentService.count(targetType, targetId));
        return Result.ok(m);
    }
}
