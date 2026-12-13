#include "remote_ui.h"
#include "remote_fb.h"
#include "remote_config.h"
#include "remote_rf.h"
#include "remote_ui_scroll.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool channel_start(const char *label);
static void channel_cancel(void);
void execute_active_dev_cmd(int filtered_idx) {
    char label[32] = {0};
    uint8_t btn_idx = 0, atype = 1;
    if (get_active_dev_cmd_item(filtered_idx, label, sizeof(label), &btn_idx, &atype, NULL, 0, NULL) == 0) {
        if (ui_logitech_original() && atype == 1 && strncmp(label, "Fav:", 4) == 0 &&
            strchr(label + 4, '|')) {
            ui_favorites_open();
            if (!ui_favorites_active() || !channel_start(label))
                show_notice(tr(STR_ORIGINAL_MAP_MISSING), 2500);
            return;
        }
        if (atype == 2) {
            trigger_activity_switch(g_switching_target_id, label);
        } else if (atype == 3) {
            trigger_activity_switch("-1", "PowerOff");
        } else {
            const char *ctx = g_active_activity_id;
            rf_send_screen_button_press(ctx, btn_idx, label);
        }
    }
}

void render_devices_screen(void) {
    int start_y = UI_CONTENT_Y;
    bool original = ui_logitech_original();
    int card_h = original ? ORIGINAL_COMMAND_ROW_H : LIST_ROW_H;
    int total = get_active_dev_cmd_count();

    if (total <= 0) {
        if (render_activity_hero()) return;
        fb_draw_text_aa(8, start_y + 20, tr(STR_NO_COMMANDS), RGB_WHITE, &g_font_title);
        fb_draw_text_aa(8, start_y + 45, tr(STR_CONFIGURE_IN_WEBUI), RGB_CYAN, &g_font_main);
        fb_draw_text_aa(8, start_y + 65, tr(STR_FOR_THIS_ACTIVITY), RGB_TEXT_MUTED, &g_font_main);
        return;
    }

    list_geom_t g;
    list_geometry(&g);
    int pitch = list_row_pitch(&g), height = list_view_height(&g);
    int scroll = list_scroll_offset();
    int first = scroll > 0 ? scroll / pitch : 0;
    fb_clip_rows(g.y, g.y + height);
    for (int idx = first; idx < total; idx++) {
        int y = start_y + idx * pitch - scroll;
        if (y >= g.y + height) break;
        bool is_sel = (idx == g_selected_device_cmd);
        uint16_t bg = is_sel ? RGB_CARD_SEL : RGB_CARD;
        uint16_t border = is_sel ? RGB_TEAL : g_theme.pal.outline;

        char label[32] = {0};
        char icon_key[24] = {0};
        uint8_t bidx = 0, atype = 1;
        uint16_t icon_id = 0;
        get_active_dev_cmd_item(idx, label, sizeof(label), &bidx, &atype, icon_key, sizeof(icon_key), &icon_id);

        if (original) {
            if (is_sel && (g_physical_nav_enabled || !g_touch_enabled)) fb_fill_rect(0, y, FB_WIDTH, card_h, bg);
            fb_fill_rect(0, y + card_h - 1, FB_WIDTH, 1, RGB_DIVIDER);
        } else {
            fb_fill_rect(8, y, FB_WIDTH - 16, card_h, bg);
            fb_draw_rect(8, y, FB_WIDTH - 16, card_h, border);
        }

        char btn_icon_path[128] = {0};
        /* the icon the Hub sent (RF_MSG_BUTTON_ICON), else one guessed from the key or label */
        bool has_btn_icon = resolve_button_icon_id(icon_id, btn_icon_path, sizeof(btn_icon_path)) ||
                            resolve_button_icon(icon_key, label, btn_icon_path, sizeof(btn_icon_path));
        int icon_size = original ? 34 : 22;
        if (has_btn_icon) {
            has_btn_icon = blit_png_file(original ? FB_WIDTH - 48 : 14, y + (card_h - icon_size) / 2,
                                        icon_size, icon_size, btn_icon_path);
        }

        int text_x = original ? 10 : has_btn_icon ? 42 : 16;
        char fit[sizeof(label)];
        const char *draw_label = original ? fb_fit_text_aa(fit, sizeof(fit), label, &g_font_main,
                                       FB_WIDTH - text_x - (has_btn_icon ? 58 : 10)) : label;
        fb_draw_text_aa(text_x, y + (original ? (card_h - g_font_main.height) / 2 : 9), draw_label,
                        original || is_sel ? RGB_WHITE : RGB_CYAN, &g_font_main);

        if (is_sel && !original) {
            fb_draw_text_aa(FB_WIDTH - 24, y + 8, ">", RGB_CYAN, &g_font_title);
        }
    }
    fb_clip_reset();
    render_list_scrollbar();
}

/* Inside a device the rows are its commands, below a heading with the device's name */
int browser_item_count(void) {
    if (g_browse_dev < 0) return g_rf_device_count;
    int n = 0;
    for (int i = 0; i < g_rf_dev_cmd_count; i++) {
        if (g_rf_dev_cmds[i].dev_idx == g_browse_dev) n++;
    }
    return n;
}

/* The command on row n of the browsed device, in the order the Hub sent them */
const rf_dev_cmd_t *browser_cmd(int n) {
    for (int i = 0; i < g_rf_dev_cmd_count; i++) {
        if (g_rf_dev_cmds[i].dev_idx == g_browse_dev && n-- == 0) return &g_rf_dev_cmds[i];
    }
    return NULL;
}

int browser_page_size(void) {
    if (ui_logitech_original())
        return (ORIGINAL_FOOTER_Y - browser_list_y()) /
               (g_browse_dev >= 0 ? ORIGINAL_COMMAND_ROW_H : ORIGINAL_DEVICE_ROW_H);
    return g_browse_dev >= 0 ? LIST_PAGE_SIZE - 1 : LIST_PAGE_SIZE;
}

int browser_list_y(void) {
    return g_browse_dev >= 0 ? SETTINGS_LIST_Y : UI_CONTENT_Y;
}

/* The screen showing the activity card a device was opened from, or -1 */
static int s_card_view = -1;

void open_device_browser(void) {
    g_current_view = VIEW_DEVICE_BROWSER;
    g_browse_dev = -1;
    g_browse_sel = 0;
    s_card_view = -1;
}

