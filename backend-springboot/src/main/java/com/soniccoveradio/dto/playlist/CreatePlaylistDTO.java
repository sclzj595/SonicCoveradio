package com.soniccoveradio.dto.playlist;

import lombok.Data;

import javax.validation.constraints.NotBlank;
import javax.validation.constraints.Size;

@Data
public class CreatePlaylistDTO {
    @NotBlank(message = "name不能为空")
    @Size(min = 1, max = 128, message = "name长度1-128")
    private String name;
    @Size(max = 512, message = "cover URL长度不能超过512")
    private String cover;
    @Size(max = 512, message = "description长度不能超过512")
    private String description;
}
