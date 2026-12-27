#include "../sugarat_platform.h"
/*
 * Sugarat round badge · adapted application
 * 应用层示例
 * https://github.com/SDGOODS/SDGOODS-ESP32S3
 *
 * Copyright (c) 2026 深圳希德创新网络有限公司 (SDGOODS)
 * SPDX-License-Identifier: Apache-2.0
 *
 * 本文件属于应用层，以 Apache-2.0 发布：可自由商用、可闭源分发，
 * 只需保留本声明并携带 NOTICE 文件。详见 LICENSING.md。
 */

/* ORBIT is the single application for this firmware. */
#include "apps_registry.h"

#include "sdgoods_board.h"
#include "ui_orbit.h"

static const sdgoods_app_t s_apps[] = {
    { .label_zh = "星座音乐盒", .label_en = "Orbit Music Box", .icon = "app",
      .show = ui_orbit_start, .poll = ui_orbit_poll },
};

const sdgoods_app_t *const g_sdgoods_app = s_apps;
const int g_sdgoods_app_count = (int)(sizeof(s_apps) / sizeof(s_apps[0]));

static void apps_poll(void)
{
    for (int i = 0; i < g_sdgoods_app_count; i++) {
        if (s_apps[i].poll) {
            s_apps[i].poll();
        }
    }
}

void apps_register(void)
{
    sugarat_bsp_apps_set_poll(apps_poll);
    static const sdgoods_nav_t nav = {
        .home_create_show = ui_orbit_start,
        .home_show = ui_orbit_start,
        .apps_show = ui_orbit_start,
    };
    sugarat_bsp_ui_set_nav(&nav);
}