void open_device_from_card(int dev) {
    if (dev < 0 || dev >= g_rf_device_count) return;
    s_card_view = (int)g_current_view;
    g_current_view = VIEW_DEVICE_BROWSER;
    g_browse_dev = dev;
    g_browse_sel = 0;
}

/* From a device back to the card it was opened from, or to the device list; from the list to
   the running activity, or home */
void device_browser_back(void) {
    if (g_browse_dev >= 0 && s_card_view >= 0) {
        g_current_view = (ui_view_t)s_card_view;
        g_browse_dev = -1;
        s_card_view = -1;
    } else if (g_browse_dev >= 0) {
        g_browse_sel = g_browse_dev;
        g_browse_dev = -1;
    } else if (g_active_activity_id[0] && strcmp(g_active_activity_id, "-1") != 0) {
        g_current_view = VIEW_DEVICES;
    } else {
        g_current_view = VIEW_ACTIVITIES;
    }
}

void device_browser_move(int delta) {
    int n = browser_item_count();
    if (n > 0) g_browse_sel = ((g_browse_sel + delta) % n + n) % n;
}

/* Open a device from the list, or send the chosen command to the Hub */
void device_browser_activate(int n) {
    if (n < 0 || n >= browser_item_count()) return;
    g_browse_sel = n;
    if (g_browse_dev < 0) {
        g_browse_dev = n;
        g_browse_sel = 0;
        return;
    }
    const rf_dev_cmd_t *c = browser_cmd(n);
    if (!c || g_rf_fd < 0) return;
    uint8_t payload[25] = {0};
    memcpy(payload, g_rf_devices[g_browse_dev].id, strnlen(g_rf_devices[g_browse_dev].id, 4));
    payload[4] = c->cmd_idx;
    memcpy(&payload[5], c->name, strnlen(c->name, 20));
    rf_frame_t f;
    rf_build_frame(&f, g_remote_slot, RF_MSG_DEVICE_CMD_INDEX, ++g_tx_seq, 0, payload, sizeof(payload));
    rf_send_frame(&f);
    printf("[*] RF TX DEVICE_CMD_INDEX: dev=%s idx=%d cmd=%s\n", g_rf_devices[g_browse_dev].id, c->cmd_idx, c->name);
}

/* Render the device list, or the browsed device's heading and commands */
void render_device_browser_view(void) {
    if (g_browse_dev >= g_rf_device_count) g_browse_dev = -1;
    int start_y = browser_list_y();
    bool original = ui_logitech_original();
    int card_h = original ? (g_browse_dev < 0 ? ORIGINAL_DEVICE_ROW_H : ORIGINAL_COMMAND_ROW_H) : LIST_ROW_H;
    int total = browser_item_count();
    if (g_browse_sel >= total) g_browse_sel = 0;

    if (g_browse_dev >= 0) {
        char fit[RF_NAME_SIZE];
        fb_draw_text_aa(14, SETTINGS_HEADING_Y, fb_fit_text_aa(fit, sizeof(fit), g_rf_devices[g_browse_dev].name, &g_font_title, FB_WIDTH - 28), RGB_CYAN, &g_font_title);
        if (total <= 0) {
            fb_draw_text_aa(14, start_y + 10, tr(STR_CONFIGURE_IN_WEBUI), RGB_TEXT_MUTED, &g_font_main);
            return;
        }
    }

    if (total <= 0) {
        fb_draw_text_aa(8, start_y + 20, tr(STR_NO_DEVICES), RGB_WHITE, &g_font_title);
        fb_draw_text_aa(8, start_y + 45, tr(STR_CONFIGURE_IN_WEBUI), RGB_CYAN, &g_font_main);
        return;
    }

    list_geom_t g;
    list_geometry(&g);
    int pitch = list_row_pitch(&g), height = list_view_height(&g);
    int scroll = list_scroll_offset();
    int first = scroll > 0 ? scroll / pitch : 0;
    fb_clip_rows(g.y, g.y + height);
    for (int idx = first; idx < total; idx++) {
        int y = start_y + idx * pitch - scroll;
        if (y >= g.y + height) break;
        bool is_sel = (idx == g_browse_sel);
        const rf_dev_cmd_t *c = (g_browse_dev >= 0) ? browser_cmd(idx) : NULL;
        const char *label = (g_browse_dev < 0) ? g_rf_devices[idx].name : (c ? c->name : "");

        if (original) {
            if (is_sel && (g_physical_nav_enabled || !g_touch_enabled)) fb_fill_rect(0, y, FB_WIDTH, card_h, RGB_CARD_SEL);
            fb_fill_rect(0, y + card_h - 1, FB_WIDTH, 1, RGB_DIVIDER);
        } else {
            fb_fill_rect(8, y, FB_WIDTH - 16, card_h, is_sel ? RGB_CARD_SEL : RGB_CARD);
            fb_draw_rect(8, y, FB_WIDTH - 16, card_h, is_sel ? RGB_TEAL : g_theme.pal.outline);
        }

        /* Device images are 45 px line art, drawn at 28 px; command glyphs stay at 22 px */
        int icon_size = original ? (g_browse_dev < 0 ? 45 : 34) : (g_browse_dev < 0 ? 28 : 22);
        char dev_icon_path[128] = {0};
        bool has_icon = false;
        if (g_browse_dev < 0) {
            if (resolve_device_icon(g_rf_devices[idx].icon_id, g_rf_devices[idx].icon, g_rf_devices[idx].name, g_rf_devices[idx].id, dev_icon_path, sizeof(dev_icon_path))) {
                has_icon = blit_png_file(original ? 7 : 14, y + (card_h - icon_size) / 2, icon_size, icon_size, dev_icon_path);
            }
        } else {
            if (resolve_button_icon(NULL, label, dev_icon_path, sizeof(dev_icon_path))) {
                has_icon = blit_png_file(original ? FB_WIDTH - 48 : 14, y + (card_h - icon_size) / 2, icon_size, icon_size, dev_icon_path);
            }
        }

        int text_x = original ? (g_browse_dev < 0 && has_icon ? 70 : 10) : has_icon ? 14 + icon_size + 6 : 16;
        char fit[RF_NAME_SIZE];
        int right = original && g_browse_dev >= 0 && has_icon ? 58 : 30;
        const font_aa_t *font = original && g_browse_dev < 0 ? &g_font_title : &g_font_main;
        fb_fit_text_aa(fit, sizeof(fit), label, font, FB_WIDTH - right - text_x);
        fb_draw_text_aa(text_x, y + (original ? (card_h - font->height) / 2 : 9), fit,
                        original || is_sel ? RGB_WHITE : RGB_CYAN, font);
        if (g_browse_dev < 0) {
            if (!original || !blit_png_file(FB_WIDTH - 24, y + (card_h - 15) / 2, 10, 15,
                    "/opt/luadraws/appscommon/asset/home/chevron.png"))
                fb_draw_text_aa(FB_WIDTH - 24, y + (original ? (card_h - g_font_title.height) / 2 : 8),
                                ">", is_sel ? RGB_CYAN : RGB_TEXT_MUTED, &g_font_title);
        }
    }
    fb_clip_reset();
    render_list_scrollbar();
}

