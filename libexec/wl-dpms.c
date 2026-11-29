/*
 * wl-dpms - 通过 org_kde_kwin_dpms 协议关闭/打开 Wayland 显示器。
 *
 * GXDE 的 flakewm 只通过 com.deepin.wm.PerformAction 暴露了多任务动作，
 * 并不支持其中“关闭屏幕”的动作号；但它实现了 org_kde_kwin_dpms，
 * 因此这里用一个小客户端直接请求 DPMS Off，由合成器在用户输入时自动恢复。
 *
 * 用法:
 *   wl-dpms off      关闭所有支持 DPMS 的显示器
 *   wl-dpms on       打开所有显示器
 *   wl-dpms status   打印当前 DPMS 状态
 *
 * 退出码:
 *   0  成功
 *   1  没有可用的输出或请求未被接受
 *   2  无法连接 Wayland 显示服务器
 *   3  合成器未提供 org_kde_kwin_dpms
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <wayland-client.h>

#include "dpms-client-protocol.h"

struct output {
    uint32_t global_name;
    struct wl_output *wl_output;
    struct org_kde_kwin_dpms *dpms;
    uint32_t mode;      /* 最近一次收到的 DPMS 模式 */
    int supported;      /* 该输出是否支持 DPMS */
    int got_state;      /* 是否收到过 mode 事件 */
};

static struct wl_display *display;
static struct org_kde_kwin_dpms_manager *dpms_manager;
static struct output *outputs;
static size_t outputs_len;
static size_t outputs_cap;

static struct output *output_new(uint32_t global_name)
{
    if (outputs_len == outputs_cap) {
        size_t cap = outputs_cap ? outputs_cap * 2 : 4;
        struct output *grown = realloc(outputs, cap * sizeof(*outputs));
        if (!grown) {
            return NULL;
        }
        outputs = grown;
        outputs_cap = cap;
    }
    struct output *out = &outputs[outputs_len++];
    memset(out, 0, sizeof(*out));
    out->global_name = global_name;
    out->mode = ORG_KDE_KWIN_DPMS_MODE_ON;
    return out;
}

static void dpms_supported(void *data, struct org_kde_kwin_dpms *dpms, uint32_t supported)
{
    (void)dpms;
    ((struct output *)data)->supported = supported ? 1 : 0;
}

static void dpms_mode(void *data, struct org_kde_kwin_dpms *dpms, uint32_t mode)
{
    (void)dpms;
    struct output *out = data;
    out->mode = mode;
    out->got_state = 1;
}

static void dpms_done(void *data, struct org_kde_kwin_dpms *dpms)
{
    (void)data;
    (void)dpms;
}

static const struct org_kde_kwin_dpms_listener dpms_listener = {
    .supported = dpms_supported,
    .mode = dpms_mode,
    .done = dpms_done,
};

static void registry_global(void *data, struct wl_registry *registry, uint32_t name,
                            const char *interface, uint32_t version)
{
    (void)data;

    if (strcmp(interface, wl_output_interface.name) == 0) {
        struct output *out = output_new(name);
        if (!out) {
            return;
        }
        uint32_t bind_version = version < 4 ? version : 4;
        out->wl_output = wl_registry_bind(registry, name, &wl_output_interface, bind_version);
    } else if (strcmp(interface, org_kde_kwin_dpms_manager_interface.name) == 0) {
        dpms_manager = wl_registry_bind(registry, name, &org_kde_kwin_dpms_manager_interface, 1);
    }
}

static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
    (void)data;
    (void)registry;
    for (size_t i = 0; i < outputs_len; i++) {
        if (outputs[i].global_name == name) {
            if (outputs[i].dpms) {
                org_kde_kwin_dpms_destroy(outputs[i].dpms);
                outputs[i].dpms = NULL;
            }
            if (outputs[i].wl_output) {
                wl_output_destroy(outputs[i].wl_output);
                outputs[i].wl_output = NULL;
            }
            break;
        }
    }
}

static const struct wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove,
};

static const char *mode_name(uint32_t mode)
{
    switch (mode) {
    case ORG_KDE_KWIN_DPMS_MODE_ON:
        return "On";
    case ORG_KDE_KWIN_DPMS_MODE_STANDBY:
        return "Standby";
    case ORG_KDE_KWIN_DPMS_MODE_SUSPEND:
        return "Suspend";
    case ORG_KDE_KWIN_DPMS_MODE_OFF:
        return "Off";
    default:
        return "Unknown";
    }
}

int main(int argc, char **argv)
{
    const char *action = argc > 1 ? argv[1] : "off";
    int status_only = 0;
    uint32_t target = ORG_KDE_KWIN_DPMS_MODE_OFF;

    if (strcmp(action, "off") == 0) {
        target = ORG_KDE_KWIN_DPMS_MODE_OFF;
    } else if (strcmp(action, "on") == 0) {
        target = ORG_KDE_KWIN_DPMS_MODE_ON;
    } else if (strcmp(action, "status") == 0) {
        status_only = 1;
    } else {
        fprintf(stderr, "用法: %s [off|on|status]\n", argv[0]);
        return 1;
    }

    display = wl_display_connect(NULL);
    if (!display) {
        fprintf(stderr, "无法连接 Wayland 显示服务器。\n");
        return 2;
    }

    struct wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registry_listener, NULL);

    if (wl_display_roundtrip(display) < 0) {
        fprintf(stderr, "读取 Wayland registry 失败。\n");
        return 2;
    }

    if (!dpms_manager) {
        fprintf(stderr, "当前合成器未提供 org_kde_kwin_dpms 接口。\n");
        return 3;
    }

    for (size_t i = 0; i < outputs_len; i++) {
        if (!outputs[i].wl_output) {
            continue;
        }
        outputs[i].dpms = org_kde_kwin_dpms_manager_get(dpms_manager, outputs[i].wl_output);
        if (outputs[i].dpms) {
            org_kde_kwin_dpms_add_listener(outputs[i].dpms, &dpms_listener, &outputs[i]);
        }
    }

    if (wl_display_roundtrip(display) < 0) {
        fprintf(stderr, "读取 DPMS 状态失败。\n");
        return 2;
    }

    if (status_only) {
        for (size_t i = 0; i < outputs_len; i++) {
            printf("output %zu: supported=%s mode=%s\n", i + 1,
                   outputs[i].supported ? "yes" : "no", mode_name(outputs[i].mode));
        }
        return 0;
    }

    int requested = 0;
    for (size_t i = 0; i < outputs_len; i++) {
        if (!outputs[i].dpms || !outputs[i].supported) {
            continue;
        }
        org_kde_kwin_dpms_set(outputs[i].dpms, target);
        requested++;
    }

    if (requested == 0) {
        fprintf(stderr, "没有支持 DPMS 的显示器。\n");
        return 1;
    }

    /* 等待合成器处理 set 请求并回送新的 mode 事件 */
    if (wl_display_roundtrip(display) < 0) {
        fprintf(stderr, "等待 DPMS 状态更新失败。\n");
        return 2;
    }

    int matched = 0;
    for (size_t i = 0; i < outputs_len; i++) {
        if (!outputs[i].dpms || !outputs[i].supported) {
            continue;
        }
        if (outputs[i].got_state && outputs[i].mode == target) {
            matched++;
        }
    }

    if (matched == 0) {
        fprintf(stderr, "合成器未接受 DPMS %s 请求。\n", mode_name(target));
        return 1;
    }

    return 0;
}
