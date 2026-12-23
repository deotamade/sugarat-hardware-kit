/*
 * 谷仓共创计划 · 谷仓 SDGOODS 开放平台基础工程
 * 平台层（板级支持包 BSP）· 多应用启动器
 * https://github.com/SDGOODS/SDGOODS-ESP32S3
 *
 * Copyright (c) 2026 深圳希德创新网络有限公司 (SDGOODS)
 * 「谷仓共创计划」与「谷仓 SDGOODS 开放平台」项目、谷仓次元屏（谷仓电子徽章）设备，
 *   以及本基础代码的著作权与相关权利，均归深圳希德创新网络有限公司所有。
 * SPDX-License-Identifier: Apache-2.0
 *
 * 本文件属于平台层，以 Apache-2.0 发布：可自由商用、可闭源分发，
 * 只需保留本声明并携带 NOTICE 文件。详见 LICENSING.md。
 */

/* sdgoods_device_mode.c —— 单/多应用启动模式检测。判定口径见 sdgoods_device_mode.h。 */

#include "sdgoods_device_mode.h"

#include <string.h>

#include "esp_app_desc.h"     /* esp_app_get_description()：本固件 project_name */
#include "esp_ota_ops.h"      /* esp_ota_get_running_partition()：运行分区 */
#include "esp_partition.h"    /* ESP_PARTITION_SUBTYPE_APP_FACTORY：判「是不是出厂区」 */
#include "esp_log.h"

#include "sdgoods_hooks.h"    /* 强符号覆盖 board 的弱默认 sdgoods_device_is_multi_app_mode */
#include "sdgoods_launcher.h" /* sdgoods_launcher_return_to_launcher()：写 otadata 回 factory 并重启 */

static const char *TAG = "device_mode";

/* 判定结果在本次启动内恒定（运行分区与固件身份都不会中途变），故缓存。
 * 用 -1 表示「还没判定过」，避免把 0（SINGLE）当成未初始化。 */
static int s_cached = -1;

static const esp_partition_t *running_part(void)
{
    return esp_ota_get_running_partition();
}

static const char *boot_label(void)
{
    const esp_partition_t *p = running_part();
    return p ? p->label : "?";
}

/* 本固件是否运行在**出厂区**。
 * ⚠️ 不能用 label 判断：本工程的 factory 分区**标签就叫 "launcher"**
 *    （partitions.csv：`launcher, app, factory, 0x10000, 0x300000`），
 *    拿 label 去比 "factory" 会永远为假 —— 这正是「启动器里第 5 个按钮
 *    显示成 Exit 而不是 Power」的原因（已踩）。权威判据只有 subtype：
 *    app/factory = 0x00，ota_0..N = 0x10..0x1F。 */
static bool running_is_factory(void)
{
    const esp_partition_t *p = running_part();
    return p && (p->subtype == ESP_PARTITION_SUBTYPE_APP_FACTORY);
}

static bool desc_is_launcher(const esp_app_desc_t *d)
{
    return d && d->project_name[0] && strcmp(d->project_name, SDGOODS_LAUNCHER_APP_ID) == 0;
}

/* 本固件（运行分区里那份镜像）是不是启动器。 */
static bool running_app_is_launcher(void)
{
    return desc_is_launcher(esp_app_get_description());
}

/* A V3 community boot leaves otadata pointing at the confirmed launcher. */
static bool v3_managed_app(void)
{
    const esp_partition_t *run = esp_ota_get_running_partition();
    const esp_partition_t *boot = esp_ota_get_boot_partition();
    const esp_partition_t *request = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "sc_boot");
    esp_app_desc_t desc;
    return request && request->address == 0x1866000 && request->size == 0x3000 &&
           run && run->subtype >= 0x12 && run->subtype <= 0x1f &&
           run->address >= 0xc10000 && run->address < 0x1610000 &&
           run->size && run->size <= 0x1610000 - run->address &&
           boot && boot->size == 0x600000 &&
           ((boot->subtype == 0x10 && boot->address == 0x10000) ||
            (boot->subtype == 0x11 && boot->address == 0x610000)) &&
           esp_ota_get_partition_description(boot, &desc) == ESP_OK && desc_is_launcher(&desc);
}

