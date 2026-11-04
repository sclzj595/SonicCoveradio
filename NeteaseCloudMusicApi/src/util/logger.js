// ============================================================
// 日志工具（pino 结构化日志）
//   - cookie / token 字段自动脱敏
//   - 按模块标签输出
// ============================================================

const pino = require('pino');
const config = require('../config');

const logger = pino({
  level: config.log.level,
  base: { service: 'netease-proxy' },
  timestamp: () => `,"time":"${new Date().toISOString()}"`,
  redact: {
    paths: [
      'cookie',
      'userCookie',
      '*.cookie',
      'MUSIC_U',
      'req.headers.authorization',
      'req.headers.x-platform-user-id',
    ],
    censor: '***',
  },
  transport: config.nodeEnv === 'development'
    ? { target: 'pino-pretty', options: { colorize: true, translateTime: 'SYS:HH:MM:ss.l' } }
    : undefined,
});

/**
 * 创建子 logger，带模块标签
 * @param {string} module
 */
function of(module) {
  return logger.child({ module });
}

module.exports = {
  logger,
  of,
};