/* A thumb at the right edge of the list, sized to the share of rows on screen */
void render_list_scrollbar(void) {
    list_geom_t g;
    if (!list_geometry(&g)) return;
    int height = list_view_height(&g), pitch = list_row_pitch(&g);
    int max = g.count * pitch - height;
    if (max <= 0) return;
    int track = height - (g.key <= -2 ? 0 : LIST_ROW_GAP);
    int thumb = track * height / (g.count * pitch);
    if (thumb < 16) thumb = 16;
    int scroll = list_scroll_offset();
    if (scroll < 0) scroll = 0;
    if (scroll > max) scroll = max;
    fb_fill_rect(FB_WIDTH - 5, g.y + (track - thumb) * scroll / max, 3, thumb, RGB_TEXT_MUTED);
}

/* Favorites use existing synchronized screen-button IDs, never guessed channel
   digits. A label beginning "Fav:" opts into this view; only command mappings
   of the running activity are eligible. No RF protocol or Hub change. */
#define FAV_COLS 3
#define FAV_TILE_H 78
#define FAV_PER_PAGE 9
#define FAV_TILE_W (FB_WIDTH / FAV_COLS)
static bool s_favorites_open;
static int s_favorites_sel;
static char s_favorites_context[13];
static uint8_t s_favorites_version;
static bool channel_start(const char *label);
static void channel_cancel(void);
static bool channel_pending(void);

static const char *favorite_name(const rf_button_t *button) {
    if (button->context_type != 1 || button->action_type != 1 ||
        strcmp(button->context_id, g_active_activity_id) != 0 ||
        strncmp(button->label, "Fav:", 4) != 0) return NULL;
    const char *name = button->label + 4;
    while (*name == ' ') name++;
    return *name ? name : NULL;
}

static const rf_button_t *favorite_at(int n) {
    if (!g_has_hub_config || n < 0 || !g_active_activity_id[0] ||
        strcmp(g_active_activity_id, "-1") == 0) return NULL;
    for (int j = 0; j < g_rf_button_count && j < MAX_RF_BUTTONS; j++) {
        const rf_button_t *button = &g_rf_buttons[j];
        if (favorite_name(button) && n-- == 0) return button;
    }
    return NULL;
}

int ui_favorites_count(void) {
    if (!g_has_hub_config || !g_active_activity_id[0] || strcmp(g_active_activity_id, "-1") == 0) return 0;
    int count = 0;
    for (int j = 0; j < g_rf_button_count && j < MAX_RF_BUTTONS; j++)
        if (favorite_name(&g_rf_buttons[j])) count++;
    return count;
}

bool ui_favorites_active(void) {
    if (s_favorites_open && (!ui_logitech_original() || g_current_view != VIEW_DEVICES ||
        strcmp(s_favorites_context, g_active_activity_id) != 0 ||
        s_favorites_version != g_config_version || g_is_syncing_config ||
        g_is_switching_activity || g_is_ota_updating))
        s_favorites_open = false;
    return s_favorites_open;
}

void ui_favorites_open(void) {
    if (!ui_logitech_original() || g_current_view != VIEW_DEVICES ||
        !g_has_hub_config || !g_active_activity_id[0] || strcmp(g_active_activity_id, "-1") == 0 ||
        g_is_syncing_config || g_is_switching_activity || g_is_ota_updating) return;
    ui_original_panel_close();
    list_scroll_cancel();
    snprintf(s_favorites_context, sizeof(s_favorites_context), "%s", g_active_activity_id);
    s_favorites_version = g_config_version;
    s_favorites_sel = 0;
    s_favorites_open = true;
    g_screen_dirty = true;
}

void ui_favorites_close(void) {
    if (s_favorites_open) g_screen_dirty = true;
    s_favorites_open = false;
    channel_cancel();
}

static int favorite_page(void) {
    int count = ui_favorites_count();
    if (s_favorites_sel >= count) s_favorites_sel = count > 0 ? count - 1 : 0;
    return s_favorites_sel / FAV_PER_PAGE;
}

static void favorite_page_move(int delta) {
    int page = favorite_page() + delta;
    int count = ui_favorites_count();
    if (page >= 0 && page * FAV_PER_PAGE < count) s_favorites_sel = page * FAV_PER_PAGE;
}

static void favorite_activate(int n) {
    if (!ui_favorites_active()) return;
    const rf_button_t *button = favorite_at(n);
    if (!button) return;
    /* Copy the synchronized record before using it. Do not send if a config
       refresh is already pending or the running activity changed. */
    rf_button_t cmd = *button;
    if (!favorite_name(&cmd) || !ui_favorites_active()) return;
    if (!g_rf_link_connected) {
        show_notice(tr(STR_NOTICE_HUB_NOT_CONNECTED), 2500);
        return;
    }
    if (g_update_config_available || g_is_syncing_config ||
        (g_hub_config_version && g_hub_config_version != g_config_version)) {
        show_notice(tr(STR_NOTICE_SYNCING), 2500);
        return;
    }
    s_favorites_sel = n;
    /* A vertical bar denotes a numeric channel entry, never a direct command.
       An invalid or incompletely mapped sequence must send nothing. */
    if (strchr(cmd.label + 4, '|')) {
        if (!channel_start(cmd.label)) show_notice(tr(STR_ORIGINAL_MAP_MISSING), 2500);
        return;
    }
    channel_cancel();
    rf_send_screen_button_press(cmd.context_id, cmd.btn_index, cmd.label);
}

