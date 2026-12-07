#pragma once

// Log simple con niveles. Sube a DEBUG en platformio.ini con -DLOG_LEVEL=4.
#ifndef LOG_LEVEL
#define LOG_LEVEL 3  // 1=ERR 2=WARN 3=INFO 4=DEBUG
#endif

#define LOGE(fmt, ...) do { Serial.printf("[E] " fmt "\n", ##__VA_ARGS__); } while (0)
#if LOG_LEVEL >= 2
#define LOGW(fmt, ...) do { Serial.printf("[W] " fmt "\n", ##__VA_ARGS__); } while (0)
#else
#define LOGW(fmt, ...) do {} while (0)
#endif
#if LOG_LEVEL >= 3
#define LOGI(fmt, ...) do { Serial.printf("[I] " fmt "\n", ##__VA_ARGS__); } while (0)
#else
#define LOGI(fmt, ...) do {} while (0)
#endif
#if LOG_LEVEL >= 4
#define LOGD(fmt, ...) do { Serial.printf("[D] " fmt "\n", ##__VA_ARGS__); } while (0)
#else
#define LOGD(fmt, ...) do {} while (0)
#endif
