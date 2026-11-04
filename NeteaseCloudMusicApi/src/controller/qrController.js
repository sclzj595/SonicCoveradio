// ============================================================
// Controller: 网易云扫码登录二维码
//   POST /qr/key           生成 unikey（不需要 platformUserId）
//   GET  /qr/create        生成二维码图片（不需要 platformUserId）
//   GET  /qr/check         轮询扫码状态
//   完整流程 ≤ 400ms（需求 1.3.5）
// ============================================================

const express = require('express');
const netease = require('../api/netease');
const qrStore = require('../session/qrStore');
const cookieStore = require('../session/cookieStore');
const { ok, fail, CODE } = require('../util/response');
const log = require('../util/logger').of('ctrl:qr');

const router = express.Router();

/**
 * POST /qr/key
 *   body: { platformUserId }
 *   生成二维码 unikey，绑定到 platformUserId 存 Redis
 */
router.post('/key', async (req, res, next) => {
  try {
    const platformUserId = req.body && req.body.platformUserId;
    if (!platformUserId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing platformUserId in body'));
    }
    const unikey = await netease.createQrKey();
    await qrStore.save(platformUserId, { unikey });
    res.json(ok({ unikey, platformUserId }));
  } catch (err) {
    log.error({ err: err.message }, 'qr/key failed');
    next(err);
  }
});

/**
 * GET /qr/create?platformUserId=xxx
 *   生成二维码图片，返回 qrUrl + qrImg（base64）
 *   - 如果已存 unikey 且状态为 801/802（未过期），则复用
 *   - 如果状态 ≥800（已过期/已完成）或无 key，则重新生成
 *   - status: 801=等待扫码, 802=已扫待确认, 800=过期, 803=授权成功
 */
router.get('/create', async (req, res, next) => {
  try {
    const platformUserId = req.query.platformUserId;
    if (!platformUserId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing platformUserId in query'));
    }
    let existing = await qrStore.load(platformUserId);
    let unikey = existing && existing.unikey;

    // 只有状态为 801/802（未过期、未完成）时才复用旧 key
    const reusable = existing && (existing.status === '801' || existing.status === '802');

    if (reusable && unikey) {
      log.info({ platformUserId, unikey }, 'qr reuse existing unikey');
    } else {
      // 生成全新 unikey
      unikey = await netease.createQrKey();
      await qrStore.save(platformUserId, { unikey });
      log.info({ platformUserId, unikey }, 'qr created new unikey');
    }
    const { qrUrl, qrImg } = await netease.createQrImage(unikey);
    await qrStore.patch(platformUserId, { status: '801' });
    res.json(ok({ unikey, qrUrl, qrImg }));
  } catch (err) {
    log.error({ err: err.message }, 'qr/create failed');
    next(err);
  }
});

/**
 * GET /qr/check?platformUserId=xxx
 *   轮询扫码状态
 *   返回:
 *     code 801 等待扫码 / 802 已扫待确认 / 803 授权成功 / 800 过期
 *     803 时把 cookie 加密存 Redis，返回绑定信息
 */
router.get('/check', async (req, res, next) => {
  try {
    const platformUserId = req.query.platformUserId;
    if (!platformUserId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing platformUserId in query'));
    }
    const cached = await qrStore.load(platformUserId);
    if (!cached || !cached.unikey) {
      return res.json(fail(CODE.NETEASE_QR_INVALID, 'qr session not found, please call /qr/create first'));
    }

    const result = await netease.checkQrStatus(cached.unikey);
    const { code, message, cookie, profile } = result;

    // 更新扫码状态
    await qrStore.patch(platformUserId, {
      status: String(code),
      neteaseUid: profile && profile.userId,
      nickname: profile && profile.nickname,
      avatar: profile && profile.avatarUrl,
    });

    // 803 授权成功：保存 cookie + 绑定信息
    if (code === 803 && cookie) {
      netease.saveGlobalCookie(cookie);
      const info = await netease.getLoginInfo(cookie);
      const finalInfo = info.loggedIn ? info : netease.normalizeLoginInfo(profile, null, {});
      if (finalInfo.loggedIn) {
        await cookieStore.save(platformUserId, cookie, {
          neteaseUid: finalInfo.neteaseUid,
          nickname: finalInfo.nickname,
          avatar: finalInfo.avatar,
          vipLevel: finalInfo.vipLevel,
        });
        log.info({ platformUserId, neteaseUid: finalInfo.neteaseUid }, 'qr login success');
        return res.json(ok({
          code, message,
          bound: true,
          neteaseUid: finalInfo.neteaseUid,
          nickname: finalInfo.nickname,
          avatar: finalInfo.avatar,
          vipLevel: finalInfo.vipLevel,
          isVip: finalInfo.isVip,
          isSvip: finalInfo.isSvip,
        }));
      }
    }

    res.json(ok({ code, message, bound: false }));
  } catch (err) {
    log.error({ err: err.message }, 'qr/check failed');
    next(err);
  }
});

module.exports = router;
