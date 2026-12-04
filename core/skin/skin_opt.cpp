#include "skin_opt.h"
#include "../../state.h"
#include "../../seams.h"

using SkinRepoLoadJsonFn = int (*)(void *repo, const void *path_obj);

constinit static NuMC3DS_Hook skin_repo_load_json_hook{};
constinit static void *s_last_skin_repo{};

static int on_skin_repo_load_json(void *repo, const void *path_obj) {
    s_last_skin_repo = repo;
    return (reinterpret_cast<SkinRepoLoadJsonFn>(skin_repo_load_json_hook.trampoline))(repo, path_obj);
}

int skin_opt_install_hooks() {
    skin_repo_load_json_hook.target = SEAM_SkinRepository_loadJsonResource;
    skin_repo_load_json_hook.replacement = reinterpret_cast<u32>(on_skin_repo_load_json);
    skin_repo_load_json_hook.expected[0] = 0xE92D40F8u;
    skin_repo_load_json_hook.expected[1] = 0xE1A05000u;
    return s->host.install_hook(&skin_repo_load_json_hook);
}
