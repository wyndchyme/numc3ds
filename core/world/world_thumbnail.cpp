#include "../util/texture_3dst_format.h"
#include "world_thumbnail.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../ui/vanilla/world_thumbnail_ui.h"
#include "../ui/overlays/hand_visibility.h"
#include "../util/string_util.h"
#include "../state.h"
#include "../seams.h"
#include "../game_views.h"
#include "storage/storage_views.h"
#include "../../diagnostics/thumbnail_trace.h"

enum {
    DISPLAY_ACTIVE_BUFFER = 0x194,
    DISPLAY_TOP_FRAMEBUFFERS = 0x16C,
};

constinit static u8 s_tile_row[WT_THUMBNAIL_ROW_SIZE]{};
constinit static u8 s_clean_cache[WT_THUMBNAIL_CACHE_SIZE]{};
constinit static int s_has_cache{};
constinit static char s_cached_world_id[64]{};
constinit static char s_pending_world_id[64]{};

constinit static int s_clean_frame_ready{};
constinit static int s_save_screen_deferred{};
constinit static int s_capture_wait_frames{};
constinit static int s_saved_hand_hidden{};
constinit static int s_saved_hud_hidden{};
constinit static void *s_deferred_chooser{};
constinit static int s_deferred_exit_after_save{};
constinit static NuMC3DS_Hook s_push_saving_screen_hook{};
constinit static NuMC3DS_Hook s_frame_submit_hook{};
constinit static NuMC3DS_Hook s_pause_render_hook{};

static void wt_thumbnail_restore_visibility() {
    if (!s_save_screen_deferred) {
        return;
    }
    hand_visibility_set_hidden(s_saved_hand_hidden);
    top_hud_visibility_set_hidden(s_saved_hud_hidden);
}

static int wt_thumbnail_build_path(char *out, unsigned cap, const char *world_id) {
    char world_dir[WT_FS_MAX_PATH];
    if (!out || !cap || !world_id || !*world_id) {
        return 0;
    }
    if (!wt_fs_join(world_dir, sizeof(world_dir), "extdata:/minecraftWorlds", world_id)) {
        return 0;
    }
    return wt_fs_join(out, cap, world_dir, "world_icon.3dst");
}

static int wt_thumbnail_extract_world_id(void *storage, char *out, unsigned cap) {
    const char *text = nullptr;
    unsigned length = 0;
    unsigned start = 0;
    unsigned j;
    static const char prefix[] = "minecraftWorlds/";
    if (!storage || !out || cap < 2) {
        return 0;
    }
    text = reinterpret_cast<const char *>(static_cast<const LevelStorageView *>(storage)->directory);
    if (!text) {
        return 0;
    }
    while (length < WT_FS_MAX_PATH && text[length]) {
        length++;
    }
    if (!length || length >= WT_FS_MAX_PATH) {
        return 0;
    }
    for (unsigned i = 0; i + sizeof(prefix) - 1 <= length; i++) {
        if (i && text[i - 1] != '/') {
            continue;
        }
        for (j = 0; j < sizeof(prefix) - 1 && text[i + j] == prefix[j]; j++) {
        }
        if (j == sizeof(prefix) - 1) {
            start = i + j;
            break;
        }
    }
    if (!start) {
        return 0;
    }
    while (start < length && text[start] == '/') {
        start++;
    }
    unsigned int end = start;
    while (end < length && text[end] != '/') {
        end++;
    }
    if (end == start || end - start >= cap) {
        return 0;
    }
    cp(out, text + start, end - start);
    out[end - start] = 0;
    return wt_fs_validate_relative(out);
}

int wt_thumbnail_exists(const char *world_id) {
    char path[WT_FS_MAX_PATH];
    int is_dir = 0;
    if (!wt_thumbnail_build_path(path, sizeof(path), world_id)) {
        return 0;
    }
    return wt_fs_exists(path, &is_dir) && !is_dir;
}

int wt_thumbnail_has_cache() {
    return s_has_cache;
}

