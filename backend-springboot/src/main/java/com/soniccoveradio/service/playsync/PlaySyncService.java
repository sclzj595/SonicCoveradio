package com.soniccoveradio.service.playsync;

import com.soniccoveradio.dto.playsync.PushResult;
import com.soniccoveradio.dto.playsync.PushStateDTO;
import com.soniccoveradio.dto.vo.DeviceVO;
import com.soniccoveradio.dto.vo.PlaySyncStateVO;

import java.util.List;

public interface PlaySyncService {

    PushResult push(Long userId, PushStateDTO dto);

    PlaySyncStateVO poll(Long userId);

    PlaySyncStateVO resume(Long userId, String excludeDeviceId);

    List<DeviceVO> listDevices(Long userId);
}