/* Compact, explicit display-name tokens for channels whose full names do
 * not fit the 12-byte v3.1.2 RF screen-button label. The digits and the
 * transmitted binding are not changed. Accept the earlier truncated labels
 * too, so users can see the full corrected name before a subsequent sync. */
const char *ui_original_favorite_display_name(const char *label) {
    if (!label) return "";
    const char *name = !strncmp(label, "Fav:", 4) ? label + 4 : label;
    const char *bar = strchr(name, '|');
    if (bar && bar[1]) name = bar + 1;
    if (!strcmp(name, "SRTL") || !strcmp(name, "SuperRTL") || !strcmp(name, "Super")) return "Super-RTL";
    if (!strcmp(name, "13th") || !strcmp(name, "13th Str") || !strcmp(name, "13th ")) return "13th Street";
    return name;
}

static void favorite_center_label(int x, int y, int w, const char *label, const font_aa_t *font) {
    char fit[32];
    fb_fit_text_aa(fit, sizeof(fit), label, font, w - 4);
    fb_draw_text_aa(x + (w - fb_text_width_aa(fit, font)) / 2, y, fit, RGB_WHITE, font);
}

void ui_favorites_render(void) {
    int page = favorite_page(), count = ui_favorites_count();
    fb_clip_rows(UI_CONTENT_Y, ORIGINAL_FOOTER_Y);
    if (!count) {
        favorite_center_label(0, UI_CONTENT_Y + 38, FB_WIDTH, tr(STR_FAVORITES), &g_font_title);
        favorite_center_label(0, UI_CONTENT_Y + 72, FB_WIDTH, tr(STR_CONFIGURE_IN_WEBUI), &g_font_main);
    }
    for (int tile = 0; tile < FAV_PER_PAGE; tile++) {
        int n = page * FAV_PER_PAGE + tile;
        const rf_button_t *button = favorite_at(n);
        if (!button) break;
        int x = (tile % FAV_COLS) * FAV_TILE_W;
        int y = UI_CONTENT_Y + (tile / FAV_COLS) * FAV_TILE_H;
        bool selected = n == s_favorites_sel && (g_physical_nav_enabled || !g_touch_enabled);
        if (selected) fb_fill_rect(x + 1, y + 1, FAV_TILE_W - 2, FAV_TILE_H - 2, RGB_CARD_SEL);
        if (!blit_png_file(x, y, FAV_TILE_W, FAV_TILE_H,
                           "/opt/luadraws/appscommon/asset/favlinev.png"))
            fb_draw_rect(x, y, FAV_TILE_W, FAV_TILE_H, RGB_DIVIDER);
        char icon[128];
        /* Only explicit icons. Guessing a channel logo from a name is wrong. */
        bool has_icon = resolve_button_icon_id(button->icon_id, icon, sizeof(icon)) &&
            blit_png_file(x + 8, y + 4, FAV_TILE_W - 16, 48, icon);
        const char *name = favorite_name(button);
        if (!name) continue;
        name = ui_original_favorite_display_name(button->label);
        /* Long channel names get two lines, not an ellipsis. Keep logos
           above both baselines and stay inside the 78-pixel tile. */
        const char *line1 = NULL, *line2 = NULL;
        if (!strcmp(name, "Super-RTL")) { line1 = "Super-"; line2 = "RTL"; }
        else if (!strcmp(name, "13th Street")) { line1 = "13th"; line2 = "Street"; }
        if (line1) {
            if (has_icon) {
                fb_fill_rect(x + 2, y + 2, FAV_TILE_W - 4, FAV_TILE_H - 4, selected ? RGB_CARD_SEL : RGB_CARD);
                blit_png_file(x + 8, y + 3, FAV_TILE_W - 16, 36, icon);
            }
            int top = y + (has_icon ? 40 : (FAV_TILE_H - 2 * g_font_main.height) / 2);
            favorite_center_label(x, top, FAV_TILE_W, line1, &g_font_main);
            favorite_center_label(x, top + g_font_main.height, FAV_TILE_W, line2, &g_font_main);
        } else {
            favorite_center_label(x, y + (has_icon ? 54 : (FAV_TILE_H - g_font_main.height) / 2),
                                  FAV_TILE_W, name, &g_font_main);
        }
    }
    fb_clip_reset();
    fb_fill_rect(0, ORIGINAL_FOOTER_Y, FB_WIDTH, FB_HEIGHT - ORIGINAL_FOOTER_Y, RGB_HEADER);
    fb_fill_rect(0, ORIGINAL_FOOTER_Y, FB_WIDTH, 1, RGB_DIVIDER);
    if (!blit_png_file(28, ORIGINAL_FOOTER_Y + 10, 16, 21,
                        "/opt/luadraws/appscommon/asset/footer/back.png"))
        favorite_center_label(0, ORIGINAL_FOOTER_Y + 12, 72, "<", &g_font_title);
    if (page > 0) favorite_center_label(72, ORIGINAL_FOOTER_Y + 12, 45, "<", &g_font_title);
    char pages[16];
    snprintf(pages, sizeof(pages), "%d/%d", count ? page + 1 : 0, (count + FAV_PER_PAGE - 1) / FAV_PER_PAGE);
    favorite_center_label(117, ORIGINAL_FOOTER_Y + 14, 53, pages, &g_font_main);
    if ((page + 1) * FAV_PER_PAGE < count)
        favorite_center_label(170, ORIGINAL_FOOTER_Y + 12, 70, ">", &g_font_title);
}

void ui_favorites_touch(int x, int y, int dx, int dy, bool is_tap) {
    if (!ui_favorites_active()) return;
    if (!is_tap) {
        if (abs(dx) > abs(dy) && abs(dx) >= 38) favorite_page_move(dx < 0 ? 1 : -1);
        else if (abs(dy) >= 38 && abs(dy) > abs(dx)) favorite_page_move(dy < 0 ? 1 : -1);
        render_screen();
        return;
    }
    if (x < 0 || x >= FB_WIDTH || y < UI_CONTENT_Y || y >= FB_HEIGHT) return;
    if (y >= ORIGINAL_FOOTER_Y) {
        if (x < 72) ui_favorites_close();
        else if (x < 117) favorite_page_move(-1);
        else if (x >= 170) favorite_page_move(1);
    } else {
        int row = (y - UI_CONTENT_Y) / FAV_TILE_H;
        int col = x / FAV_TILE_W;
        if (row < FAV_PER_PAGE / FAV_COLS && col < FAV_COLS)
            favorite_activate(favorite_page() * FAV_PER_PAGE + row * FAV_COLS + col);
    }
    render_screen();
}

