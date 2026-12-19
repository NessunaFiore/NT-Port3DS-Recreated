#include "nt_portal_data.h"
#include <string.h>

/* Auto-generated from nt-recreated-public by tools/generate_portal_data.py. */
const NtPortalDef nt_portal_defs[NT_PORTAL_KIND_COUNT] = {
    { NT_PORTAL_CLEAR, "PortalClear", "sprPortalClear", "sprPortalClear", "", 1u, 1u, 0u, 0.0f, 32.0f, 0.0f, 0.0f, 5u, false, true, "objects/GenCont/Destroy_0.gml:68, objects/PortalClear/Create_0.gml:1, Collision_Wall.gml:4", "" },
    { NT_PORTAL_EXIT_NORMAL, "Portal", "sprPortalSpawn", "sprPortal", "sprPortalDisappear", 2u, 4u, 9u, 0.4f, 32.0f, 72.0f, 96.0f, 0u, true, true, "objects/Portal/Create_0.gml:1-56, Step_0.gml:9-49, Collision_Player.gml:4-34, Other_7.gml:1-34", "" },
    { NT_PORTAL_EXIT_IDPD, "PopoPortal", "sprPortalSpawn", "sprPopoPortal", "sprPopoPortalDisappear", 2u, 5u, 6u, 0.4f, 32.0f, 72.0f, 96.0f, 0u, true, true, "objects/Corpse/Alarm_0.gml:26-28, objects/Portal/Other_7.gml:10, Step_0.gml:28", "" },
    { NT_PORTAL_EXIT_PROTO, "ProtoPortal", "sprPortalSpawn", "sprProtoPortal", "sprProtoPortalDisappear", 2u, 4u, 9u, 0.4f, 32.0f, 72.0f, 96.0f, 0u, true, true, "objects/ProtoStatue/Destroy_0.gml:13-15, objects/CrownPickup/Collision_Player.gml:19", "" },
    { NT_PORTAL_BIG, "BigPortal", "sprBigPortalSpawn", "sprBigPortal", "sprBigPortalDisappear", 12u, 4u, 12u, 0.4f, 48.0f, 72.0f, -1.0f, 0u, true, true, "objects/BigPortal/Step_0.gml:12-62, Other_7.gml:1-25, NothingDeath/Alarm_1.gml:1", "" },
    { NT_PORTAL_IDPD_SPAWN, "IDPDSpawn", "sprIDPDPortalCharge", "sprIDPDPortalCharge", "sprIDPDPortalClose", 4u, 4u, 14u, 0.4f, 32.0f, 0.0f, 0.0f, 40u, false, true, "objects/IDPDSpawn/Create_0.gml:26-36, Alarm_0.gml:1-3, Alarm_1.gml:1-48", "" },
    { NT_PORTAL_VAN_SPAWN, "VanSpawn", "sprVanPortalStart", "sprVanPortalStart", "sprVanPortalClose", 2u, 2u, 14u, 0.4f, 64.0f, 0.0f, 0.0f, 40u, false, true, "objects/VanSpawn/Create_0.gml:36-41, Alarm_0.gml:1-3, Alarm_1.gml:1-6", "" },
};
const size_t nt_portal_def_count = sizeof(nt_portal_defs) / sizeof(nt_portal_defs[0]);

const NtPortalDef *nt_portal_def_get(NtPortalKind kind) {
    if ((unsigned)kind < (unsigned)NT_PORTAL_KIND_COUNT) return &nt_portal_defs[kind];
    return NULL;
}

const NtPortalDef *nt_portal_def_find(const char *name) {
    size_t i;
    if (!name) return NULL;
    for (i = 0; i < nt_portal_def_count; ++i) {
        if (strcmp(nt_portal_defs[i].name, name) == 0) return &nt_portal_defs[i];
    }
    return NULL;
}
