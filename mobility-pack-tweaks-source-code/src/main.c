/* Mobility Pack Tweaks: HellForge entry point (game build 25480438). */
#include "hellforge_mod.h"
#include <string.h>

void mobility_init(HfMod* mod, const HfApi* hf);   /* mobility.c */
void mobility_tick(HfMod* mod, float dt);

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    mobility_tick(mod, dt);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    if (api->version < 9) return 1;
    if (strcmp(api->build_id(), "25480438")) { api->log(mod, "game build %s: offsets are for 25480438, not loaded", api->build_id()); return 1; }
    mobility_init(mod, api);
    api->on_game_thread(mod, Tick, NULL);
    return 0;
}