bool ui_favorites_key(int code, int value) {
    if (!ui_favorites_active() || value == 0) return false;
    if (code == 158 || code == 202 || code == 174) {
        if (value == 1) ui_favorites_close();
        render_screen();
        return true;
    }
    if (!g_physical_nav_enabled && g_touch_enabled) return false;
    int count = ui_favorites_count();
    if (!count) return false;
    switch (code) {
        case 78: case 103: s_favorites_sel = (s_favorites_sel + count - 1) % count; break;
        case 74: case 108: s_favorites_sel = (s_favorites_sel + 1) % count; break;
        case 149: case 105: favorite_page_move(-1); break;
        case 203: case 106: favorite_page_move(1); break;
        case 28: case 352: case 148:
            if (value == 1) favorite_activate(s_favorites_sel);
            break;
        default: return false;
    }
    render_screen();
    return true;
}

/* Keypad and gestures use deliberately named screen commands rather than
   inferring a device or command from the active activity's title. Ambiguous
   duplicate labels are not usable. No new Hub/RF protocol is required. */
static const char *const keypad_map[] = {
    "Key:1", "Key:2", "Key:3", "Key:4", "Key:5", "Key:6",
    "Key:7", "Key:8", "Key:9", "Key:Clear", "Key:0", "Key:Enter"
};
static const char *const keypad_labels[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "C", "0", "OK"
};
static const char *const gesture_map[] = {
    "Swipe:Up", "Swipe:Left", "Swipe:Tap", "Swipe:Right", "Swipe:Down",
    "Swipe:Double", "Swipe:Hold"
};
#define KEYPAD_COUNT 12
#define GESTURE_COUNT 7
#define KEYPAD_ROW_H 59
#define KEYPAD_W (FB_WIDTH / 3)
static original_panel_t s_original_panel;
static int s_keypad_device_choice = -1;
static int s_original_panel_sel;
static char s_original_panel_context[13];
static uint8_t s_original_panel_version;
static uint64_t s_tap_due;
static int s_tap_x, s_tap_y;
#define DOUBLE_TAP_MS 300
#define TAP_HOLD_MS 700
#define CHANNEL_MAX_STEPS 7
#define CHANNEL_STEP_MS 350
static struct {
    bool active;
    char context[13];
    uint8_t version;
    int count, next;
    uint64_t due;
    int slots[CHANNEL_MAX_STEPS];
    rf_button_t commands[CHANNEL_MAX_STEPS];
} s_channel;

static bool channel_pending(void) { return s_channel.active; }
static void channel_cancel(void) { s_channel.active = false; }

void ui_original_cancel_pending(void) {
    channel_cancel();
    s_tap_due = 0;
}

void ui_original_touch_started(void) { channel_cancel(); }

/* Fav:0123|Name or Fav:0123#|Name. '#' appends the explicitly
   configured Enter command. Keep leading zeroes; cap the sequence. */
int ui_original_channel_parse(const char *label, int *slots, int capacity) {
    if (!label || !slots || capacity < 1 || strncmp(label, "Fav:", 4)) return -1;
    const char *p = label + 4;
    while (*p == ' ') ++p;
    int n = 0;
    while (*p >= '0' && *p <= '9') {
        if (n >= 6 || n >= capacity) return -1;
        slots[n++] = *p == '0' ? 10 : *p - '1';
        ++p;
    }
    if (!n) return -1;
    if (*p == '#') {
        if (n >= capacity) return -1;
        slots[n++] = 11;
        ++p;
    }
    return *p == '|' && p[1] ? n : -1;
}

static int panel_slots(original_panel_t panel) {
    return panel == ORIGINAL_PANEL_KEYPAD ? KEYPAD_COUNT :
           panel == ORIGINAL_PANEL_GESTURES ? GESTURE_COUNT : 0;
}

static const char *panel_mapping(original_panel_t panel, int slot) {
    if (slot < 0 || slot >= panel_slots(panel)) return NULL;
    return panel == ORIGINAL_PANEL_KEYPAD ? keypad_map[slot] : gesture_map[slot];
}

/* Find an explicit mapping first; exact digit labels on existing screen
 * buttons are also accepted, but ambiguous duplicates are never sent. */
static bool panel_find(original_panel_t panel, int slot, rf_button_t *out) {
    const char *label = panel_mapping(panel, slot);
    if (!label || !g_has_hub_config || !g_active_activity_id[0] ||
        strcmp(g_active_activity_id, "-1") == 0) return false;
    int passes = panel == ORIGINAL_PANEL_KEYPAD && slot != 9 && slot != 11 ? 2 : 1;
    for (int pass = 0; pass < passes; pass++) {
        const char *wanted = pass == 0 ? label : keypad_labels[slot];
        bool found = false;
        for (int j = 0; j < g_rf_button_count && j < MAX_RF_BUTTONS; j++) {
            const rf_button_t *button = &g_rf_buttons[j];
            if (button->context_type != 1 || button->action_type != 1 ||
                strcmp(button->context_id, g_active_activity_id) != 0 ||
                strcmp(button->label, wanted) != 0) continue;
            if (found) return false;
            found = true;
            if (out) *out = *button;
        }
        if (found) return true;
    }
    return false;
}

/* If there are no screen digit mappings, discover a single activity device
 * with a complete 0..9 command set. Never select between two receivers/TVs
 * implicitly, or mix screen mappings with another device's commands. */
