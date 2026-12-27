#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <android/native_activity.h>

#ifdef __cplusplus
extern "C" {
#endif

// Lifecycle hooks called from native_activity.c
void ottagono_bridge_set_activity(ANativeActivity *activity, float scale);
void ottagono_bridge_update_scale(float scale);
void ottagono_bridge_clear_activity(ANativeActivity *activity);

// FFI exports consumed by Blood (`extern service OttagonoHost`)
void ottagono_host_get_insets(float *out_ltrb);
void ottagono_host_set_light_bars(uint32_t light);
uint64_t ottagono_host_now_unix_sec(void);
uint32_t ottagono_host_open_url(const uint8_t *url, size_t url_len);
uint32_t ottagono_host_open_app_settings(void);
uint64_t ottagono_host_take_launch_url(uint8_t *out, size_t cap, uint64_t *need);

uint64_t ottagono_host_clipboard_get(uint8_t *out, size_t cap, uint64_t *need);
uint32_t ottagono_host_clipboard_set(const uint8_t *text, size_t text_len);

uint64_t ottagono_host_storage_read(const uint8_t *key, size_t key_len, uint8_t *out, size_t cap, uint64_t *need);
uint32_t ottagono_host_storage_write(const uint8_t *key, size_t key_len, const uint8_t *data, size_t data_len);
uint32_t ottagono_host_storage_delete(const uint8_t *key, size_t key_len);

uint32_t ottagono_host_http_start(
    uint32_t slot,
    uint32_t method_id,
    const uint8_t *url, size_t url_len,
    const uint8_t *token, size_t token_len,
    const uint8_t *etag, size_t etag_len,
    const uint8_t *body, size_t body_len
);
uint32_t ottagono_host_http_status(uint32_t slot);
void ottagono_host_http_meta(uint32_t slot, uint32_t *out_meta4);
uint64_t ottagono_host_http_take_body(uint32_t slot, uint8_t *out, size_t cap, uint64_t *need);
uint64_t ottagono_host_http_take_etag(uint32_t slot, uint8_t *out, size_t cap, uint64_t *need);

#ifdef __cplusplus
}
#endif