int wt_thumbnail_is_cached_world(const char *world_id) {
    return s_has_cache && s_cached_world_id[0] && world_id && streq(s_cached_world_id, world_id);
}

void wt_thumbnail_invalidate_cache() {
    wt_thumbnail_restore_visibility();
    s_has_cache = 0;
    s_cached_world_id[0] = '\0';
    s_pending_world_id[0] = '\0';
    s_clean_frame_ready = 0;
    s_save_screen_deferred = 0;
    s_capture_wait_frames = 0;
    s_deferred_chooser = nullptr;
    s_deferred_exit_after_save = 0;
    wt_thumbnail_ui_invalidate(nullptr);
}

static int wt_thumbnail_capture_frame() {
    void *disp_ctx = *reinterpret_cast<void **>(SEAM_DisplayContext_instance);
    if (!disp_ctx) {
        return 0;
    }
    u32 buf_idx = *reinterpret_cast<u32 *>(static_cast<u8 *>(disp_ctx) + DISPLAY_ACTIVE_BUFFER);
    if (buf_idx > 2) {
        return 0;
    }
    const u8 *fb =
        *reinterpret_cast<const u8 **>(static_cast<u8 *>(disp_ctx) + DISPLAY_TOP_FRAMEBUFFERS + (buf_idx * 4));
    if (!fb || reinterpret_cast<u32>(fb) < 0x10000000u) {
        return 0;
    }

    for (int y = 0; y < WT_THUMBNAIL_PIC_H; y++) {
        int srcY = 5 + (y * 5) / 2;
        if (srcY > 239) {
            srcY = 239;
        }
        for (int x = 0; x < WT_THUMBNAIL_PIC_W; x++) {
            int srcX = (x * 5) / 2;
            if (srcX > 399) {
                srcX = 399;
            }
            const u8 *p_src = fb + (srcX * 240 + (239 - srcY)) * 3;
            u8 *p_dst = s_clean_cache + (y * WT_THUMBNAIL_PIC_W + x) * 3;
            p_dst[0] = p_src[0];
            p_dst[1] = p_src[1];
            p_dst[2] = p_src[2];
        }
    }

    s_has_cache = 1;
    s_cached_world_id[0] = '\0';
    return 1;
}

static int wt_thumbnail_save_from_cache(const char *world_id) {
    char path[WT_FS_MAX_PATH];
    Texture3dstHeader header;
    WtFsFile file;
    u32 wrote = 0;

    if (!world_id || !*world_id) {
        return 0;
    }
    if (!s_has_cache) {
        return 0;
    }
    if (!wt_thumbnail_build_path(path, sizeof(path), world_id)) {
        return 0;
    }

    wt_fs_delete_file(path);
    if (!wt_fs_create_file(path, static_cast<long long>(WT_THUMBNAIL_FILE_SIZE))) {
        return 0;
    }
    if (!wt_fs_open_file(path, 1, &file)) {
        return 0;
    }

    header.magic = TEXTURE_3DST_MAGIC;
    header.version = TEXTURE_3DST_VERSION;
    header.format = TEXTURE_3DST_RGB8;
    header.storage_width = WT_THUMBNAIL_TEX_W;
    header.storage_height = WT_THUMBNAIL_TEX_H;
    header.width = WT_THUMBNAIL_PIC_W;
    header.height = WT_THUMBNAIL_PIC_H;
    header.mip_count = 1u;

    if (!wt_fs_write(&file, 0LL, &header, sizeof(header), &wrote) || wrote != sizeof(header)) {
        wt_fs_close_file(&file);
        wt_fs_delete_file(path);
        return 0;
    }

    for (int r = 0; r < 16; r++) {
        long long file_offset = static_cast<long long>(sizeof(Texture3dstHeader)) +
                                (static_cast<long long>(r) * static_cast<long long>(WT_THUMBNAIL_ROW_SIZE));
        zero(s_tile_row, sizeof(s_tile_row));

        if (r >= 4) {
            for (int sy = 0; sy < 8; sy++) {
                int y_tex = r * 8 + sy;
                int y_screen = (WT_THUMBNAIL_TEX_H - 1) - y_tex;
                if (y_screen >= 0 && y_screen < WT_THUMBNAIL_PIC_H) {
                    for (int x = 0; x < WT_THUMBNAIL_PIC_W; x++) {
                        int tx = x & ~7;
                        int sx = x & 7;
                        int morton = (sx & 1) | ((sy & 1) << 1) | ((sx & 2) << 1) | ((sy & 2) << 2) | ((sx & 4) << 2) |
                                     ((sy & 4) << 3);
                        int pixel_idx = (tx * 8) + morton;

                        const u8 *p_src = s_clean_cache + (y_screen * WT_THUMBNAIL_PIC_W + x) * 3;
                        u8 *p_dst = s_tile_row + (pixel_idx * 3);

                        p_dst[0] = p_src[0]; /* b */
                        p_dst[1] = p_src[1]; /* G */
                        p_dst[2] = p_src[2]; /* R */
                    }
                }
            }
        }

        if (!wt_fs_write(&file, file_offset, s_tile_row, sizeof(s_tile_row), &wrote) || wrote != sizeof(s_tile_row)) {
            wt_fs_close_file(&file);
            wt_fs_delete_file(path);
            return 0;
        }
    }

    wt_fs_close_file(&file);
    wt_fs_copy_text(s_cached_world_id, sizeof(s_cached_world_id), world_id);
    wt_thumbnail_ui_invalidate(world_id);

    return 1;
}