static int keypad_devices(int out[MAX_RF_DEVICES]) {
    const rf_activity_t *act = rf_activity_by_id(g_active_activity_id);
    if (!g_has_hub_config || !act) return 0;
    for (int j = 0; j < g_rf_button_count && j < MAX_RF_BUTTONS; j++) {
        const rf_button_t *b = &g_rf_buttons[j];
        if (b->context_type != 1 || b->action_type != 1 ||
            strcmp(b->context_id, g_active_activity_id)) continue;
        const char *p = b->label;
        if (!strncmp(p, "Key:", 4)) p += 4;
        if (p[0] >= '0' && p[0] <= '9' && !p[1]) return 0;
    }
    int count = 0;
    for (int j = 0; j < act->dev_count && j < MAX_RF_DEVICES; j++) {
        int dev = act->devs[j];
        if (dev >= g_rf_device_count || !g_rf_devices[dev].id[0] ||
            strnlen(g_rf_devices[dev].id, sizeof(g_rf_devices[dev].id)) > 4) continue;
        unsigned digits = 0, duplicates = 0;
        for (int k = 0; k < g_rf_dev_cmd_count && k < MAX_RF_DEV_CMDS; k++) {
            const rf_dev_cmd_t *c = &g_rf_dev_cmds[k];
            if (c->dev_idx != dev || c->name[0] < '0' || c->name[0] > '9' || c->name[1]) continue;
            unsigned bit = 1u << (c->name[0] - '0');
            duplicates |= digits & bit;
            digits |= bit;
        }
        if (digits != 0x3ff || duplicates) continue;
        bool seen = false;
        for (int n = 0; n < count; n++) if (out[n] == dev) seen = true;
        if (!seen && count < MAX_RF_DEVICES) out[count++] = dev;
    }
    return count;
}

static int keypad_device(void) {
    int devices[MAX_RF_DEVICES];
    int count = keypad_devices(devices);
    if (count == 1) return devices[0];
    for (int n = 0; n < count; n++)
        if (devices[n] == s_keypad_device_choice) return devices[n];
    return -1;
}

static void keypad_device_cycle(void) {
    int devices[MAX_RF_DEVICES];
    int count = keypad_devices(devices);
    if (count < 2) return;
    int pos = -1;
    for (int n = 0; n < count; n++) if (devices[n] == s_keypad_device_choice) pos = n;
    s_keypad_device_choice = devices[(pos + 1) % count];
    s_original_panel_sel = 0;
    g_screen_dirty = true;
}

static const rf_dev_cmd_t *keypad_direct(int slot, int *dev_out) {
    if (slot < 0 || slot >= KEYPAD_COUNT) return NULL;
    int dev = keypad_device();
    if (dev < 0) return NULL;
    const char *name = slot == 9 ? "Clear" : slot == 11 ? "Enter" : keypad_labels[slot];
    const rf_dev_cmd_t *found = NULL;
    for (int k = 0; k < g_rf_dev_cmd_count && k < MAX_RF_DEV_CMDS; k++) {
        const rf_dev_cmd_t *c = &g_rf_dev_cmds[k];
        if (c->dev_idx != dev || strcmp(c->name, name)) continue;
        if (found) return NULL;
        found = c;
    }
    if (found && dev_out) *dev_out = dev;
    return found;
}

static bool panel_available(original_panel_t panel, int slot) {
    return panel_find(panel, slot, NULL) ||
           (panel == ORIGINAL_PANEL_KEYPAD && keypad_direct(slot, NULL));
}

static bool channel_start(const char *label) {
    if (channel_pending()) return false;
    int n = ui_original_channel_parse(label, s_channel.slots, CHANNEL_MAX_STEPS);
    if (n < 1) return false;
    for (int j = 0; j < n; ++j)
        if (!panel_find(ORIGINAL_PANEL_KEYPAD, s_channel.slots[j], &s_channel.commands[j]))
            return false;
    snprintf(s_channel.context, sizeof(s_channel.context), "%s", g_active_activity_id);
    s_channel.version = g_config_version;
    s_channel.count = n;
    s_channel.next = 0;
    s_channel.due = get_monotonic_ms();
    s_channel.active = true;
    return true;
}

int ui_original_panel_count(original_panel_t panel) {
    int count = 0;
    for (int j = 0; j < panel_slots(panel); j++)
        if (panel_available(panel, j)) count++;
    return count;
}

void ui_original_panel_close(void) {
    if (s_original_panel != ORIGINAL_PANEL_NONE) g_screen_dirty = true;
    s_original_panel = ORIGINAL_PANEL_NONE;
    s_keypad_device_choice = -1;
    s_tap_due = 0;
}

original_panel_t ui_original_panel_active(void) {
    if (s_original_panel != ORIGINAL_PANEL_NONE &&
        (!ui_logitech_original() || g_current_view != VIEW_DEVICES ||
         strcmp(s_original_panel_context, g_active_activity_id) != 0 ||
         s_original_panel_version != g_config_version || g_is_syncing_config ||
         g_is_switching_activity || g_is_ota_updating ||
         (s_original_panel != ORIGINAL_PANEL_KEYPAD && !ui_original_panel_count(s_original_panel))))
        ui_original_panel_close();
    return s_original_panel;
}

void ui_original_panel_open(original_panel_t panel) {
    if (!ui_logitech_original() || g_current_view != VIEW_DEVICES ||
        !g_has_hub_config || !g_active_activity_id[0] || strcmp(g_active_activity_id, "-1") == 0 ||
        (panel != ORIGINAL_PANEL_KEYPAD && !ui_original_panel_count(panel)) || g_is_syncing_config ||
        g_is_switching_activity || g_is_ota_updating) return;
    ui_favorites_close();
    list_scroll_cancel();
    snprintf(s_original_panel_context, sizeof(s_original_panel_context), "%s", g_active_activity_id);
    s_original_panel_version = g_config_version;
    s_original_panel = panel;
    s_keypad_device_choice = -1;
    s_original_panel_sel = 0;
    while (s_original_panel_sel < panel_slots(panel) - 1 &&
           !panel_available(panel, s_original_panel_sel)) s_original_panel_sel++;
    g_screen_dirty = true;
}

