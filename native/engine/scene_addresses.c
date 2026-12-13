/* US Rev 0 identities recorded by the host Director. These are serialized
 * into emulated records and draw plans, never dereferenced on the host. */
#include "game/director/scene_schedule.h"

const uint32_t lordly_actor_draw_callback = 0x8022f2ccU;
const uint32_t lordly_dialogue_display_list = 0x801869c8U;

uint32_t lordly_scene_service_address(LordlySceneService service) {
    static const uint32_t addresses[LORDLY_SCENE_SERVICE_COUNT] = {
        0x8022CBD4U, 0x8023C71CU, 0x8023EAD0U, 0x8023A7F4U, 0x802401B4U, 0x80241610U,
        0x8024049CU, 0x8023BDDCU, 0x80227694U, 0x8022AE84U, 0x802316C0U, 0x8022CF60U,
        0x80230FD4U, 0x8023E354U, 0x801C3D64U, 0x80239AF8U, 0x8023DAC4U, 0x802282B8U,
        0x80230B60U, 0x802345E0U, 0x80234770U, 0x80178E30U};
    return service >= 0 && service < LORDLY_SCENE_SERVICE_COUNT ? addresses[service] : 0;
}
