package com.soniccoveradio.entity.netease;

import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 用户导入记录表实体（对应 sql/netease_extend.sql 中的 user_import_record 表）
 *
 * <p>{@code source} 字段：
 * <ul>
 *   <li>{@code link} —— 手动链接导入</li>
 *   <li>{@code netease} —— 网易云账号同步导入</li>
 * </ul>
 */
@Data
@TableName("user_import_record")
public class UserImportRecordEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private Long userId;

    /** link / netease */
    private String source;

    /** 链接 URL 或 网易云歌单 ID */
    private String sourceRef;

    private Long targetPlaylistId;

    private Integer total;

    private Integer successCount;

    private Integer failedCount;

    /** 歌单同步失败数（网易云同步场景，与 failedCount 维度区分） */
    private Integer failedPlaylistCount;

    /** 曲目同步失败数（网易云同步场景，与 failedCount 维度区分） */
    private Integer failedTrackCount;

    /** pending / running / success / failed */
    private String status;

    private String errorMsg;

    private LocalDateTime startTime;

    private LocalDateTime finishTime;

    private LocalDateTime createTime;
}