int wt_thumbnail_load_into_texture(void *tex, const char *world_id) {
    char path[WT_FS_MAX_PATH];
    WtFsFile file;
    u32 read_bytes = 0;
    Texture3dstHeader header;

    if (!tex || !world_id || !*world_id) {
        return 0;
    }
    void *core = reinterpret_cast<void *(*)(void *)>(SEAM_Texture_getImageContainer)(tex);
    if (!core || reinterpret_cast<u32>(core) < SEAM_Process_imageBase || *static_cast<void **>(core) == nullptr) {
        return 0;
    }
    u32 *dst = static_cast<u32 *>((reinterpret_cast<void *(*)(void *, int, int)>(SEAM_Core_imageBuffer))(core, 0, 0));
    if (!dst || reinterpret_cast<u32>(dst) < SEAM_Process_imageBase) {
        return 0;
    }

    zero(dst, WT_THUMBNAIL_TEX_W * WT_THUMBNAIL_TEX_H * 4);

    if (s_has_cache && wt_thumbnail_is_cached_world(world_id)) {
        for (int sy = 0; sy < WT_THUMBNAIL_PIC_H; sy++) {
            for (int x = 0; x < WT_THUMBNAIL_PIC_W; x++) {
                const u8 *p = s_clean_cache + (sy * WT_THUMBNAIL_PIC_W + x) * 3;
                dst[sy * WT_THUMBNAIL_TEX_W + x] = 0xFF000000u | (static_cast<u32>(p[0]) << 16) |
                                                   (static_cast<u32>(p[1]) << 8) | static_cast<u32>(p[2]);
            }
        }
        reinterpret_cast<void (*)(void *)>(SEAM_Texture_flush)(tex);
        return 1;
    }

    if (!wt_thumbnail_build_path(path, sizeof(path), world_id)) {
        return 0;
    }
    if (!wt_fs_open_file(path, 0, &file)) {
        return 0;
    }

    if (!wt_fs_read(&file, 0LL, &header, sizeof(header), &read_bytes) || read_bytes != sizeof(header)) {
        wt_fs_close_file(&file);
        return 0;
    }
    if (header.magic != TEXTURE_3DST_MAGIC || header.version != TEXTURE_3DST_VERSION ||
        header.format != TEXTURE_3DST_RGB8 || header.storage_width != WT_THUMBNAIL_TEX_W ||
        header.storage_height != WT_THUMBNAIL_TEX_H || header.width != WT_THUMBNAIL_PIC_W ||
        header.height != WT_THUMBNAIL_PIC_H || header.mip_count != 1u) {
        wt_fs_close_file(&file);
        return 0;
    }

    for (int r = 4; r < 16; r++) {
        long long file_offset = static_cast<long long>(sizeof(Texture3dstHeader)) +
                                (static_cast<long long>(r) * static_cast<long long>(WT_THUMBNAIL_ROW_SIZE));
        if (!wt_fs_read(&file, file_offset, s_tile_row, sizeof(s_tile_row), &read_bytes) ||
            read_bytes != sizeof(s_tile_row)) {
            wt_fs_close_file(&file);
            return 0;
        }
        for (int sy = 0; sy < 8; sy++) {
            int y_tex = r * 8 + sy;
            int y_screen = (WT_THUMBNAIL_TEX_H - 1) - y_tex;
            if (y_screen >= 0 && y_screen < WT_THUMBNAIL_PIC_H) {
                for (int x = 0; x < WT_THUMBNAIL_PIC_W; x++) {
                    int tx = x & ~7;
                    int sx = x & 7;
                    int morton = (sx & 1) | ((sy & 1) << 1) | ((sx & 2) << 1) | ((sy & 2) << 2) | ((sx & 4) << 2) |
                                 ((sy & 4) << 3);
                    int pixel_idx = (tx * 8) + morton;
                    const u8 *p = s_tile_row + (pixel_idx * 3);
                    dst[y_screen * WT_THUMBNAIL_TEX_W + x] = 0xFF000000u | (static_cast<u32>(p[0]) << 16) |
                                                             (static_cast<u32>(p[1]) << 8) | static_cast<u32>(p[2]);
                }
            }
        }
    }

    wt_fs_close_file(&file);
    reinterpret_cast<void (*)(void *)>(SEAM_Texture_flush)(tex);
    return 1;
}

