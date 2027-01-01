#ifndef BANJO_KAZOOIE_CCW_CH_ZUBBAHONEYLUMP_H
#define BANJO_KAZOOIE_CCW_CH_ZUBBAHONEYLUMP_H

typedef struct{
    ActorMarker *jiggyMarker;
    s32 spawnedZubbaCount;
    s32 zubbasDefeated;
    f32 unkC; // time related
}ActorLocal_CCW_160;

enum chZubbaFight_State_e {
    CH_ZUBBA_FIGHT_STATE_0_NOT_INIT,
    CH_ZUBBA_FIGHT_STATE_1_IDLE,
    CH_ZUBBA_FIGHT_STATE_2_DIALOG,
    CH_ZUBBA_FIGHT_STATE_3_FIGHT,
    CH_ZUBBA_FIGHT_STATE_4_FIGHT_COMPLETE
};

#endif