static bool launcher_available(void)
{
    const esp_partition_t *f = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
    if (!f) return v3_managed_app();
    esp_app_desc_t d;
    if (esp_ota_get_partition_description(f, &d) != ESP_OK) {
        return false;   /* 出厂区没有有效镜像（魔数不符等）⇒ 不认作启动器设备 */
    }
    return desc_is_launcher(&d);
}

static int mode_probe(void)
{
    const esp_partition_t *p = running_part();
    const char *label = boot_label();
    const int    sub   = p ? (int)p->subtype : -1;

    /* 单应用 OTA 也会从 ota_N 运行，必须额外核对启动器身份。 */
    if (!running_is_factory()) {
        if (launcher_available()) {
            ESP_LOGI(TAG, "running '%s' (subtype=0x%02x, ota slot), launcher available"
                          " -> MULTI (managed by launcher)", label, sub);
            return SDGOODS_MODE_MULTI;
        }
        ESP_LOGI(TAG, "running '%s' (subtype=0x%02x, ota slot), launcher unavailable"
                      " -> SINGLE (single-app firmware running from an ota slot, e.g. after self-update)",
                 label, sub);
        return SDGOODS_MODE_SINGLE;
    }

    /* ② 从出厂区启动：这块里的固件就是本固件，看它是不是启动器宿主。 */
    const esp_app_desc_t *d = esp_app_get_description();
    const char *name = (d && d->project_name[0]) ? d->project_name : "";
    if (desc_is_launcher(d)) {
        ESP_LOGI(TAG, "running '%s' (subtype=0x%02x, factory), app='%s' -> MULTI (launcher host)",
                 label, sub, name);
        return SDGOODS_MODE_MULTI;
    }

    ESP_LOGI(TAG, "running '%s' (subtype=0x%02x, factory), app='%s' (not the launcher) -> SINGLE",
             label, sub, name[0] ? name : "unknown");
    return SDGOODS_MODE_SINGLE;
}

sdgoods_device_mode_t sdgoods_device_mode(void)
{
    if (s_cached < 0) {
        s_cached = mode_probe();
    }
    return (sdgoods_device_mode_t)s_cached;
}

const char *sdgoods_device_mode_str(void)
{
    return (sdgoods_device_mode() == SDGOODS_MODE_MULTI) ? "MULTI" : "SINGLE";
}

bool sdgoods_device_is_managed_app(void)
{
    return !running_is_factory() && launcher_available();
}

bool sdgoods_device_is_launcher_host(void)
{
    /* 宿主 = 本固件就是启动器，且它跑在 factory 上。 */
    return running_is_factory() && running_app_is_launcher();
}

const char *sdgoods_device_boot_partition(void)
{
    return boot_label();
}

/* 强符号：覆盖 board 的弱默认（返回 false）。
 * 仅「启动器宿主」或「被启动器管理的 app」才算多应用模式 —— 这两种固件里
 * 电源键在「应用主页」短按应当返回启动器，而不是熄屏。详见 sdgoods_hooks.h。 */
bool sdgoods_device_is_multi_app_mode(void)
{
    return sdgoods_device_mode() == SDGOODS_MODE_MULTI;
}

/* 强符号：覆盖 board 的弱默认（返回 false = 无回启动器能力）。
 * 只有「被启动器管理的 app」才执行真正的退出（launch_slot(-1) 闸门内再判一次）：
 * 旧布局写回 factory，V3 保留 A/B 选择。成功后重启。
 * 返回 false（含被闸门拒绝的边界）⇒ 调用方（电源键主页分支）继续走熄屏 + 深睡。 */
bool sdgoods_multi_app_exit_to_launcher(void)
{
    if (!sdgoods_device_is_managed_app()) {
        return false;
    }
    return sdgoods_launcher_return_to_launcher() == ESP_OK;
}
