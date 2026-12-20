#pragma once
// Assert-Handler für LVGL (lv_conf.h, LV_ASSERT_HANDLER), umgesetzt in platform/esp32/lvgl_ui.cpp.
#ifdef __cplusplus
extern "C" {
#endif
void lvglAssertFailed(void);
#ifdef __cplusplus
}
#endif