static void on_push_saving_screen(void *chooser, int exit_after_save) {
    if (s_save_screen_deferred) {
        return;
    }
    auto *player = reinterpret_cast<PlayerView *(*)(void *)>(SEAM_Player_getPlayer)(s->host.minecraft_game);
    void *level = player ? player->entity.level : nullptr;
    const bool has_storage = level && reinterpret_cast<int (*)(void *)>(SEAM_Level_hasLevelStorage)(level);
    void *storage = has_storage ? reinterpret_cast<void *(*)(void *)>(SEAM_Level_getLevelStorage)(level) : nullptr;
    if (!wt_thumbnail_extract_world_id(storage, s_pending_world_id, sizeof(s_pending_world_id))) {
        thumbnail_trace("unavailable", 0, 0, nullptr, 0);
        reinterpret_cast<void (*)(void *, int)>(s_push_saving_screen_hook.trampoline)(chooser, exit_after_save);
        return;
    }
    s_saved_hand_hidden = hand_visibility_hidden();
    s_saved_hud_hidden = top_hud_visibility_hidden();
    hand_visibility_set_hidden(1);
    top_hud_visibility_set_hidden(1);
    s_deferred_chooser = chooser;
    s_deferred_exit_after_save = exit_after_save;
    s_save_screen_deferred = 1;
    s_capture_wait_frames = 0;
    s_clean_frame_ready = 0;
    thumbnail_trace("requested", s_save_screen_deferred, s_clean_frame_ready, s_pending_world_id, 1);
}

static void wt_thumbnail_finish_deferred_save() {
    void *chooser = s_deferred_chooser;
    int exit_after_save = s_deferred_exit_after_save;
    wt_thumbnail_restore_visibility();
    s_save_screen_deferred = 0;
    s_deferred_chooser = nullptr;
    reinterpret_cast<void (*)(void *, int)>(s_push_saving_screen_hook.trampoline)(chooser, exit_after_save);
}

int wt_thumbnail_capture_active() {
    return s_save_screen_deferred;
}

