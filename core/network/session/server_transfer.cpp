#include "server_transfer.h"
#include "connection_route.h"
#include "connection_progress.h"
#include "transport_selector.h"
#include "../../game_views.h"
#include "../../hook_manager.h"
#include "../../../diagnostics/progress_trace.h"

namespace {
struct PendingTransferView {
    u8 reserved00[0x194];
    u8 pending;
    u8 reserved195[3];
    NativeGstdString address;
    u16 port;
};

static_assert(offsetof(PendingTransferView, pending) == 0x194);
static_assert(offsetof(PendingTransferView, address) == 0x198);
static_assert(offsetof(PendingTransferView, port) == 0x19C);

struct JoinContext {
    void *game;
    ConnectionRoute route;
};

struct JoinCallback {
    JoinContext *context;
    u32 reserved;
    int (*manager)(JoinCallback *, const JoinCallback *, int);
    void (*invoke)(JoinCallback *);
};

static_assert(offsetof(JoinCallback, manager) == 8);
static_assert(offsetof(JoinCallback, invoke) == 12);
static_assert(sizeof(JoinCallback) == 16);

constinit NuMC3DS_Hook frame_hook{};
constinit bool leave_requested{};

int manage_join(JoinCallback *destination, const JoinCallback *source, int operation) {
    if (operation == 1) {
        destination->context = source->context;
    } else if (operation == 2) {
        auto *context = static_cast<JoinContext *>(reinterpret_cast<void *(*)(u32, void *)>(
            SEAM_Heap_allocWithSelector)(sizeof(JoinContext), reinterpret_cast<void *>(SEAM_game_alloc_selector)));
        *context = *source->context;
        auto copy_string = reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor);
        copy_string(&context->route.host, &source->context->route.host);
        for (u32 index = 0; index < 4; index++) {
            copy_string(&context->route.strings[index], &source->context->route.strings[index]);
        }
        destination->context = context;
    } else if (operation == 3) {
        auto *context = destination->context;
        native_string_release(&context->route.host);
        for (auto &text : context->route.strings) {
            native_string_release(&text);
        }
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(context);
    }
    return 0;
}

void start_join(JoinCallback *callback) {
    auto *context = callback->context;
    progress_trace("transfer", "connect", transport_selector_server_address(), context->route.port, 0, 0);
    reinterpret_cast<void (*)(void *, ConnectionRoute *, int)>(SEAM_MinecraftGame_startNetworkSession)(
        context->game, &context->route, 0);
    progress_trace_flush();
}

void open_join_progress(JoinContext *context) {
    JoinCallback callback{.context = context, .reserved = 0, .manager = manage_join, .invoke = start_join};
    void *operation = reinterpret_cast<void *(*)(u32, void *)>(SEAM_Heap_allocWithSelector)(
        0x24, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    reinterpret_cast<void *(*)(void *, void *, const JoinCallback *)>(SEAM_WirelessJoinOperation_constructor)(
        operation, context->game, &callback);
    NativeOwnedString screen("joining_multiplayer_external_server");
    reinterpret_cast<void (*)(void *, const NativeGstdString *, void **)>(SEAM_ScreenChooser_openConnectingProgress)(
        static_cast<MinecraftGameView *>(context->game)->screen_chooser, screen.get(), &operation);
    if (operation) {
        reinterpret_cast<void (*)(void *)>((*static_cast<u32 **>(operation))[NATIVE_VTBL_DELETE])(operation);
    }
}

void process_transfer(void *game) {
    auto *pending = static_cast<PendingTransferView *>(game);
    if (!pending->pending) {
        return;
    }
    NativeOwnedString address;
    native_string_assign(address.get(), &pending->address);
    const u16 port = pending->port;
    NativeOwnedString empty;
    progress_trace("transfer", "received", address.c_str(), port, 0, 0);
    auto *view = static_cast<MinecraftGameView *>(game);
    if (view->clients_begin != view->clients_end &&
        reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getLevel)(*view->clients_begin)) {
        reinterpret_cast<void (*)(void *, int)>(SEAM_MinecraftGame_leaveGame)(game, 0);
    }
    connection_progress_begin();

    JoinContext context{.game = game,
                        .route = {.type = 1,
                                  .reserved = 0,
                                  .host = *address.get(),
                                  .port = port,
                                  .strings = {*empty.get(), *empty.get(), *empty.get(), *empty.get()},
                                  .flag = 0,
                                  .padding = {}}};
    if (transport_selector_select_external(&context.route)) {
        open_join_progress(&context);
    } else {
        progress_trace("transfer", "destination-failed", address.c_str(), port, 0, -1);
        NativeOwnedString message("disconnectionScreen.invalidIP");
        reinterpret_cast<void (*)(void *, const NativeGstdString *, const NativeGstdString *,
                                  const NativeGstdString *)>(SEAM_ScreenChooser_setDisconnectScreen)(
            view->screen_chooser, empty.get(), message.get(), empty.get());
        connection_progress_fail();
    }
    native_string_assign(&pending->address, empty.get());
    pending->port = 0;
    pending->pending = 0;
    progress_trace_flush();
}

void process_leave(void *game) {
    if (!leave_requested) {
        return;
    }
    leave_requested = false;
    auto *view = static_cast<MinecraftGameView *>(game);
    if (view->clients_begin != view->clients_end &&
        reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getLevel)(*view->clients_begin)) {
        progress_trace("disconnect", "leave-world", "", 0, 0, 0);
        reinterpret_cast<void (*)(void *, int)>(SEAM_MinecraftGame_leaveGame)(game, 0);
        progress_trace_flush();
    }
}

void frame(void *game, u32 second, u32 third, u32 fourth) {
    // MCPE consumes transfers at the next game tick, outside the old session's packet callbacks
    process_leave(game);
    process_transfer(game);
    reinterpret_cast<void (*)(void *, u32, u32, u32)>(frame_hook.trampoline)(game, second, third, fourth);
}
}  // namespace

void server_transfer_request_leave() {
    leave_requested = true;
}

int server_transfer_install() {
    return hook_install_layer_pair(&frame_hook, SEAM_RenderFrameAndDispatchClients, frame, 0xE92D4FF0u, 0xE1A04000u);
}