static void panel_send(int slot) {
    original_panel_t panel = ui_original_panel_active();
    rf_button_t button;
    bool screen = panel_find(panel, slot, &button);
    int dev = -1;
    const rf_dev_cmd_t *direct = !screen && panel == ORIGINAL_PANEL_KEYPAD ? keypad_direct(slot, &dev) : NULL;
    if (!screen && !direct) {
        show_notice(tr(STR_ORIGINAL_MAP_MISSING), 2500);
        return;
    }
    if (!g_rf_link_connected) {
        show_notice(tr(STR_NOTICE_HUB_NOT_CONNECTED), 2500);
        return;
    }
    if (g_update_config_available || g_is_syncing_config ||
        (g_hub_config_version && g_hub_config_version != g_config_version)) {
        show_notice(tr(STR_NOTICE_SYNCING), 2500);
        return;
    }
    if (ui_original_panel_active() != panel) return;
    s_original_panel_sel = slot;
    if (screen) {
        if (strcmp(button.context_id, g_active_activity_id)) return;
        rf_send_screen_button_press(button.context_id, button.btn_index, button.label);
    } else {
        /* Same command-index RF request as the existing device browser. */
        if (g_rf_fd < 0 || dev < 0 || dev >= g_rf_device_count) return;
        uint8_t payload[25] = {0};
        memcpy(payload, g_rf_devices[dev].id, strnlen(g_rf_devices[dev].id, 4));
        payload[4] = direct->cmd_idx;
        memcpy(payload + 5, direct->name, strnlen(direct->name, 20));
        rf_frame_t f;
        rf_build_frame(&f, g_remote_slot, RF_MSG_DEVICE_CMD_INDEX, ++g_tx_seq, 0, payload, sizeof(payload));
        rf_send_frame(&f);
    }
}

/* Classify one completed stroke only. A diagonal or short drag is ignored.
   Coordinates and footer crossings are checked separately by the tap handler. */
int ui_original_gesture_slot(int dx, int dy, bool is_tap) {
    if (is_tap) return (abs(dx) <= 12 && abs(dy) <= 12) ? 2 : -1;
    int ax = abs(dx), ay = abs(dy);
    if (ax >= 60 && ax >= (ay * 3 + 1) / 2) return dx < 0 ? 1 : 3;
    if (ay >= 60 && ay >= (ax * 3 + 1) / 2) return dy < 0 ? 0 : 4;
    return -1;
}

static void panel_label(int x, int y, int w, const char *label,
                        uint16_t color, const font_aa_t *font) {
    char fit[32];
    fb_fit_text_aa(fit, sizeof(fit), label, font, w - 4);
    fb_draw_text_aa(x + (w - fb_text_width_aa(fit, font)) / 2, y, fit, color, font);
}

static void panel_tile(original_panel_t panel, int slot, int x, int y, int w, int height,
                       const char *label) {
    bool enabled = panel_available(panel, slot);
    bool selected = enabled && s_original_panel_sel == slot &&
                    (g_physical_nav_enabled || !g_touch_enabled);
    if (selected) fb_fill_rect(x + 2, y + 2, w - 4, height - 4, RGB_CARD_SEL);
    if (panel == ORIGINAL_PANEL_KEYPAD && enabled) {
        char path[96];
        char c = slot == 9 ? 'c' : slot == 11 ? 'e' : slot == 10 ? '0' : (char)('1' + slot);
        snprintf(path, sizeof(path), "/opt/luadraws/appscommon/asset/numpad/%c.png", c);
        if (blit_png_file(x + (w - 55) / 2, y + (height - 55) / 2, 55, 55, path)) return;
    }
    if (panel == ORIGINAL_PANEL_GESTURES && enabled) {
        static const int images[] = { 1, 2, 3, 4, 5, 7, 6 };
        char path[96];
        snprintf(path, sizeof(path), "/opt/luadraws/appscommon/asset/gesture/swipe_%d.png", images[slot]);
        if (blit_png_file(x + (w - 50) / 2, y + (height - 42) / 2, 50, 42, path)) return;
    }
    fb_draw_rect(x, y, w, height, RGB_DIVIDER);
    panel_label(x, y + (height - g_font_title.height) / 2, w, label,
                enabled ? RGB_WHITE : RGB_TEXT_MUTED, &g_font_title);
}

void ui_original_panel_render(void) {
    original_panel_t panel = ui_original_panel_active();
    if (panel == ORIGINAL_PANEL_NONE) return;
    fb_clip_rows(UI_CONTENT_Y, ORIGINAL_FOOTER_Y);
    if (panel == ORIGINAL_PANEL_KEYPAD) {
        blit_png_file(0, UI_CONTENT_Y, FB_WIDTH, ORIGINAL_FOOTER_Y - UI_CONTENT_Y,
                      "/opt/luadraws/appscommon/asset/numpad/numpad_outline.png");
        for (int j = 0; j < KEYPAD_COUNT; j++)
            panel_tile(panel, j, j % 3 * KEYPAD_W, UI_CONTENT_Y + j / 3 * KEYPAD_ROW_H,
                       KEYPAD_W, KEYPAD_ROW_H, keypad_labels[j]);
    } else {
        /* One open gesture pad; the five labels indicate assigned directions,
           not buttons that trigger commands when swiped across. */
        blit_png_file(0, 0, FB_WIDTH, FB_HEIGHT,
                      "/opt/luadraws/appscommon/asset/gesture/gesture_bg.png");
        const int cy = UI_CONTENT_Y + (ORIGINAL_FOOTER_Y - UI_CONTENT_Y) / 2;
        const int w = FB_WIDTH / 3, cell_h = 58;
        panel_tile(panel, 0, w, UI_CONTENT_Y + 12, w, cell_h, "^");
        panel_tile(panel, 1, 0, cy - cell_h / 2, w, cell_h, "<");
        panel_tile(panel, 2, w, cy - cell_h / 2, w, cell_h, tr(STR_GESTURE_TAP));
        panel_tile(panel, 3, w * 2, cy - cell_h / 2, w, cell_h, ">");
        panel_tile(panel, 4, w, ORIGINAL_FOOTER_Y - cell_h - 12, w, cell_h, "v");
        if (panel_find(panel, 5, NULL)) panel_tile(panel, 5, 0, ORIGINAL_FOOTER_Y - cell_h - 12, w, cell_h, "2x");
        if (panel_find(panel, 6, NULL)) panel_tile(panel, 6, 2*w, ORIGINAL_FOOTER_Y - cell_h - 12, w, cell_h, tr(STR_GESTURE_HOLD));
    }
    fb_clip_reset();
    fb_fill_rect(0, ORIGINAL_FOOTER_Y, FB_WIDTH, FB_HEIGHT - ORIGINAL_FOOTER_Y, RGB_HEADER);
    fb_fill_rect(0, ORIGINAL_FOOTER_Y, FB_WIDTH, 1, RGB_DIVIDER);
    if (!blit_png_file(28, ORIGINAL_FOOTER_Y + 10, 16, 21,
                        "/opt/luadraws/appscommon/asset/footer/back.png"))
        panel_label(0, ORIGINAL_FOOTER_Y + 12, 72, "<", RGB_WHITE, &g_font_title);
    const char *footer = tr(panel == ORIGINAL_PANEL_KEYPAD ? STR_KEYPAD : STR_GESTURES);
    char device_label[RF_NAME_SIZE + 4];
    if (panel == ORIGINAL_PANEL_KEYPAD) {
        int devices[MAX_RF_DEVICES];
        int n = keypad_devices(devices);
        int selected = keypad_device();
        if (selected >= 0) {
            snprintf(device_label, sizeof(device_label), "%s%s", g_rf_devices[selected].name, n > 1 ? " >" : "");
            footer = device_label;
        } else if (n > 1) {
            snprintf(device_label, sizeof(device_label), "%s >", tr(STR_TAB_DEV));
            footer = device_label;
        }
    }
    panel_label(75, ORIGINAL_FOOTER_Y + 12, FB_WIDTH - 78, footer, RGB_WHITE, &g_font_main);
}

