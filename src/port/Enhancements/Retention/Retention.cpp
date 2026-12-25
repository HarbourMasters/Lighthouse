// Helpers shared by the note, jinjo and consumable retention systems.
//
// libultraship must precede the decomp headers: core2/timedfunc.h (via functions.h) defines a
// C-compat `reinterpret_cast` macro that breaks the MSVC C++ standard library.
#include <libultraship/libultraship.h>
#include "port/Enhancements/Retention/Retention.h"
#include "port/Rando/Rando.h" // gameFile_saveData, FILE_TYPE_SAVE_RANDO
#include "port/Save/SaveManager.h"

#include "functions.h"
extern "C" {
#include "enums.h"

extern f32 gBundle_randomVelocity;
f32 randf(void);
}

#define BUNDLE_STATE_DEFAULT 1

typedef struct {
    s32 index;
    s16 flags;
    s16 unk6;
    f32 position[3];
    f32 velocity[3];
    f32 yaw;
    f32 yaw_speed;
    f32 elapsed_time;
    u8 unk2C;
    u8 unk2D;
    u8 unk2E;
    u8 state;
} Bundle;

static f32 baseSpeed = 400.0f;

namespace retention {

bool systemActive() {
    int32_t slot = SaveManager_GetActiveSlot();
    if (slot < 0 || gameFile_saveData[slot].shipSaveData.fileType == FILE_TYPE_SAVE_RANDO) {
        return false;
    }
    return !func_802E4A08();
}

} // namespace retention

void ApplyBundleActorPhysics(Actor* actor, int32_t bundle_id, BundleInfo* bundle_info, f32 bundleYaw) {
    actor->is_bundle = true;
    Bundle* bundle = (Bundle*)&actor->unkBC;

    bundle->index = bundle_id;
    bundle->state = BUNDLE_STATE_DEFAULT;
    bundle->unk6 = 1;

    ml_vec3f_copy(bundle->position, actor->position);
    ml_vec3f_copy(actor->position, bundle->position);

    if (gBundle_randomVelocity != 1.0f) {
        bundle->velocity[0] = bundle_info->velocity_x * gBundle_randomVelocity;
        bundle->velocity[1] = bundle_info->velocity_y + randf2(0.0f, bundle_info->randomVelocity_y);
        bundle->velocity[2] = bundle_info->velocity_z * gBundle_randomVelocity;
        gBundle_randomVelocity = 1.0f;
    } else {
        bundle->velocity[0] = bundle_info->velocity_x + randf2(0.0f, bundle_info->randomVelocity_x);
        bundle->velocity[1] = bundle_info->velocity_y + randf2(0.0f, bundle_info->randomVelocity_y);
        bundle->velocity[2] = bundle_info->velocity_z + randf2(0.0f, bundle_info->randomVelocity_z);
    }

    ml_vec3f_yaw_rotate_copy(bundle->velocity, bundle->velocity, bundleYaw);

    bundle->yaw_speed = (baseSpeed *= -1.0f);

    float targetYaw = (bundle_info->flags & 0x20) ? bundle_info->yaw : randf2(0.0f, 360.0f);
    actor->yaw = bundle->yaw = targetYaw;

    bundle->elapsed_time = 0.0f;
    bundle->unk2C = 0;
    bundle->unk2D = 1;
    bundle->flags = bundle_info->flags;
    bundle->unk2E = (bundle_info->flags & 0x1) ? (randf() > 0.5f) : 0;

    if (bundle_info->flags & 0x200) {
        actor->unk5C = bundle->position[1];
    }
}