static void on_frame_submit(void *context) {
    reinterpret_cast<void (*)(void *)>(s_frame_submit_hook.trampoline)(context);
    if (!s_save_screen_deferred || ++s_capture_wait_frames < 2) {
        return;
    }
    reinterpret_cast<void (*)()>(SEAM_nngxWaitCmdlistDone)();
    s_clean_frame_ready = wt_thumbnail_capture_frame();
    thumbnail_trace("captured", s_save_screen_deferred, s_clean_frame_ready, s_pending_world_id, s_clean_frame_ready);
    if (s_clean_frame_ready && s_pending_world_id[0]) {
        int saved = wt_thumbnail_save_from_cache(s_pending_world_id);
        thumbnail_trace("write", s_save_screen_deferred, s_clean_frame_ready, s_pending_world_id, saved);
    }
    s_pending_world_id[0] = '\0';
    wt_thumbnail_finish_deferred_save();
}

static void on_pause_render(void *screen, u32 touch_x, u32 touch_y, u32 mask) {
    if (!s_save_screen_deferred) {
        reinterpret_cast<void (*)(void *, u32, u32, u32)>(s_pause_render_hook.trampoline)(screen, touch_x, touch_y,
                                                                                          mask);
    }
}

int wt_thumbnail_install_ui_hooks() {
    s_pause_render_hook.target = SEAM_PauseScreen_render;
    s_pause_render_hook.replacement = reinterpret_cast<u32>(on_pause_render);
    s_pause_render_hook.expected[0] = 0xE92D41F0u;
    s_pause_render_hook.expected[1] = 0xE3130040u;
    if (s->host.install_hook(&s_pause_render_hook)) {
        return -1;
    }

    s_frame_submit_hook.target = SEAM_DisplayContext_submitFrame;
    s_frame_submit_hook.replacement = reinterpret_cast<u32>(on_frame_submit);
    s_frame_submit_hook.expected[0] = 0xE92D47F0u;
    s_frame_submit_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&s_frame_submit_hook)) {
        s->host.remove_hook(&s_pause_render_hook);
        zero(&s_pause_render_hook, sizeof(s_pause_render_hook));
        return -2;
    }

    s_push_saving_screen_hook.target = SEAM_PushSavingScreen;
    s_push_saving_screen_hook.replacement = reinterpret_cast<u32>(on_push_saving_screen);
    s_push_saving_screen_hook.expected[0] = 0xE92D43F0u;
    s_push_saving_screen_hook.expected[1] = 0xE24DD00Cu;
    if (s->host.install_hook(&s_push_saving_screen_hook)) {
        s->host.remove_hook(&s_frame_submit_hook);
        s->host.remove_hook(&s_pause_render_hook);
        zero(&s_frame_submit_hook, sizeof(s_frame_submit_hook));
        zero(&s_pause_render_hook, sizeof(s_pause_render_hook));
        return -3;
    }

    if (wt_thumbnail_ui_install()) {
        s->host.remove_hook(&s_push_saving_screen_hook);
        s->host.remove_hook(&s_frame_submit_hook);
        s->host.remove_hook(&s_pause_render_hook);
        zero(&s_push_saving_screen_hook, sizeof(s_push_saving_screen_hook));
        zero(&s_frame_submit_hook, sizeof(s_frame_submit_hook));
        zero(&s_pause_render_hook, sizeof(s_pause_render_hook));
        return -4;
    }
    return 0;
}

void wt_thumbnail_remove_ui_hooks() {
    wt_thumbnail_ui_remove();
    if (s_push_saving_screen_hook.trampoline) {
        s->host.remove_hook(&s_push_saving_screen_hook);
    }
    if (s_frame_submit_hook.trampoline) {
        s->host.remove_hook(&s_frame_submit_hook);
    }
    if (s_pause_render_hook.trampoline) {
        s->host.remove_hook(&s_pause_render_hook);
    }
    zero(&s_push_saving_screen_hook, sizeof(s_push_saving_screen_hook));
    zero(&s_frame_submit_hook, sizeof(s_frame_submit_hook));
    zero(&s_pause_render_hook, sizeof(s_pause_render_hook));
    wt_thumbnail_invalidate_cache();
}
