/* mobility.c: Mobility Pack Tweaks (standalone; also part of the Stardust Balance Patch's Helldiver module).
 *
 * Stationary reloads in flight (1.4.0-beta-81): the old game let a jump pack's flight be used to reload a stationary-
 * reload support weapon (tap reload after taking off). game.dll 25480438 blocks it in three places (found by
 * hariyomari's Flexible Stationary Reloads, a HellForge mod, read for research; its patches are made here the same
 * way, for the jump pack's flight only, not dives):
 *   CanReload (0x775580) builds a set of blocking avatar states (0x775800..0x775829: 66 airborne, 98 jump pack
 *     thrusting, 101 diving, 97 jump pack in the air) and refuses while the avatar (avatar manager 0x3326D20, its
 *     state bits at +0x53E880 + 0x1238 x index, 192 bits) has any. Here every slot is 101: only diving still blocks.
 *   then the movement record's +0x0F (manager 0x3326558, map +0x48A0, records [+0x48C8] of 0x84) refuses (0x7758BC):
 *     the jump is no longer refused by it.
 *   the reload button's handler skips a stationary reload in state 69 (0xA7C364: jnz -> jmp), and the stationary
 *     reload's cancel rule ends it when state 20 comes on (data 0x22510E0: 20 -> 0).
 * HellForge puts every byte back as the game had it when the mod is taken out.
 *
 * Beta 81's log: the hover pack reloads in flight with these too (its flight is state 66 and 97 as the jump pack's). */
#include "hellforge_mod.h"
#include <stdio.h>
#include <string.h>


static HfMod* g_mod;
static const HfApi* g_hf;
static uintptr_t g_game;

/* ---- the patches ---- */
typedef struct { uint32_t rva; uint8_t size; uint8_t vanilla[12]; uint8_t ours[12]; const char* what; } MbPatch;
static const MbPatch kPatches[] = {
    {0x775800u, 9, {0x48, 0xC7, 0x44, 0x24, 0x68, 0x42, 0, 0, 0}, {0x48, 0xC7, 0x44, 0x24, 0x68, 0x65, 0, 0, 0}, "blocking state 66 (airborne) -> 101 (diving)"},
    {0x775812u, 9, {0x48, 0xC7, 0x44, 0x24, 0x70, 0x62, 0, 0, 0}, {0x48, 0xC7, 0x44, 0x24, 0x70, 0x65, 0, 0, 0}, "blocking state 98 (jump pack thrusting) -> 101"},
    {0x775820u, 9, {0x48, 0xC7, 0x44, 0x24, 0x78, 0x65, 0, 0, 0}, {0x48, 0xC7, 0x44, 0x24, 0x78, 0x65, 0, 0, 0}, "blocking state 101 (diving), kept"},
    {0x775829u, 12, {0x48, 0xC7, 0x84, 0x24, 0x80, 0, 0, 0, 0x61, 0, 0, 0}, {0x48, 0xC7, 0x84, 0x24, 0x80, 0, 0, 0, 0x65, 0, 0, 0}, "blocking state 97 (jump pack in the air) -> 101"},
    {0x7758BCu, 6, {0x0F, 0x85, 0x5B, 0xFD, 0xFF, 0xFF}, {0x66, 0x0F, 0x1F, 0x44, 0x00, 0x00}, "the movement record's +0x0F check"},
    {0xA7C364u, 6, {0x44, 0x38, 0x68, 0x01, 0x75, 0x60}, {0x44, 0x38, 0x68, 0x01, 0xEB, 0x60}, "the reload button's state 69 check"},
    {0x22510E0u, 4, {0x14, 0, 0, 0}, {0, 0, 0, 0}, "the stationary reload's cancel rule (state 20)"},
};
#define MB_PATCHES (sizeof kPatches / sizeof kPatches[0])

/* Packs while carrying (1.4.0-beta-82): carrying a two-handed object (beta 81's log: a platinum bar) puts the avatar in
 * state 88. The pack actions refuse to start, and stop, on a mask of avatar states (bits 64-127, the avatar's second
 * state word) that has bit 24 (state 88): the jump pack / hover pack action (the avatar's +0xB68: can start 0xA635E0,
 * started by 0xA63F20, which activates the pack; beta 81's log: both packs from 0xA649C3) and the action at +0xB80
 * (can start 0xA4F0D0, started by 0xA4F630: the warp pack, confirmed by beta 82's log). Each mask is inlined in
 * the code and kept in a data table; every copy loses bit 24, so state 88 no longer stops them.
 * Warping while carrying (beta 86): the carry is the avatar's action at +0xD74 (pick up 0xA45750, put down 0xA45BE0).
 * When states are added, 0xA45230 puts the object down if one is in its mask (0xA45258, and in data 0x2251620), which
 * has state 99, the warp's (beta 83-85's logs): both copies lose it, so the object stays in hand through a warp. */
