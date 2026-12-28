#pragma once

#include "ol/types.hpp"

/* Auto-generated from VI-Emotes vi_emotes_rdr.luau: all 15 group/squad/trail emotes & touch IK windows. */

struct ViGroupRole {
    const char *clip;
    float x;     /* metres right of leader */
    float y;     /* metres forward of leader */
    float yaw;   /* degrees CCW relative to leader */
    uint8_t trail;
    int8_t touchSideA; /* -1 none, 0 left, 1 right */
    int8_t touchSideB; /* -1 none, 0 left, 1 right */
    float t0;
    float t1;
    float lead;
    float tail;
};

struct ViGroupEmote {
    const char *id;
    const char *soloClip; /* waiting pose when no partner is near, or nullptr */
    const ViGroupRole *roles;
    int32_t roleCount;
};

inline constexpr ViGroupRole kGroupRoles_nevercantell[] = {
    {"nevercantell_j1", 0.000F, 1.150F, 180.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
};

inline constexpr ViGroupRole kGroupRoles_gogopowerrangers[] = {
    {"gogopowerrangers_black", 1.350F, -0.950F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"gogopowerrangers_yellow", -1.350F, -0.950F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"gogopowerrangers_pink", 0.720F, -1.850F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"gogopowerrangers_blue", -0.720F, -1.850F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
};

inline constexpr ViGroupRole kGroupRoles_bearhug[] = {
    {"bearhug_j1", 0.020F, 1.100F, 180.0F, 0U, 1, -1, 1.20F, 2.76F, 0.26F, 0.26F},
};

inline constexpr ViGroupRole kGroupRoles_highfive[] = {
    {"highfive", 0.750F, 0.700F, 140.0F, 0U, 1, 1, 0.58F, 0.74F, 0.32F, 0.30F},
};

inline constexpr ViGroupRole kGroupRoles_fusionhah[] = {
    {"fusionhah_j1", -1.350F, 0.000F, 0.0F, 0U, 1, 0, 4.05F, 5.75F, 0.40F, 0.30F},
};

inline constexpr ViGroupRole kGroupRoles_lastforever[] = {
    {"lastforever_j1", 1.500F, 0.000F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
};

inline constexpr ViGroupRole kGroupRoles_shakesplit[] = {
    {"shakesplit_j1", 0.000F, 1.100F, 180.0F, 0U, 1, 1, 0.85F, 1.88F, 0.35F, 0.30F},
};

inline constexpr ViGroupRole kGroupRoles_feelit[] = {
    {"feelit_j1", 0.000F, 1.000F, 180.0F, 0U, 0, 1, 0.90F, 2.95F, 0.30F, 0.25F},
};

inline constexpr ViGroupRole kGroupRoles_fistbump[] = {
    {"fistbump_j1", 0.040F, 1.400F, 180.0F, 0U, 1, 1, 0.70F, 0.85F, 0.30F, 0.30F},
};

inline constexpr ViGroupRole kGroupRoles_boop[] = {
    {"boop_j1", 0.000F, 1.000F, 180.0F, 0U, 1, -1, 2.55F, 2.75F, 0.35F, 0.30F},
};

inline constexpr ViGroupRole kGroupRoles_illegal[] = {
    {"illegal_j1", 0.020F, 1.300F, 180.0F, 0U, 1, 1, 0.00F, 6.76F, 0.30F, 0.30F},
};

inline constexpr ViGroupRole kGroupRoles_bazooka[] = {
    {"bazooka_j1", -0.820F, 0.000F, 0.0F, 0U, 1, 1, 4.70F, 5.20F, 0.30F, 0.25F},
};

inline constexpr ViGroupRole kGroupRoles_businessupfront[] = {
    {"businessupfront_j1", 0.000F, 1.350F, 180.0F, 0U, 1, 1, 0.60F, 1.25F, 0.30F, 0.25F},
};

inline constexpr ViGroupRole kGroupRoles_toonystride[] = {
    {"toonystride", 0.000F, -1.100F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -2.200F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -3.300F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -4.400F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -5.500F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -6.600F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -7.700F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -8.800F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -9.900F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -11.000F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -12.100F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -13.200F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -14.300F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -15.400F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -16.500F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -17.600F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -18.700F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -19.800F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -20.900F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -22.000F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -23.100F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -24.200F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -25.300F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -26.400F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -27.500F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -28.600F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -29.700F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -30.800F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -31.900F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -33.000F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -34.100F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -35.200F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -36.300F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -37.400F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -38.500F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -39.600F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -40.700F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -41.800F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -42.900F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -44.000F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -45.100F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -46.200F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -47.300F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -48.400F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -49.500F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -50.600F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -51.700F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -52.800F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -53.900F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"toonystride", 0.000F, -55.000F, 0.0F, 1U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
};

inline constexpr ViGroupRole kGroupRoles_byebyebye[] = {
    {"byebyebye", 1.200F, -0.800F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"byebyebye", -1.200F, -0.800F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"byebyebye", 2.400F, -1.600F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
    {"byebyebye", -2.400F, -1.600F, 0.0F, 0U, -1, -1, 0.00F, 0.00F, 0.30F, 0.25F},
};

inline constexpr ViGroupEmote kViGroupEmotes[] = {
    {"nevercantell", nullptr, kGroupRoles_nevercantell, static_cast<int32_t>(sizeof(kGroupRoles_nevercantell) / sizeof(kGroupRoles_nevercantell[0]))},
    {"gogopowerrangers", nullptr, kGroupRoles_gogopowerrangers, static_cast<int32_t>(sizeof(kGroupRoles_gogopowerrangers) / sizeof(kGroupRoles_gogopowerrangers[0]))},
    {"bearhug", "bearhug_wait", kGroupRoles_bearhug, static_cast<int32_t>(sizeof(kGroupRoles_bearhug) / sizeof(kGroupRoles_bearhug[0]))},
    {"highfive", "highfive_wait", kGroupRoles_highfive, static_cast<int32_t>(sizeof(kGroupRoles_highfive) / sizeof(kGroupRoles_highfive[0]))},
    {"fusionhah", "fusionhah_wait", kGroupRoles_fusionhah, static_cast<int32_t>(sizeof(kGroupRoles_fusionhah) / sizeof(kGroupRoles_fusionhah[0]))},
    {"lastforever", nullptr, kGroupRoles_lastforever, static_cast<int32_t>(sizeof(kGroupRoles_lastforever) / sizeof(kGroupRoles_lastforever[0]))},
    {"shakesplit", "shakesplit_wait", kGroupRoles_shakesplit, static_cast<int32_t>(sizeof(kGroupRoles_shakesplit) / sizeof(kGroupRoles_shakesplit[0]))},
    {"feelit", nullptr, kGroupRoles_feelit, static_cast<int32_t>(sizeof(kGroupRoles_feelit) / sizeof(kGroupRoles_feelit[0]))},
    {"fistbump", "fistbump_wait", kGroupRoles_fistbump, static_cast<int32_t>(sizeof(kGroupRoles_fistbump) / sizeof(kGroupRoles_fistbump[0]))},
    {"boop", "boop_wait", kGroupRoles_boop, static_cast<int32_t>(sizeof(kGroupRoles_boop) / sizeof(kGroupRoles_boop[0]))},
    {"illegal", "illegal_wait", kGroupRoles_illegal, static_cast<int32_t>(sizeof(kGroupRoles_illegal) / sizeof(kGroupRoles_illegal[0]))},
    {"bazooka", nullptr, kGroupRoles_bazooka, static_cast<int32_t>(sizeof(kGroupRoles_bazooka) / sizeof(kGroupRoles_bazooka[0]))},
    {"businessupfront", "businessupfront_wait", kGroupRoles_businessupfront, static_cast<int32_t>(sizeof(kGroupRoles_businessupfront) / sizeof(kGroupRoles_businessupfront[0]))},
    {"toonystride", nullptr, kGroupRoles_toonystride, static_cast<int32_t>(sizeof(kGroupRoles_toonystride) / sizeof(kGroupRoles_toonystride[0]))},
    {"byebyebye", nullptr, kGroupRoles_byebyebye, static_cast<int32_t>(sizeof(kGroupRoles_byebyebye) / sizeof(kGroupRoles_byebyebye[0]))},
};
inline constexpr int32_t kViGroupEmoteCount = static_cast<int32_t>(sizeof(kViGroupEmotes) / sizeof(kViGroupEmotes[0]));

inline const ViGroupEmote *findViGroupEmote(const char *id) {
    for (int32_t i = 0; i < kViGroupEmoteCount; ++i) {
        const char *a = kViGroupEmotes[i].id;
        const char *b = id;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == '\0' && *b == '\0') return &kViGroupEmotes[i];
    }
    return nullptr;
}
