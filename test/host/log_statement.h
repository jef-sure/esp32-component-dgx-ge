/*
 * The log as ESP-IDF has it, each ESP_LOG* a statement, do { ... } while (0), where the stub of DGX's host is an expression:
 * run-log-statement compiles the engine with it, so that a log written where only an expression goes fails here too. Given
 * by -include after that stub.
 */
#pragma once
#include <stdio.h>

#undef ESP_LOGE
#undef ESP_LOGW
#undef ESP_LOGI
#undef ESP_LOGD
#undef ESP_LOGV
#define LOG_STATEMENT(tag, fmt, ...)                             \
    do {                                                         \
        fprintf(stderr, "%s: " fmt "\n", tag, ##__VA_ARGS__);     \
    } while (0)
#define ESP_LOGE(tag, fmt, ...) LOG_STATEMENT(tag, fmt, ##__VA_ARGS__)
#define ESP_LOGW(tag, fmt, ...) LOG_STATEMENT(tag, fmt, ##__VA_ARGS__)
#define ESP_LOGI(tag, fmt, ...) LOG_STATEMENT(tag, fmt, ##__VA_ARGS__)
#define ESP_LOGD(tag, fmt, ...) LOG_STATEMENT(tag, fmt, ##__VA_ARGS__)
#define ESP_LOGV(tag, fmt, ...) LOG_STATEMENT(tag, fmt, ##__VA_ARGS__)