static const struct { uint32_t rva; uint64_t mask; const char* what; } kMasks[] = {
    {0xA63693u, 0x019D1A31A1284000ull, "jump/hover pack: can start"},
    {0xA6370Cu, 0x019D1A31A1284000ull, "jump/hover pack: stop on new states"},
    {0xA6375Eu, 0x019D1A31A1284000ull, "jump/hover pack: interrupt"},
    {0xA3F959u, 0x019D1A31A1284000ull, "jump/hover pack: states changed"},
    {0x224FF80u, 0x019D1A31A1284000ull, "jump/hover pack: rule data"},
    {0x2250500u, 0x019D1A31A1284000ull, "jump/hover pack: rule data 2"},
    {0xA4F183u, 0x01991A11A1280000ull, "action +0xB80 (warp pack): can start"},
    {0x2250660u, 0x01991A11A1280000ull, "action +0xB80 (warp pack): rule data"},
    {0xA3F9A5u, 0x01991A31A1280000ull, "action +0xB80 (warp pack): states changed"},
    {0xA4F1FCu, 0x01991A31A1280000ull, "action +0xB80 (warp pack): stop"},
    {0xA4F25Au, 0x01991A31A1280000ull, "action +0xB80 (warp pack): stop 2"},
    {0x22515D8u, 0x01991A31A1280000ull, "action +0xB80 (warp pack): rule data 2"},
    {0xA45258u, 0x04111A1884904600ull, "carrying: ends on these new states"},
    {0x2251620u, 0x04111A1884904600ull, "carrying: rule data"},
};
#define MB_MASKS (sizeof kMasks / sizeof kMasks[0])
#define MB_CARRY_BIT (1ull << 24)   /* state 88 in the second state word */
#define MB_WARP_BIT (1ull << 35)    /* state 99 (warping) in the second state word */
static uint64_t Cleared(uint64_t mask) { return mask == 0x04111A1884904600ull ? mask & ~MB_WARP_BIT : mask & ~MB_CARRY_BIT; }
static int g_reviewed = -1, g_on;

static int Reviewed(void)
{
    for (size_t i = 0; i < MB_PATCHES; i++)
    {
        uint8_t now[12];
        if (g_hf->read(g_game + kPatches[i].rva, now, kPatches[i].size)) return 0;
        if (memcmp(now, kPatches[i].vanilla, kPatches[i].size) && memcmp(now, kPatches[i].ours, kPatches[i].size))
        {
            g_hf->log(g_mod, "game.dll+0x%X (%s) is not the reviewed code (another mod, such as Flexible Stationary Reloads, or a game update): "
                "no stationary reloads in flight", kPatches[i].rva, kPatches[i].what);
            return 0;
        }
    }
    for (size_t i = 0; i < MB_MASKS; i++)
    {
        uint64_t now = 0;
        if (g_hf->read(g_game + kMasks[i].rva, &now, 8)) return 0;
        if (now != kMasks[i].mask && now != Cleared(kMasks[i].mask))
        {
            g_hf->log(g_mod, "game.dll+0x%X (%s) is not the reviewed mask (%016llX): packs stay blocked while carrying, and no stationary reloads in flight",
                kMasks[i].rva, kMasks[i].what, (unsigned long long)now);
            return 0;
        }
    }
    return 1;
}

static void Set(int on)
{
    int failed = 0;
    for (size_t i = 0; i < MB_PATCHES; i++)
        failed += g_hf->write(g_game + kPatches[i].rva, on ? kPatches[i].ours : kPatches[i].vanilla, kPatches[i].size) != 0;
    for (size_t i = 0; i < MB_MASKS; i++)
    {
        uint64_t v = on ? Cleared(kMasks[i].mask) : kMasks[i].mask;
        failed += g_hf->write(g_game + kMasks[i].rva, &v, 8) != 0;
    }
    g_on = on;
    g_hf->log(g_mod, "stationary reloads in flight, and mobility packs and warps while carrying %s%s", on ? "on" : "off (the game's)", failed ? " (some bytes could not be written)" : "");
}

void mobility_init(HfMod* mod, const HfApi* hf)
{
    g_mod = mod;
    g_hf = hf;
    size_t size = 0;
    g_game = hf->module_base("game.dll", &size);
}

void mobility_tick(HfMod* mod, float dt)
{
    (void)mod;
    (void)dt;
    if (!g_hf || !g_game) return;
    if (g_reviewed < 0) g_reviewed = Reviewed();
    int want = g_reviewed != 0;
    if (want != g_on) Set(want);
}
