#include "nt_secret_data.h"

/* 1:1 GML secret area table (macros_general.gml:546-553, GameCont/Other_5.gml:30-116). */
const NtSecretRouteDef nt_secret_routes[8] = {
    { 100, "area_vault", "CROWN VAULT", "BOVEDA DE CORONAS",
      3, 2u, -1, 0u, 1u, 0u, NT_PORTAL_EXIT_PROTO, NT_PORTAL_EXIT_NORMAL,
      "ProtoStatue/Destroy_0.gml:12-20, GameCont/Other_5.gml:85-87" },
    { 101, "area_oasis", "OASIS", "OASIS",
      1, 1u, 3, 3u, 1u, 0u, NT_PORTAL_EXIT_NORMAL, NT_PORTAL_EXIT_NORMAL,
      "WantBoss/Step_0.gml:12-23, BanditBoss/Destroy_0.gml:13-22, Other_5.gml:74-78" },
    { 102, "area_pizza_sewers", "PIZZA SEWERS", "ALCANTARILLAS PIZZA",
      2, 1u, 3, 1u, 1u, 0u, NT_PORTAL_EXIT_NORMAL, NT_PORTAL_EXIT_NORMAL,
      "PizzaEntrance/Collision_Explosion.gml:1-15, Other_5.gml:79-80" },
    { 103, "area_mansion", "Y.V.'S MANSION", "MANSION DE Y.V.",
      3, 1u, 3, 3u, 1u, 0u, NT_PORTAL_EXIT_NORMAL, NT_PORTAL_EXIT_NORMAL,
      "CarVenus/Collision_Shank.gml:4-12, Other_5.gml:74-78" },
    { 104, "area_cursed_caves", "CURSED CAVES", "CUEVAS MALDITAS",
      3, 3u, 5, 1u, 1u, 0u, NT_PORTAL_EXIT_NORMAL, NT_PORTAL_EXIT_NORMAL,
      "GameCont/Other_5.gml:110-111, Other_5.gml:69-70" },
    { 105, "area_jungle", "JUNGLE", "JUNGLA",
      5, 1u, 5, 3u, 1u, 0u, NT_PORTAL_EXIT_NORMAL, NT_PORTAL_EXIT_NORMAL,
      "GenCont/Destroy_0.gml:112-115, IceFlower/Step_0.gml:4-20, Other_5.gml:64-65" },
    { 106, "area_hq", "IDPD HQ", "CUARTEL IDPD",
      -1, 0u, 0, 1u, 3u, 1u, NT_PORTAL_VAN_SPAWN, NT_PORTAL_EXIT_IDPD,
      "WantVan/Step_0.gml:4-10, Van/Alarm_1-3.gml, Last/Destroy_0.gml" },
    { 107, "area_crib", "Y.V.'S CRIB", "GUARIDA DE Y.V.",
      -1, 0u, -1, 0u, 1u, 0u, NT_PORTAL_EXIT_NORMAL, NT_PORTAL_EXIT_NORMAL,
      "GameCont/Other_5.gml:30-43,58-61, VenuzTV/Destroy_0.gml:3-14" }
};
const size_t nt_secret_route_count = sizeof(nt_secret_routes) / sizeof(nt_secret_routes[0]);

const NtSecretEventDef nt_secret_events[NT_SEVENT_COUNT] = {
    { NT_SEVENT_CAN_OASIS, "CanOasis", "OASIS TRIGGER (1-1)", "DISPARADOR OASIS (1-1)",
      1, 1u, 101, "Open all chests >98% enemies", "Abrir cofres >98% enemigos",
      "WantBoss/Step_0.gml:12-23" },
    { NT_SEVENT_PIZZA_ENTRANCE, "PizzaEntrance", "PIZZA SEWER GRATE (2-1)", "REJILLA PIZZA (2-1)",
      2, 1u, 102, "Explode grate (no Mom)", "Explotar rejilla (sin Mom)",
      "PizzaEntrance/Collision_Explosion.gml:1-15" },
    { NT_SEVENT_CAR_VENUS, "CarVenus", "GOLDEN CAR (3-1)", "AUTO DORADO (3-1)",
      3, 1u, 103, "Hit with Screwdriver", "Golpear con Destornillador",
      "CarVenus/Collision_Shank.gml:4-12" },
    { NT_SEVENT_PROTO_STATUE, "ProtoStatue", "PROTO STATUE (3-2/5-2)", "ESTATUA PROTO (3-2/5-2)",
      3, 2u, 100, "Feed >24 rads & destroy", "Cargar >24 rads y destruir",
      "ProtoStatue/Step_0.gml:4-13, Destroy_0.gml:12-20" },
    { NT_SEVENT_ICE_FLOWER, "IceFlower", "ICE FLOWER (5-1)", "FLOR DE HIELO (5-1)",
      5, 1u, 105, "Feed 4x with Last Wish", "Alimentar 4x con Last Wish",
      "IceFlower/Step_0.gml:4-20" },
    { NT_SEVENT_VAN_BOARDING, "Van", "IDPD VAN (L1+)", "FURGONETA IDPD (L1+)",
      1, 1u, 106, "Board Van while door open", "Subir a Van con puerta abierta",
      "Van/Alarm_1-3.gml" },
    { NT_SEVENT_VENUZ_TV, "VenuzTV", "VENUZ TV -> YVBOSS (107)", "TV VENUZ -> YVBOSS (107)",
      107, 1u, 107, "Destroy VenuzTV (1000 HP)", "Destruir VenuzTV (1000 HP)",
      "VenuzTV/Destroy_0.gml:3-14" },
    { NT_SEVENT_THRONE_STATUE, "ThroneStatue", "THRONE PILLAR (7-3)", "PILAR DEL TRONO (7-3)",
      7, 3u, 7, "Throne breaks -> Guardian", "Trono rompe -> Guardian",
      "ThroneStatue/Step_1.gml:4-11, Destroy_0.gml:5-7" }
};

const NtSecretRouteDef *nt_secret_route_find_area(int16_t area_id)
{
    size_t i;
    for (i = 0u; i < nt_secret_route_count; ++i) {
        if (nt_secret_routes[i].area_id == area_id) return &nt_secret_routes[i];
    }
    return NULL;
}

const NtSecretRouteDef *nt_secret_route_by_index(size_t index)
{
    if (index >= nt_secret_route_count) return NULL;
    return &nt_secret_routes[index];
}

const NtSecretEventDef *nt_secret_event_by_kind(uint8_t kind)
{
    if (kind >= (uint8_t)NT_SEVENT_COUNT) return NULL;
    return &nt_secret_events[kind];
}
