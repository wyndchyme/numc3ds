#include "../include/numc3ds_diagnostics.h"
#include "../diagnostics/sd_logger.h"
#include "external_loader.h"
#include "../include/numc3ds_loader_bridge.h"
#include "seams.h"
#include "../include/numc3ds_ui.h"
#include "ui_catalogue.h"
#include "ui/vanilla/main_menu_buttons.h"
#include "numc3ds_build.h"
#include "../include/numc3ds_resources.h"
#include "resourcepack/pack_extensions.h"
#include "hook_manager.h"
#include "../include/numc3ds_hooks.h"
#include "ui/framework/ui_public_bridge.h"

static_assert(sizeof(NuMC3DS_LoaderBridge) == 36, "external loader ABI size");

static const NuMC3DS_DiagnosticsV1 diagnostics_service = {sizeof(NuMC3DS_DiagnosticsV1), NUMC3DS_DIAGNOSTICS_VERSION,
                                                          sd_logger_enabled};

static const NuMC3DS_UiServiceV2 ui_service = {sizeof(NuMC3DS_UiServiceV2), NUMC3DS_UI_VERSION, ui_catalogue_show,
                                               NUMC3DS_BUILD_LABEL, main_menu_buttons_set};
static const NuMC3DS_HookServiceV1 hook_service = {sizeof(NuMC3DS_HookServiceV1), NUMC3DS_HOOK_VERSION,
                                                   hook_manager_install_layer, hook_manager_patch_call};

static const void *query_service(u32 service, u32 version) {
    if (service == NUMC3DS_DIAGNOSTICS_SERVICE && version == NUMC3DS_DIAGNOSTICS_VERSION) {
        return &diagnostics_service;
    }
    if (service == NUMC3DS_UI_FRAMEWORK_SERVICE && version == NUMC3DS_UI_FRAMEWORK_VERSION) {
        return ui_public_bridge();
    }
    if (service == NUMC3DS_RESOURCE_SERVICE && version == NUMC3DS_RESOURCE_VERSION) {
        return pack_extensions_service();
    }
    if (service == NUMC3DS_HOOK_SERVICE && version == NUMC3DS_HOOK_VERSION) {
        return &hook_service;
    }
    return service == NUMC3DS_UI_SERVICE && version == NUMC3DS_UI_VERSION ? &ui_service : nullptr;
}

void external_loader_failed() {
    volatile NuMC3DS_LoaderBridge *bridge =
        reinterpret_cast<volatile NuMC3DS_LoaderBridge *>(SEAM_ExternalLoader_bridge);
    if (bridge->magic == NUMC3DS_LOADER_MAGIC && bridge->abi == NUMC3DS_LOADER_ABI && bridge->size == sizeof(*bridge) &&
        bridge->initialized) {
        bridge->initialized(1, 0, 0);
    }
}

void external_loader_initialized(const NuMC3DS_HostAbi *host) {
    volatile NuMC3DS_LoaderBridge *bridge =
        reinterpret_cast<volatile NuMC3DS_LoaderBridge *>(SEAM_ExternalLoader_bridge);
    if (bridge->magic == NUMC3DS_LOADER_MAGIC && bridge->abi == NUMC3DS_LOADER_ABI && bridge->size == sizeof(*bridge) &&
        bridge->initialized) {
        bridge->query_service = query_service;
        bridge->initialized(0, host->module_base, host->module_size);
    }
}

const char *external_loader_build_label() {
    volatile NuMC3DS_LoaderBridge *bridge =
        reinterpret_cast<volatile NuMC3DS_LoaderBridge *>(SEAM_ExternalLoader_bridge);
    if (bridge->magic != NUMC3DS_LOADER_MAGIC || bridge->abi != NUMC3DS_LOADER_ABI || bridge->size != sizeof(*bridge) ||
        !bridge->initialized || !bridge->build_label || !bridge->build_label_bytes || bridge->build_label_bytes >= 48 ||
        bridge->build_label[bridge->build_label_bytes] != '\0') {
        return nullptr;
    }
    return bridge->build_label;
}
