package com.soniccoveradio.core.common.util;

import com.google.zxing.BarcodeFormat;
import com.google.zxing.EncodeHintType;
import com.google.zxing.WriterException;
import com.google.zxing.client.j2se.MatrixToImageWriter;
import com.google.zxing.common.BitMatrix;
import com.google.zxing.qrcode.QRCodeWriter;
import com.google.zxing.qrcode.decoder.ErrorCorrectionLevel;
import lombok.extern.slf4j.Slf4j;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.util.Base64;
import java.util.HashMap;
import java.util.Map;

/**
 * ZXing 二维码生成工具（SpringBoot 端自建，不依赖 Node 中间层生成）
 *
 * <p>生成 Base64 编码的 PNG 二维码图片，前端可直接渲染为 &lt;img src="..." /&gt;。
 */
@Slf4j
public final class QrCodeUtil {

    private static final int WIDTH = 180;
    private static final int HEIGHT = 180;
    private static final String FORMAT = "png";

    private QrCodeUtil() {}

    /**
     * 根据文本内容生成二维码，返回 Base64 Data URI
     *
     * @param content 二维码内容（如 Netease unikey 对应的扫码 URL）
     * @return Base64 Data URI 字符串，如 "data:image/png;base64,iVBOR..."
     */
    public static String generateBase64Qr(String content) {
        try {
            Map<EncodeHintType, Object> hints = new HashMap<>(3);
            hints.put(EncodeHintType.ERROR_CORRECTION, ErrorCorrectionLevel.L);
            hints.put(EncodeHintType.CHARACTER_SET, "UTF-8");
            hints.put(EncodeHintType.MARGIN, 2);

            QRCodeWriter qrWriter = new QRCodeWriter();
            BitMatrix matrix = qrWriter.encode(content, BarcodeFormat.QR_CODE, WIDTH, HEIGHT, hints);
            ByteArrayOutputStream bos = new ByteArrayOutputStream();
            MatrixToImageWriter.writeToStream(matrix, FORMAT, bos);
            String base64 = Base64.getEncoder().encodeToString(bos.toByteArray());
            bos.close();
            return "data:image/" + FORMAT + ";base64," + base64;
        } catch (WriterException | IOException e) {
            log.error("[QrCodeUtil] generate failed", e);
            return null;
        }
    }
}