static bool panel_point(int x, int y) {
    return x >= 0 && x < FB_WIDTH && y >= UI_CONTENT_Y && y < ORIGINAL_FOOTER_Y;
}

void ui_original_panel_touch(int x, int y, int dx, int dy, bool is_tap) {
    original_panel_t panel = ui_original_panel_active();
    if (panel == ORIGINAL_PANEL_NONE) return;
    int start_x = x - dx, start_y = y - dy;
    if (is_tap && x >= 0 && x < 72 && y >= ORIGINAL_FOOTER_Y && y < FB_HEIGHT &&
        start_x >= 0 && start_x < 72 && start_y >= ORIGINAL_FOOTER_Y && start_y < FB_HEIGHT) {
        ui_original_panel_close();
        render_screen();
        return;
    }
    if (panel == ORIGINAL_PANEL_KEYPAD && is_tap && x >= 72 && x < FB_WIDTH &&
        start_x >= 72 && start_x < FB_WIDTH &&
        y >= ORIGINAL_FOOTER_Y && y < FB_HEIGHT &&
        start_y >= ORIGINAL_FOOTER_Y && start_y < FB_HEIGHT) {
        keypad_device_cycle();
        render_screen();
        return;
    }
    if (!panel_point(x, y) || !panel_point(start_x, start_y)) return;
    if (panel == ORIGINAL_PANEL_KEYPAD) {
        if (!is_tap) return;
        int row = (y - UI_CONTENT_Y) / KEYPAD_ROW_H, col = x / KEYPAD_W;
        if (row < 4 && col < 3 &&
            row == (start_y - UI_CONTENT_Y) / KEYPAD_ROW_H && col == start_x / KEYPAD_W)
            panel_send(row * 3 + col);
    } else {
        int slot = ui_original_gesture_slot(dx, dy, is_tap);
        uint64_t now = get_monotonic_ms();
        uint64_t held = now >= g_touch_down_ms ? now - g_touch_down_ms : 0;
        if (slot == 2 && held >= TAP_HOLD_MS) {
            s_tap_due = 0;
            panel_send(6);
        } else if (slot == 2 && panel_find(panel, 5, NULL)) {
            if (s_tap_due && g_touch_down_ms <= s_tap_due && abs(x - s_tap_x) <= 25 && abs(y - s_tap_y) <= 25) {
                s_tap_due = 0;
                panel_send(5);
            } else {
                s_tap_x = x;
                s_tap_y = y;
                s_tap_due = now + DOUBLE_TAP_MS;
            }
        } else if (slot >= 0) {
            s_tap_due = 0;
            panel_send(slot);
        } else {
            s_tap_due = 0;
        }
    }
    render_screen();
}

bool ui_original_panel_key(int code, int value) {
    original_panel_t panel = ui_original_panel_active();
    if (panel == ORIGINAL_PANEL_NONE || !value) return false;
    if (code == 158 || code == 202 || code == 174) {
        if (value == 1) ui_original_panel_close();
        render_screen();
        return true;
    }
    if (!g_physical_nav_enabled && g_touch_enabled) return false;
    int step = 0, count = panel_slots(panel);
    switch (code) {
        case 78: case 103: case 105: case 149: step = -1; break;
        case 74: case 108: case 106: case 203: step = 1; break;
        case 28: case 352: case 148:
            if (value == 1) panel_send(s_original_panel_sel);
            render_screen();
            return true;
        default: return false;
    }
    for (int j = 0; j < count; j++) {
        s_original_panel_sel = (s_original_panel_sel + count + step) % count;
        if (panel_available(panel, s_original_panel_sel)) break;
    }
    render_screen();
    return true;
}

/* Called from the main loop, not the renderer or RF thread. Never sleep
   between digits: the watchdog, link and input processing stay responsive. */
void ui_original_tick(uint64_t now) {
    if (!g_screen_on || !g_rf_link_connected ||
        g_is_syncing_config || g_is_switching_activity || g_is_ota_updating ||
        g_update_config_available ||
        (g_hub_config_version && g_hub_config_version != g_config_version) ||
        g_menu_open || ui_help_active() || ui_charging_page_active() ||
        g_link_panel_open || g_key_hint_pending) {
        ui_original_cancel_pending();
        return;
    }
    if (s_tap_due && (!g_touch_enabled || ui_original_panel_active() != ORIGINAL_PANEL_GESTURES)) s_tap_due = 0;
    if (s_tap_due && now >= s_tap_due && !g_touch_is_down) {
        s_tap_due = 0;
        panel_send(2);
    }
    if (!channel_pending()) return;
    if (!ui_favorites_active() || s_channel.version != g_config_version ||
        strcmp(s_channel.context, g_active_activity_id) != 0) {
        channel_cancel();
        return;
    }
    if (g_touch_is_down) { channel_cancel(); return; }
    if (now < s_channel.due) return;
    int n = s_channel.next;
    rf_button_t current;
    if (!panel_find(ORIGINAL_PANEL_KEYPAD, s_channel.slots[n], &current) ||
        current.btn_index != s_channel.commands[n].btn_index ||
        strcmp(current.label, s_channel.commands[n].label) ||
        strcmp(current.context_id, s_channel.context)) {
        channel_cancel();
        return;
    }
    rf_send_screen_button_press(current.context_id, current.btn_index, current.label);
    s_channel.next++;
    if (s_channel.next >= s_channel.count) channel_cancel();
    else s_channel.due = now + CHANNEL_STEP_MS;
}
