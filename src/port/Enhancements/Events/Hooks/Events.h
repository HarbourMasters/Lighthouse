#pragma once

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include <libultraship/bridge/eventsbridge.h>

// Grouped by the system that listens for them. Nothing depends on the numeric values:
// every reference is by name at compile time and none are serialized, so ids can be
// added to the group they belong to rather than to the end.
typedef enum VBehaviorID {
    // Return to Lair restoration, and the pause-menu adjustments

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*struct1As` (D_8036C4E0, the main menu's options)
    VB_INIT_RETURN_TO_LAIR,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `**Gfx`
    // - `**Mtx`
    // - `**Vtx`
    // - `**GcZoombox` (the four menu boxes)
    // - `s32` (menu, promoted from `u8`)
    // - `s32` (selection, promoted from `u8`)
    VB_PAUSEMENU_DRAW_ZOOMBOXES,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_PAUSEMENU_UPDATE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (page_id)
    VB_PAUSEMENU_PRINT_LEVEL_NAME,

    // Camera behavior

    // R held, which swings the camera behind the player.
    // #### `result`
    // ```c
    // bakey_held(BUTTON_R)
    // ```
    // #### `args`
    // - None
    VB_CAMERA_FOLLOW,

    // The screen shake added to the camera's position.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_CAMERA_APPLY_SHAKE,

    // #### `result`
    // ```c
    // !balookat_getState() && player_movementGroup() != BSGROUP_4_LOOK && batimer_get(7) == 0.0f &&
    //     bainput_should_zoom_out_camera()
    // ```
    // #### `args`
    // - None
    VB_CAMERA_CYCLE_ZOOM,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_CAMERA_SWIVEL,

    // Cutscene and celebration skips

    // #### `result`
    // ```c
    // i_ptr->unk4 != 0 && i_ptr->unkC != NULL
    // ```
    // #### `args`
    // - `s32` (i_ptr->unk0, promoted from `s16`)
    VB_CUTSCENE_TRIGGER_UPDATE,

    // The intro cutscene, which Start skips once there's a save file. A listener that returns true lets Start skip it
    // without one.
    // #### `result`
    // ```c
    // gameFile_anyNonEmpty() != 0
    // ```
    // #### `args`
    // - None
    VB_INTRO_CUTSCENE_SKIPPABLE,

    // A save file with time in the lair (D_8037DCCE), which lets Start skip the lair's entry cutscene.
    // #### `result`
    // ```c
    // (D_8037DCCE[0] != 0) || (D_8037DCCE[1] != 0) || (D_8037DCCE[2] != 0)
    // ```
    // #### `args`
    // - None
    VB_LAIR_CUTSCENE_SKIPPABLE,

    // A listener that returns true makes Start leave the game-over cutscene at once, ahead of the timed return.
    // #### `result`
    // ```c
    // false
    // ```
    // #### `args`
    // - None
    VB_GAME_OVER_CUTSCENE_LEAVE,

    // The level flag Clucker's death cutscene sets so it doesn't play again. A listener that returns true skips it.
    // #### `result`
    // ```c
    // levelSpecificFlags_get(LEVEL_FLAG_14_TTC_UNKNOWN)
    // ```
    // #### `args`
    // - None
    VB_CLUCKER_CUTSCENE_PLAYED,

    // #### `result`
    // ```c
    // !sp2C
    // ```
    // #### `args`
    // - None
    VB_PLAY_JIGGY_DANCE,

    // A listener that returns false shows the dialog itself.
    // #### `result`
    // ```c
    // s0
    // ```
    // #### `args`
    // - `s32` (s0)
    VB_JIGGY_TUTORIAL_DIALOG,

    // #### `result`
    // ```c
    // comusic_isTrackQueued(COMUSIC_30_5TH_JINJO_COLLECTED)
    // ```
    // #### `args`
    // - None
    VB_JINJO_JINGLE_LOOK_AT,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_JIGGY_JINGLE_DUCK_MUSIC,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_JIGGY_FANFARE_MUSIC_DELAY,

    // The jig as a note door opens. A listener that returns false has to clear BA_FLAG_1A_OPEN_NOTEDOOR.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_PLAY_NOTEDOOR_DANCE,

    // Vanilla bug fixes and corrections

    // A first jump, flap or flip setting Spiral Mountain's map flag for that move.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (ability_used_e)
    VB_SM_ABILITY_FLAG_SET,

    // Bottles' dialog for a first swim, climb or beak barge in Spiral Mountain.
    // #### `result`
    // ```c
    // gsworld_getMap() == MAP_1_SM_SPIRAL_MOUNTAIN
    // ```
    // #### `args`
    // - `s32` (ability_used_e)
    VB_SM_ABILITY_DIALOG,

    // FILEPROG_FC_DEFEAT_GRUNTY set as the Jinjonator is freed. v1.1 sets it after the Jinjonator's attacks instead.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_GRUNTY_DEFEATED_FLAG_BOSS,

    // #### `result`
    // ```c
    // item_empty(ITEM_16_LIFE)
    // ```
    // #### `args`
    // - None
    VB_VOID_OUT_GAME_OVER,

    // Gnawty's boulder breaking, which v1.1 doesn't allow in Spring.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_CCW_GNAWTY_SPRING_ROCK,

    // Spring's flower growing when it's planted, which v1.1 allows only once.
    // #### `result`
    // ```c
    // gsworld_getMap() == MAP_43_CCW_SPRING && actor->state == CH_CCW_BEANSTALK_STATE_1_WAITING
    // ```
    // #### `args`
    // - None
    VB_CCW_FLOWER_REPLANT,

    // A listener that returns false sets the slide rate itself.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*f32` (sp28)
    VB_TERMITE_MOUND_SLOPES,

    // #### `result`
    // ```c
    // bakey_pressed(BUTTON_B) && can_claw()
    // ```
    // #### `args`
    // - None
    VB_CLAW_SWIPE_SLIDE,

    // Moving, jumping or attacking before a landing's animation is over. A listener that returns false plays it out.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_INTERRUPT_LANDING,

    // Banjo's movement for the frame. He hasn't moved yet, and a listener can change where he goes.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `f32*` (the position he moves to, x, y and z)
    VB_MOVE_PLAYER,

    // Game over at no lives left, or a respawn. A listener that returns false handles the death itself.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_HANDLE_PLAYER_DEATH,

    // A hit enemy dropping its bundle.
    // #### `result`
    // ```c
    // unk_bit_7 != 0
    // ```
    // #### `args`
    // - `s32` (the enemy's actor id, promoted from `s16`)
    VB_ENEMY_BECOME_BUNDLE,

    // #### `result`
    // ```c
    // item_getCount(ITEM_D_EGGS) != 0        // blue eggs
    // item_getCount(ITEM_F_RED_FEATHER) != 0 // red feathers
    // ```
    // #### `args`
    // - `s32` (the dropped item's actor id)
    // - `s32` (how many of them can lie on the ground)
    VB_YUMYUM_DROP,

    // The stump's rumble and sound as it rises.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the stump)
    VB_MM_CHIMPY_STUMP_RUMBLE,

    // #### `result`
    // ```c
    // subaddie_playerIsWithinSphereAndActive(this, 700) && !gcdialog_hasCurrentTextId()
    // ```
    // #### `args`
    // - None
    VB_MM_CHIMPY_NOISE,

    // A listener that returns false skips the 134-unit drop and sets the stump's state.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the stump)
    VB_MM_CHIMPY_STUMP_START_LOWERED,

    // A sound node on an actor's path. A listener that returns false breaks out of the node before it plays.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (whose path it is)
    VB_SPLINE_PATH_SFX,

    // #### `result`
    // ```c
    // !volatileFlag_get(VOLATILE_FLAG_1F_IN_CHARACTER_PARADE) // mapSavestate_save
    // true                                                    // mapSavestate_apply
    // ```
    // #### `args`
    // - `s32` (outgoing_mode, or mode for the apply)
    VB_MAP_SAVESTATE_USE,

    // Gameplay options and cheats

    // Whether an actor is near enough to the player to update.
    // #### `result`
    // ```c
    // func_803296D8(actor, temp_s1)                      // the actor array
    // subaddie_playerIsWithinSphereAndActive(this, 2500) // Blubber
    // subaddie_playerIsWithinSphere(this, 0xFA0)         // the bee swarm
    // subaddie_playerIsWithinSphere(this, 4000)          // the snowman, enemies
    // subaddie_playerIsWithinSphereAndActive(this, 3150) // the snowman
    // func_803296D8(this, 2000)                          // the trainers
    // false                                              // the scarab beetles
    // ```
    // #### `args`
    // - `*Actor` (this)
    VB_ACTOR_UPDATE_DISTANCE,

    // Whether this walker takes one of its kind's two footsteps this frame.
    // #### `result`
    // ```c
    // (this->state == CRAB_STATE_2_IDLE_UNK) || (this->state == CRAB_STATE_3_TURN_TO_PLAYER) ||
    //     (this->state == CRAB_STATE_4_CHASE_PLAYER) // the crabs
    // true                                           // the termites
    // ```
    // #### `args`
    // - `*Actor` (this)
    VB_ACTOR_FOOTSTEP_SLOT,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (this)
    VB_ACTOR_AMBIENT_PARTICLES,

    // #### `result`
    // ```c
    // anctrl_isAt(sp58, 0.6905f)
    // ```
    // #### `args`
    // - `*AnimCtrl` (sp58)
    // - `*f32` (D_8037D338)
    VB_BEAK_BOMB_WINDUP,

    // #### `result`
    // ```c
    // sp48[0] * sp48[0] + sp48[1] * sp48[1] + sp48[2] * sp48[2] > 16000000.0f
    // ```
    // #### `args`
    // - None
    VB_BEAK_BOMB_RANGE_END,

    // Snacker spawning.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_DISABLE_SNACKER,

    // #### `result`
    // ```c
    // is_level_id_valid || is_map_game_over
    // ```
    // #### `args`
    // - None
    VB_SAVE_AND_EXIT,

    // Mumbo's warning that the magic is getting weak, and the change back to Banjo once it runs out.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_MUMBO_DETRANSFORM,

    // A dialog voice's raised pitch while A is held.
    // #### `result`
    // ```c
    // arg1 != 0
    // ```
    // #### `args`
    // - None
    VB_ZOOMBOX_FAST_VOICE,

    // Object behavior

    // A listener that returns false skips Bottles' text callback in Spiral Mountain.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    // - `s32` (the text id)
    // - `s32` (the callback's third argument)
    VB_RUN_BOTTLES_TEXT_CALLBACK,

    // Whether Bottles has taught at this molehill: he gives his refresher, and doesn't come out for it.
    // #### `result`
    // ```c
    // player_isAbilityUnlocked(moleTable[this->actorTypeSpecificField - MOLE_ID_TO_TABLE_SHIFT].ability) // mole.c
    // player_isAbilityUnlocked(chSmBottlesDialogTable[this->actorTypeSpecificField -
    //     SM_BOTTLES_ID_TO_TABLE_SHIFT].ability) // smbottles.c
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_MOLEHILL_ABILITY_LEARNED,

    // Bottles' lesson unlocking its move. A listener can change the text he shows.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    // - `*s32` (the text id)
    VB_TEACH_MOLEHILL_ABILITY,

    // The eggs, red feathers or gold feathers Bottles hands over during a lesson.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_GIVE_MOLEHILL_ITEMS,

    // The sound of a pad appearing in Bottles' flight or shock jump lesson.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_PLAY_MOLEHILL_PAD_SOUND,

    // Banjo on a flight pad that's part of a map's model, which the game lets him use without Flight.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_FLAG_ON_FLIGHT_PAD,

    // Banjo on a shock spring pad that's part of a map's model, which the game lets him use without Shock Jump.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_FLAG_ON_SPRING_PAD,

    // Whether the three moves of Spiral Mountain's attack or jump tutorial are known. Bottles runs the tutorial
    // until they are.
    // #### `result`
    // ```c
    // player_isAbilityUnlocked(ABILITY_4_CLAW_SWIPE) && player_isAbilityUnlocked(ABILITY_C_ROLL) &&
    //     player_isAbilityUnlocked(ABILITY_B_RATATAT_RAP) // the attack tutorial
    // player_isAbilityUnlocked(ABILITY_A_HOLD_A_JUMP_HIGHER) && player_isAbilityUnlocked(ABILITY_7_FEATHERY_FLAP) &&
    //     player_isAbilityUnlocked(ABILITY_8_FLAP_FLIP) // the jump tutorial
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_SM_TUTORIAL_MOVES_LEARNED,

    // chmole_learnedAllSpiralMountainAbilities' answer, which mends the bridge to the lair.
    // #### `result`
    // ```c
    // player_isAbilityUnlocked(ABILITY_F_DIVE)
    //     && player_isAbilityUnlocked(ABILITY_4_CLAW_SWIPE)
    //     && player_isAbilityUnlocked(ABILITY_C_ROLL)
    //     && player_isAbilityUnlocked(ABILITY_B_RATATAT_RAP)
    //     && player_isAbilityUnlocked(ABILITY_0_BARGE)
    //     && player_isAbilityUnlocked(ABILITY_A_HOLD_A_JUMP_HIGHER)
    //     && player_isAbilityUnlocked(ABILITY_7_FEATHERY_FLAP)
    //     && player_isAbilityUnlocked(ABILITY_8_FLAP_FLIP)
    //     && player_isAbilityUnlocked(ABILITY_5_CLIMB)
    // ```
    // #### `args`
    // - None
    VB_SM_ABILITIES_LEARNED,

    // Bottles' lines by a level's entrance about its moves: how many it has to learn, and that some were left
    // unlearned.
    // #### `result`
    // ```c
    // lairBottlesDialog_levelOpenedAndNotLearnedAllMoves(this)
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_LAIR_BOTTLES_LEVEL_MOVES,

    // A collected Jinjo's place in the level's count, which spawns the Jinjo jiggy at the fifth.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the Jinjo)
    VB_COUNT_JINJO,

    // The whistle, call and landing sounds of a Jinjo's animations.
    // #### `result`
    // ```c
    // !gcdialog_hasCurrentTextId()
    // ```
    // #### `args`
    // - `*Actor` (the Jinjo)
    VB_PLAY_JINJO_ANIMATION_SOUNDS,

    // The jingle of a collected Jinjo that isn't the level's fifth.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the Jinjo)
    VB_PLAY_JINJO_JINGLE,

    // jiggy_spawn's jingle, with the music turned down under it. A listener that returns false skips both.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (jiggy_e)
    VB_PLAY_JIGGY_SPAWN_JINGLE,

    // A listener that returns false skips the jiggy's spawn.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (jiggy_e)
    // - `*f32` (the position)
    VB_SPAWN_JIGGY,

    // A listener that returns false skips a collected jiggy's count toward the total.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (jiggy_e)
    VB_COUNT_COLLECTED_JIGGY,

    // A listener that returns false skips a collected jiggy's count toward the level's.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_COUNT_LEVEL_JIGGY,

    // A listener that returns false skips the jig a collected jiggy starts.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (jiggy_e)
    VB_QUEUE_JIGGY_JIG,

    // A listener that returns false skips what a collected empty honeycomb gives: its jingle, first-time text,
    // count and health upgrade.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (honeycomb_e)
    VB_GIVE_EMPTY_HONEYCOMB,

    // A listener that returns false skips what a collected Mumbo token gives. It's asked twice for a token: for
    // its sound and first-time text, then for its count.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (mumbotoken_e)
    VB_GIVE_MUMBO_TOKEN,

    // A listener that returns false draws something else in an actor's place. actor_draw and actor_drawFullDepth ask
    // once the model renderer has the actor's callbacks, and the listener has to draw a model or call
    // modelRender_reset().
    // fxTouchSparkle_draw asks before it sets up the actor's sprite.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*ActorMarker`
    // - `**Gfx`
    // - `**Mtx`
    // - `**Vtx`
    VB_DRAW_ACTOR_MODEL,

    // A listener that returns false draws something else in a sprite prop's place.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Prop`
    // - `**Gfx`
    // - `**Mtx`
    // - `**Vtx`
    VB_DRAW_PROP_SPRITE,

    // A honeycomb or a Mumbo token shining as it waits, and a jiggy shining for a while after it appears. A waiting
    // jiggy's shine is `VB_JIGGY_SHINE`.
    // #### `result`
    // ```c
    // randf() < 0.03                          // a honeycomb, empty or not
    // this->marker->unk14_21 && randf() < 0.1 // a Mumbo token
    // randf() < ((sp1C->unk54 / 3.0) * 2)     // a jiggy that has appeared
    // ((randf() * 3.0f) / 2) < temp_f26       // a jiggy that has appeared, by its sparkles
    // ```
    // #### `args`
    // - `*Actor` (the one that shines)
    VB_COLLECTIBLE_SHINE,

    // The sparkles a music note, blue egg, honeycomb, empty honeycomb, extra life or Mumbo token leaves as it's
    // collected. A listener that returns false skips them. A jiggy leaves none.
    // #### `result`
    // ```c
    // true  // the pickups that leave sparkles
    // false // a jiggy
    // ```
    // #### `args`
    // - `*Prop` (the pickup: a sprite prop or an actor's prop)
    // - `*s16` (where the sparkles go)
    VB_SHOW_COLLECT_SPARKLE,

    // A collected music note's count, jingle and first-time text.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Prop` (the note: a sprite prop or an actor's)
    VB_GIVE_MUSIC_NOTE,

    // A collected blue egg's count, jingle and first-time text. A listener that returns false has the egg removed.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Prop` (the egg: a sprite prop or an actor's, or NULL for a fired egg the player catches)
    VB_GIVE_BLUE_EGG,

    // A collected honeycomb's health, jingle and first-time text.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Prop` (the honeycomb's)
    VB_GIVE_HONEYCOMB,

    // A collected extra life's jingle and first-time text, and then its count: asked twice for a life.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Prop` (the extra life's)
    VB_GIVE_EXTRA_LIFE,

    // The countdown's ticks and alarm stop. Asked every frame that a countdown isn't running.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_STOP_CLOCK_SFX,

    // The Turbo Talon Trainers play their jingle over the map's music instead of their whole theme.
    // #### `result`
    // ```c
    // gsworld_getMap() == MAP_27_FP_FREEZEEZY_PEAK
    // ```
    // #### `args`
    // - None
    VB_PLAY_SHORT_TURBO_TRAINERS_MUSIC,

    // The Turbo Talon Trainers' music ends when their time is up. Asked every frame it plays.
    // #### `result`
    // ```c
    // player_stateTimer_get(STATE_TIMER_3_TURBO_TALON) == 0.0f
    // ```
    // #### `args`
    // - None
    VB_STOP_TURBO_TRAINERS_MUSIC,

    // A listener that returns false leaves the prop out as its cube loads.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*s16` (the position)
    // - `s32` (enum asset_e, the sprite; -1 for a marker or model prop)
    VB_SPAWN_PROP,

    // A listener that returns false skips spawning one of a bundle's actors, and can hand back one it spawned instead.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (bundle_e)
    // - `*BundleInfo`
    // - `s32` (the actor's index in the bundle)
    // - `*f32` (the position)
    // - `**Actor` (the actor)
    VB_SPAWN_BUNDLE_ACTOR,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_NAPPER_SET_JIGGY_POSITION,

    // The player has a jiggy to place in a jigsaw picture.
    // #### `result`
    // ```c
    // item_getCount(ITEM_26_JIGGY_TOTAL) > 0
    // ```
    // #### `args`
    // - `*Actor` (the picture)
    VB_HAVE_JIGSAW_JIGGY,

    // The player holds fewer jiggies than the Door of Grunty's picture costs, which picks Gruntilda's first line at
    // its podium.
    // #### `result`
    // ```c
    // item_getCount(ITEM_26_JIGGY_TOTAL) < PICTURE_INFO[this->actorTypeSpecificField - 1].cost
    // ```
    // #### `args`
    // - `*Actor` (the picture)
    VB_LACK_JIGSAW_PICTURE_COST,

    // A listener that returns false keeps a jigsaw picture from taking a jiggy for a piece placed, and from returning
    // one for a piece taken out.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_SPEND_JIGSAW_JIGGY,

    // A listener that returns false keeps Mumbo from taking his price in tokens.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_SPEND_MUMBO_TOKENS,

    // The player holds the price of Mumbo's pad in tokens, which makes the pad flash and sink under the player.
    // #### `result`
    // ```c
    // item_getCount(ITEM_1C_MUMBO_TOKEN) >= this->actorTypeSpecificField
    // ```
    // #### `args`
    // - `*Actor` (the pad)
    VB_AFFORD_MUMBO_PAD,

    // One of Cheato's three codes counting as taught, which lets the sandcastle's floor take it.
    // #### `result`
    // ```c
    // fileProgressFlag_get(FILEPROG_AD_CHEATO_BLUEEGGS_UNLOCKED + cheato_code_index - 1)
    // ```
    // #### `args`
    // - `s32` (the code: 0 BLUEEGGS, 1 REDFEATHERS, 2 GOLDFEATHERS)
    VB_CHEATO_CODE_UNLOCKED,

    // A listener that returns false skips a Stop 'N' Swop egg's map check, which marks the map's egg collected at
    // pickup and can despawn the egg at spawn.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (SNS_MAP_CHECK_PICKUP or SNS_MAP_CHECK_SPAWN)
    // - `*Actor` (the egg)
    VB_RUN_SNS_MAP_CHECK,

    // A Stop 'N' Swop egg's or the ice key's pickup playing the fanfare.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_PLAY_SNS_FANFARE,

    // The ice key's pickup queuing its text.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_ICE_KEY_PICKUP_DIALOG,

    // The sound of a Stop 'N' Swop egg breaking as it's picked up. Its burst is `OnSnsEggBurst`'s.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_PLAY_SNS_EGG_BREAK,

    // A listener that returns false keeps a delayed dialog from showing.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (the text id)
    VB_QUEUE_TIMED_DIALOG,

    // Dialog and localization

    // The dialog language set back to the first one on game init.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_RESET_DIALOG_LANGUAGE,

    // A listener that returns true keeps a dialog from showing.
    // #### `result`
    // ```c
    // volatileFlag_get(VOLATILE_FLAG_1) || func_802D686C()
    // ```
    // #### `args`
    // - `s32` (the text id)
    VB_REFUSE_DIALOG,

    // Rendering and performance

    // A cube's props sorted farthest first. A listener that returns false has to sort them by D_80383450's distances.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Cube` (the cube)
    VB_CUBE_PROP_SORT,

    // An actor's vertices tinted by the lights in range. A listener that returns false has to tint them.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Vtx` (the first vertex)
    // - `*Vtx` (the end)
    // - `*Vtx` (the first reference vertex)
    // - `**Lighting` (the first light)
    // - `**Lighting` (the end)
    VB_GCLIGHTS_RECOLOR,

    // A snowflake's turn to face the camera.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*f32` (the camera rotation)
    VB_SNOW_CAMERA_ROTATION,

    // The snow's z-buffered geometry mode.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `**Gfx`
    VB_SNOW_RENDER_STATE,

    // Alpha compare turned back off after a sprite draws.
    // #### `result`
    // ```c
    // D_80383634 == 0x0E
    // ```
    // #### `args`
    // - `**Gfx`
    VB_SPRITE_RESTORE_ALPHA_COMPARE,

    // #### `result`
    // ```c
    // viewport_isBoundingBoxInFrustum(scaled_min, scaled_max)
    // ```
    // #### `args`
    // - `*f32` (scaled_min)
    // - `*f32` (scaled_max)
    VB_DRAWDIST_BOX_CULL,

    // #### `result`
    // ```c
    // (!found && (cmd->flags & BK_GEO_CMD_CAMERA_IS_OUTSIDE_BIT)) ||
    //     (found && (cmd->flags & BK_GEO_CMD_CAMERA_IS_INSIDE_BIT))         // CAMERA
    // (cmd->min < dist) && (dist <= cmd->max)                               // LOD
    // viewport_func_8024DB50(pos_scaled, dist_scaled) && cmd->branch_offset // UNKE
    // ```
    // #### `args`
    // - `s32` (OCCLUSION_CMD_CAMERA, OCCLUSION_CMD_LOD or OCCLUSION_CMD_UNKE)
    // - `*void` (the geo command)
    // - `*BKModelBin`
    // - `*u8` (camera-area ids, CAMERA only)
    // - `s32` (camera-area count, promoted from `u8`)
    // - `s32` (CAMERA flags promoted from `u8`, or LOD min)
    // - `s32` (LOD max)
    VB_DRAW_GEO_CMD,

    // The picture box's framebuffer setup. The result is unused.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `**Gfx`
    VB_PICTUREBOX_TARGET_FB,

    // The frame's display list going out.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (its length, in commands)
    VB_PICTUREBOX_SUBMIT_FRAME,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum item_e)
    VB_ITEMPRINT_DRAW_COUNT,

    // Anchor

    // A yumblie or grumblie coming up in the Mr. Vile minigame.
    // #### `result`
    // ```c
    // mapSpecificFlags_get(BGS_SPECIFIC_FLAG_6_MR_VILE) && (12 > chMrVileMinigame_getPieceCount(local->game_marker))
    // ```
    // #### `args`
    // - None
    VB_VILE_YUMBLIE_EMERGE,

    // A yumblie or grumblie going back down.
    // #### `result`
    // ```c
    // ml_timer_update(&local->waitTimer, time_delta) || !mapSpecificFlags_get(BGS_SPECIFIC_FLAG_6_MR_VILE)
    // ```
    // #### `args`
    // - None
    VB_VILE_YUMBLIE_HIDE,

    // A GV or MMM door's camera and look-at as it opens or shuts. A door a teammate opened goes without them.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (DoorCameraId, the door)
    VB_DOOR_OPEN_CAMERA,

    // A GV door's countdown on the hourglass as it opens. The door shuts on a separate counter.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (DoorCameraId, the door)
    VB_GV_DOOR_HOURGLASS_START,

    // Once he's done coughing, Boggy waits for the rescue dialog to end before he runs off. A listener that returns
    // false skips the wait and starts the run with func_803877A8 (arg2 2), since no dialog will.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Boggy)
    VB_FP_BOGGY_WAIT_FOR_DIALOG,

    // Whether the sled race just won is the bear race, which picks Boggy's dialog and his jiggy.
    // #### `result`
    // ```c
    // jiggyscore_isCollected(JIGGY_30_FP_BOGGY_2) || jiggyscore_isSpawned(JIGGY_30_FP_BOGGY_2)
    // ```
    // #### `args`
    // - `*Actor` (Boggy)
    VB_FP_BOGGY_RACE_BEAR_WIN,

    // Whether Banjo can board the scarf sled he's touching.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_FP_SCARF_SLED_BOARD,

    // The rider's part of the scarf sled's crash: map flag 1, which rescues Boggy, and the bounce off the sled. A
    // teammate's ride replayed here skips both.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the sled)
    VB_FP_SCARF_SLED_RIDER,

    // A puzzle step's camera, and the look-at that holds the player through it. A teammate's step replayed here goes
    // without both.
    // #### `result`
    // ```c
    // true                                  // Croctus, Boggy, Blubber, the snow managers, Tanktup's look-at and exit
    // true                                  // Juju's landing shakes
    // true                                  // Napper
    // true                                  // the flower, the egg, baby Eyrie, Nabnut, Gnawty's boulder
    // true                                  // the crane, the egg tolls
    // true                                  // the lair's grate and third pipe, a note door's end
    // true                                  // a warp cauldron's look-at
    // true                                  // the scarf sled's ride, Eyrie's flight and its end
    // actor_animationIsAt(this, 0.1f) != 0  // Tanktup's camera
    // gsworld_getMap() == MAP_43_CCW_SPRING // the spring flower's camera
    // this->modelCacheIndex == 0x215        // the CC lobby pipes' camera
    // ```
    // #### `args`
    // - `*Actor` (whose step it is, or NULL from FP's snowman-button and Sir Slush managers, which have none)
    VB_PLAY_PUZZLE_CUTSCENE,

    // A puzzle step's dialog. A teammate's step replayed here shows it only within earshot.
    // #### `result`
    // ```c
    // true                                       // Croctus's second dialog, Boggy, Tanktup's last dialog
    // true                                       // Napper, Jinxy, the GV and church doors
    // true                                       // baby Eyrie, Nabnut, Gnawty, Eyrie's flight
    // (!this->unk138_23) && (!local->unk14)      // Tanktup's hit dialog
    // !jiggyscore_isCollected(JIGGY_1B_CC_TOOTH) // a Clanker tooth's
    // ```
    // #### `args`
    // - `*Actor` (whose step it is)
    VB_PLAY_PUZZLE_DIALOG,

    // A puzzle step's jingle or sound. A teammate's step replayed here plays it only within earshot.
    // #### `result`
    // ```c
    // true                                  // Croctus, Tanktup, the pink egg, Blubber, the teeth, the snow buttons
    // true                                  // Juju, FP ice tree
    // true                                  // Napper, Jinxy, the pyramid, the GV and church doors
    // true                                  // the flower, the egg, baby Eyrie, the season doors
    // true                                  // Gnawty's boulder and its shake
    // true                                  // the crane, the egg tolls, the CC grates, the breakables
    // true                                  // the lair's grate, pipes, level doors, Door of Grunty and statue hat
    // true                                  // the scarf sled's yells, landings, slide and crash
    // actor_animationIsAt(this, 0.55f) != 0 // Tanktup's cough
    // !this->unk38_31                       // the church door shutting
    // gsworld_getMap() == MAP_43_CCW_SPRING // the spring flower's fanfare
    // ```
    // #### `args`
    // - `*Actor` (whose step it is, or NULL from FP's snowman-button manager, which has none)
    VB_PLAY_PUZZLE_JINGLE,

    // A puzzle's jiggy. A teammate's step leaves it to the teammate.
    // #### `result`
    // ```c
    // true                                                                // Boggy, the pink egg, the snow managers
    // true                                                                // Juju's, with the solve's shake
    // true                                                                // the flower, Nabnut, Eyrie's flight
    // actor_animationIsAt(this, 0.4f) != 0                                // Tanktup's
    // nodeProp_findPositionFromActorId(ACTOR_14B_TTC_BLUBBER_UNKNOWN, sp24) // Blubber's
    // ```
    // #### `args`
    // - `*Actor` (whose puzzle it is, or NULL from FP's snowman-button and Sir Slush managers, which have none)
    VB_SPAWN_PUZZLE_JIGGY,

    // The first Croctus's dialog, whose callback wakes the second. A listener that returns false skips it and has to
    // call chCroctus_activateNextCroctus.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the first Croctus)
    VB_CROCTUS_FIRST_FEED_DIALOG,

    // After the second Croctus's dialog, the first feed's camera exits and its look-at lets go. A listener that returns
    // false skips both, for a feed that set neither.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_CROCTUS_FIRST_FEED_RELEASE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*u8` (the round to save)
    VB_TIPTUP_SAVE_ROUND,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_CLANKER_LIFT_CLOSE_DIALOG,

    // #### `result`
    // ```c
    // maClankerRings.currentActiveRing != 0
    // ```
    // #### `args`
    // - `*u8` (the active ring)
    VB_CC_RINGS_ACTIVE,

    // #### `result`
    // ```c
    // !jiggyscore_isCollected(JIGGY_16_CC_SNIPPETS)
    // ```
    // #### `args`
    // - None
    VB_SNIPPETS_DROP_JIGGY,

    // #### `result`
    // ```c
    // levelSpecificFlags_get(LEVEL_FLAG_26_FP_WALRUS_JIGGY_DROPPED) // Wozza
    // jiggyscore_isCollected(JIGGY_32_FP_WOZZA) ||
    //     levelSpecificFlags_get(LEVEL_FLAG_26_FP_WALRUS_JIGGY_DROPPED) // Wozza in his cave
    // ```
    // #### `args`
    // - None
    VB_WOZZA_JIGGY_DROPPED,

    // #### `result`
    // ```c
    // !this->initialized
    // ```
    // #### `args`
    // - `*Actor` (the Ancient One)
    VB_ANCIENT_ONE_UNSEEN,

    // A listener that returns true has to end the game.
    // #### `result`
    // ```c
    // !matchingGame.state
    // ```
    // #### `args`
    // - `s32` (matchingGame.state, promoted from `u8`)
    VB_MATCHING_GAME_IDLE,

    // #### `result`
    // ```c
    // arg0->jiggy_marker != NULL
    // ```
    // #### `args`
    // - None
    VB_TUMBLAR_HOLDS_JIGGY,

    // #### `result`
    // ```c
    // arg0->state == TUMBLAR_STATE_1_CONGRATULATING && mapSpecificFlags_get(MMM_SPECIFIC_FLAG_TUMBLAR_BROKEN)
    // ```
    // #### `args`
    // - `s32` (the Tumblar's state, promoted from `u8`)
    VB_TUMBLAR_BREAK,

    // Tumblar's game starting as Banjo stands on him. It's asked every frame once the game is set up, whatever its
    // state, and a listener that returns false keeps it waiting.
    // #### `result`
    // ```c
    // MMM_D_8038C510.unk8 == 1 && MMM_D_8038C510.unkC != NULL &&
    //     chTumblar_isBanjoAbove(MMM_D_8038C510.unkC, (Struct68s *)(intptr_t)MMM_D_8038C510.unk10)
    // ```
    // #### `args`
    // - `s32` (the game's state, promoted from `u8`)
    VB_TUMBLAR_GAME_START,

    // Banjo riding Tumblar, which steers him.
    // #### `result`
    // ```c
    // chTumblar_isBanjoAbove(arg0, arg1)
    // ```
    // #### `args`
    // - None
    VB_TUMBLAR_RIDE,

    // Tumblar moving by his velocity. A listener that returns false can set his position instead.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*f32` (position)
    VB_TUMBLAR_MOVE,

    // Tumblar's game putting its full 75 seconds on the hourglass as it starts. A listener that returns false keeps
    // the time already on it.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_TUMBLAR_HOURGLASS_RESET,

    // Tumblar stepping onto a tile in his game, which lights it and checks its letter.
    // #### `result`
    // ```c
    // sp24 && sp24->unk3 == 2 && sp24 != MMM_D_8038C510.unk4
    // ```
    // #### `args`
    // - `s32` (the tile's mesh)
    VB_TUMBLAR_TILE_STEP,

    // An X tile knocking Banjo off Tumblar.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_TUMBLAR_KNOCK_OFF,

    // A listener that returns true has to end the game.
    // #### `result`
    // ```c
    // Me.state == 0
    // ```
    // #### `args`
    // - `s32` (Me.state, promoted from `u8`)
    // - `*ActorMarker` (Motzhand)
    VB_ORGAN_GAME_IDLE,

    // An empty honeycomb a beaten enemy drops, or a honeycomb switch pops out.
    // #### `result`
    // ```c
    // this->unk38_31                                                                // the Colliwobble's
    // this->partnerActor && codeBF0_shouldSpawnQuarrieHoneyComb(this->partnerActor) // the Quarries'
    // true                                                                          // a switch's
    // ```
    // #### `args`
    // - `s32` (honeycomb_e)
    VB_SPAWN_EMPTY_HONEYCOMB,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (honeycomb_e)
    // - `*s32` (the honeycomb's position)
    VB_SWITCH_HONEYCOMB_DING,

    // The crane's hourglass starting as the cage finishes rising. A listener that returns false has to hold the cage
    // up, since chCageUpSwitch_update lowers it once the hourglass timer is empty.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (the hourglass ticks)
    VB_RBB_CRANE_HOURGLASS_START,

    // The jiggy cage's motor and slams as it rises, lowers and settles, about 3000 from its switch.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the cage's switch)
    VB_RBB_CRANE_CAGE_SOUND,

    // The BGS puzzle grate or a CC lobby pipe set up already up: the grate despawns and the pipe stays raised.
    // #### `result`
    // ```c
    // fileProgressFlag_get(FILEPROG_1E_LAIR_GRATE_TO_BGS_PUZZLE_OPEN)
    // fileProgressFlag_get(this->modelCacheIndex == 0x215 ? FILEPROG_1F_CC_LOBBY_PIPE_1_RAISED
    //                                                     : FILEPROG_20_CC_LOBBY_PIPE_2_RAISED)
    // fileProgressFlag_get(FILEPROG_21_CC_LOBBY_PIPE_3_RAISED)
    // ```
    // #### `args`
    // - `*Actor` (the grate or pipe)
    VB_LAIR_GRATE_OR_PIPE_ALREADY_UP,

    // A switch for the BGS puzzle grate or a CC lobby pipe pressed. A listener that returns false skips the press.
    // #### `result`
    // ```c
    // !mapSpecificFlags_get(0)
    // !mapSpecificFlags_get(1)
    // !mapSpecificFlags_get(2)
    // ```
    // #### `args`
    // - `*ActorMarker` (the switch)
    VB_PRESS_LAIR_PIPE_SWITCH,

    // Lair water switch 3's drain starting as its countdown runs out. A listener that returns false keeps the water up.
    // #### `result`
    // ```c
    // levelSpecificFlags_get(LEVEL_FLAG_3D_LAIR_UNKNOWN) && !levelSpecificFlags_get(LEVEL_FLAG_3C_LAIR_UNKNOWN) &&
    //     item_getCount(ITEM_6_HOURGLASS) == false
    // ```
    // #### `args`
    // - None
    VB_LAIR_WATER_DRAIN_START,

    // A note door still closed, which shows the note count and opens on enough notes.
    // #### `result`
    // ```c
    // !fileProgressFlag_get(this->actorTypeSpecificField + FILEPROG_39_CCW_OPEN) &&
    //     player_isAbilityUnlocked(ABILITY_13_1ST_NOTEDOOR)
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_NOTEDOOR_CLOSED,

    // #### `result`
    // ```c
    // itemscore_noteScores_getTotal() >= D_8039347C[this->actorTypeSpecificField - 1]
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_NOTEDOOR_ENOUGH_NOTES,

    // A level door opening in the cutscene after its jigsaw.
    // #### `result`
    // ```c
    // func_802D677C(-1) && (func_802D677C(-1) == gsworld_getMap()) && (func_802D67AC(-1) >= 8) &&
    //     (func_802D67AC(-1) < 0x12) && (func_802D67DC(-1) == this->modelCacheIndex)
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_LEVELDOOR_OPENING,

    // A finished jigsaw picture setting the flag that opens its world's door.
    // #### `result`
    // ```c
    // this->actorTypeSpecificField < 0xA
    // ```
    // #### `args`
    // - `*Actor` (the picture)
    VB_PICTURE_OPEN_LEVELDOOR,

    // A level door set open as it loads, if its jigsaw picture is finished.
    // #### `result`
    // ```c
    // !sp34 // VB_LEVELDOOR_OPENING's result
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_LEVELDOOR_OPEN_FROM_PICTURE,

    // FP's witch switch pressed, which its lair door waits on.
    // #### `result`
    // ```c
    // volatileFlag_get(VOLATILE_FLAG_BB_WITCH_SWITCH_PRESSED_FP)
    // ```
    // #### `args`
    // - None
    VB_FP_WITCH_SWITCH_PRESSED,

    // CCW's puzzle podium, set up before its switch is pressed. A listener that returns false keeps it and has to hide
    // it.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the podium)
    VB_CCW_PODIUM_DESPAWN,

    // The player stepping onto a jigsaw podium.
    // #### `result`
    // ```c
    // isBanjoOnPodium(this->marker) && this->has_met_before && !isPictureComplete(this) &&
    //     (player_movementGroup() == BSGROUP_0_NONE || player_movementGroup() == BSGROUP_8_TROT)
    // ```
    // #### `args`
    // - `*Actor` (the podium)
    VB_JIGSAW_PODIUM_ENTER,

    // Furnace Fun's question pattern, rolled the first time Brentilda sets up. A listener that returns false has to set
    // FILEPROG_D3_FF_PATTERN.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_FF_PATTERN_ROLL,

    // A yumblie hole's piece, rolled as it appears. A listener that returns false has to set isGrumblie.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the yumblie)
    VB_VILE_PIECE_ROLL,

    // Grunty's brain in the final fight, each phase's update.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Grunty)
    VB_FINAL_BOSS_BRAIN,

    // An egg or attack landing on Grunty in the final fight.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (local->phase, promoted from `u8`)
    // - `*ActorMarker` (what hit her; NULL when replayed)
    VB_FINAL_BOSS_HIT,

    // The flight pad despawning as Grunty finishes casting phase 3's spell barrier.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Grunty)
    VB_FINAL_BOSS_DESPAWN_FLIGHT_PAD,

    // An egg landing on a Jinjo statue's base in the final fight.
    // #### `result`
    // ```c
    // actor_bossjinjobase->state != CHBOSSJINJOBASE_STATE_3_SPAWNED_BOSS_JINJO   // a Jinjo statue's
    // actor_jinjonatorbase->state != CHBOSSJINJOBASE_STATE_3_SPAWNED_BOSS_JINJO  // the Jinjonator's
    // ```
    // #### `args`
    // - `s32` (ch_bossjinjo_e, the statue)
    // - `s32` (the pad, for the Jinjonator's)
    // - `*ActorMarker` (the egg; NULL when replayed)
    VB_JINJO_STATUE_EGG_HIT,

    // The intro or bridge Bottles in Spiral Mountain, with the player close enough to talk. A listener that returns
    // false for the intro has to set SM_SPECIFIC_FLAG_1_TALKED_TO_BOTTLES.
    // #### `result`
    // ```c
    // ((ml_vec3f_distance(plyr_pos, this->unk1C) < this->actor_specific_1_f) && player_isStableWithExtraSteps()) ||
    //     mapSpecificFlags_get(SM_SPECIFIC_FLAG_10)
    // ```
    // #### `args`
    // - `*Actor` (the Bottles)
    VB_SM_TUTORIAL_CHOICE_OPEN,

    // A Spiral Mountain Bottles in reach of the player, who can wake him.
    // #### `result`
    // ```c
    // subaddie_playerIsWithinSphereAndActive(this, 250)
    // ```
    // #### `args`
    // - `*Actor` (the Bottles)
    VB_SM_MOLEHILL_ACTIVE,

    // The attack tutorial finding the claw swipe, roll and rat-a-tat rap already known, which ends it.
    // #### `result`
    // ```c
    // __chAttackTutorial_areLearnableAbilitiesUnlocked()
    // ```
    // #### `args`
    // - `*Actor` (the attack tutorial)
    VB_ATTACK_TUTORIAL_MOVES_KNOWN,

    // FP's Twinkly box, hit to start its minigame.
    // #### `result`
    // ```c
    // this->state == 1 || this->state == 2
    // ```
    // #### `args`
    // - `*Actor` (the box)
    VB_FP_TWINKLY_START,

    // A secret sandcastle code in a banned range, which counts a strike toward erasing the game. Returning false
    // applies its cheat without the strike.
    // #### `result`
    // ```c
    // (sSecretsCheatCodes[secret_cheat_code_index].id >= sBannedCheatCodeRanges[i].minId) &&
    //     (sBannedCheatCodeRanges[i].maxId >= sSecretsCheatCodes[secret_cheat_code_index].id)
    // ```
    // #### `args`
    // - None
    VB_SANDCASTLE_CODE_BANNED,

    // Romhack port gates

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_ABILITY_CLEAR_ALL,

    // #### `result`
    // ```c
    // (1 << ability) & learnedAbilities
    // ```
    // #### `args`
    // - `s32` (ability_e)
    VB_ABILITY_HAS_LEARNED,

    // Mumbo's purchase and transformation.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Mumbo)
    VB_MUMBO_HUT_INTERACT,

    // A listener that returns false skips player_transform, and Mumbo carries on as if the cast worked.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (the transformation)
    // - `*Actor` (Mumbo)
    VB_MUMBO_CAST,

    // #### `result`
    // ```c
    // randf() < 0.01 // the T. rex
    // randf() < 0.05 // the mistake
    // ```
    // #### `args`
    // - `s32` (enum file_progress_e: FILEPROG_BA_HAS_SEEN_TREX_TEXT or FILEPROG_BB_MUMBO_MISTAKE_INDEX)
    VB_MUMBO_RANDOM_EVENT,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum sfx_e: SFX_5D_BANJO_RAAOWW, SFX_5E_BANJO_PHEWWW, or 0x41 for the chant)
    VB_MUMBO_HUT_SFX,

    // Mumbo's map allowing his random T. rex and mistake events.
    // #### `result`
    // ```c
    // gsworld_getMap() != MAP_E_MM_MUMBOS_SKULL
    // ```
    // #### `args`
    // - None
    VB_MUMBO_RANDOM_EVENT_MAP,

    // A level's scores, spawned jiggies and level flags reset as it loads, along with OnLevelReset.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum level_e, promoted from `u8`)
    VB_LEVEL_LOAD_RESET_SCORES,

    // RBB's propellers, MM's huts, TTC's treasure hunt and MMM's flower pots reset as their level loads.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum map_e)
    VB_LEVEL_LOAD_RESET_MAP_SETPIECES,

    // New note high scores queuing the text about the notes left behind as a level loads. A listener that returns
    // true queues it in the cutscene level too.
    // #### `result`
    // ```c
    // sLevelState.level != LEVEL_D_CUTSCENE
    // ```
    // #### `args`
    // - None
    VB_LEVEL_LOAD_NOTES_TEXT,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_LEVEL_UNLOAD_STOP_MUSIC,

    // Map flag 0 unlocks the game-over cutscene's skip for the save file, setting FILEPROG_E1_UNKNOWN.
    // #### `result`
    // ```c
    // mapSpecificFlags_get(0) != 0
    // ```
    // #### `args`
    // - None
    VB_GAME_OVER_CUTSCENE_SKIPPABLE,

    // Start begins the game-over skip's timed return, and runs it at once when map flag 0xC marks it begun.
    // #### `result`
    // ```c
    // !mapSpecificFlags_get(0xC)
    // ```
    // #### `args`
    // - None
    VB_GAME_OVER_SKIP_BEGIN,

    // The lair's entry cutscene seen, which sends a game over to the machine room's cutscene until Furnace Fun is done.
    // #### `result`
    // ```c
    // fileProgressFlag_get(FILEPROG_BD_ENTER_LAIR_CUTSCENE)
    // ```
    // #### `args`
    // - None
    VB_GAME_OVER_MACHINE_ROOM,

    // Save and Quit after the lair's entry cutscene, with Furnace Fun not done, going to the machine room's game-over
    // cutscene. A listener that returns false sends the player elsewhere.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_SAVE_AND_QUIT_MACHINE_ROOM,

    // A level entered from the lair, which plays its entry transition and the player's walk-in.
    // #### `result`
    // ```c
    // sLevelState.level != LEVEL_6_LAIR && sLevelState.level != LEVEL_C_BOSS && prev_lvl == LEVEL_6_LAIR
    // ```
    // #### `args`
    // - `s32` (enum level_e, the one left)
    // - `s32` (enum level_e, the one entered, promoted from `u8`)
    VB_LEVEL_ENTERED_FROM_LAIR,

    // Every map savestate cleared, as a level unloads and as a character parade starts.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_MAP_SAVESTATE_CLEAR_ALL,

    // Every map savestate reset as a level loads.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum level_e, the one left)
    VB_LEVEL_LOAD_SAVESTATE_INIT,

    // A listener that returns false keeps the dialog from showing, and its flag stays unset.
    // #### `result`
    // ```c
    // fileProgressFlag_get(progress_flag) == 0
    // ```
    // #### `args`
    // - `s32` (progress_flag)
    VB_PROGRESS_FLAG_DIALOG,

    // Grunty's random lair taunts.
    // #### `result`
    // ```c
    // level_get() == LEVEL_6_LAIR
    // ```
    // #### `args`
    // - None
    VB_LAIR_GRUNTY_TAUNTS,

    // One of Grunty's random lair taunts coming due. A listener that returns false skips its dialog, and the taunt
    // counts as said.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (D_8037DE00, the text id)
    VB_LAIR_GRUNTY_TAUNT_DIALOG,

    // The map's ambience and channel mask. A listener that returns false has to set them.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*s32` (sPlayerPosition, not yet updated this frame)
    // - `*s32` (sTrackId)
    VB_AMBIENCE_MAP_UPDATE,

    // The map's track volumes, from music start and every frame. A listener that returns false has to set them.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*s32` (sPlayerPosition)
    // - `*s32` (sTrackId, its volumes at their tracks' defaults)
    VB_AMBIENCE_TRACK_VOLUMES,

    // A listener that returns false skips the Stop 'N' Swop display and can draw a different one.
    // #### `result`
    // ```c
    // D_80383010.sns_alpha != 0
    // ```
    // #### `args`
    // - `**Gfx`
    // - `**Mtx`
    // - `s32` (sns_alpha)
    // - `*s16` (unk3E, the egg angles)
    // - `*BKModelBin` (sns_egg_model)
    // - `*BKModelBin` (ice_key_model)
    VB_PAUSEMENU_SNS_DRAW,

    // A listener that returns false makes the Stop 'N' Swop page a totals page.
    // #### `result`
    // ```c
    // D_80383010.page == 12
    // ```
    // #### `args`
    // - None
    VB_PAUSEMENU_SNS_PAGE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_PAUSEMENU_SET_NEXT_PAGE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*void` (NULL)
    VB_PAUSEMENU_DRAW_JOYSTICKS,

    // A listener that returns false can draw the B-button sprite elsewhere.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `**Gfx`
    // - `**Mtx`
    // - `**Vtx`
    // - `*BKSprite` (b_button_sprite)
    // - `s32` (b_button_frame, promoted from `u8`)
    // - `s32` (b_button_alpha, promoted from `s16`)
    VB_PAUSEMENU_DRAW_B_BUTTON,

    // The pink bold font on the current level's page. A listener that returns false sets a different texture.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_PAUSEMENU_BOLD_FONT_TEXTURE,

    // Whether a totals row shows.
    // #### `result`
    // ```c
    // !(i == 0) && !(i == 2) // the Lair page
    // !((i == 0) || (i == 2)) // the Lair page, in PAUSE_STATE_D_PAGE_OPENING
    // !(i == 0) && !(i == 1) // Spiral Mountain's page
    // 1                      // every other page
    // ```
    // #### `args`
    // - `s32` (the page's level_id)
    // - `s32` (i, the row)
    VB_PAUSEMENU_ROW_VISIBLE,

    // A listener that returns false skips game_transitionToMapResettingLevel and moves the player another way.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (gVoidOutReturnLocation[0], the map)
    // - `s32` (gVoidOutReturnLocation[1], the exit)
    VB_VOID_OUT_RESPAWN_TRANSITION,

    // A listener that returns false skips transitionToMap and moves the player another way.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (gVoidOutReturnLocation[0], the map)
    // - `s32` (gVoidOutReturnLocation[1], the exit)
    VB_VOID_OUT_KEEP_LEVEL_TRANSITION,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*ActorMarker` (what the player bumped)
    VB_BUMP_REBOUNDS_PLAYER,

    // #### `result`
    // ```c
    // (codeA5BC0_getNodePropLastTouched(arg0) + 1) != global_timer_time
    // ```
    // #### `args`
    // - `s32` (the warp's index in sWarpFunctions)
    VB_WARP_DISPATCH,

    // #### `result`
    // ```c
    // !gameFile_isNotEmpty(game_number)
    // ```
    // #### `args`
    // - `s32` (game_number)
    VB_GAMESELECT_START_NEW_GAME,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the file's game select actor)
    // - `s32` (game_number)
    VB_GAMESELECT_START_GAME,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_GAMESELECT_NEW_GAME_INTRO,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `f64` (function_time, promoted from `f32`)
    VB_GAMESELECT_RESUME_WARP,

    // A file's bedroom: the props and blinking its actor sets up, its idle sounds, the Game Boy music and the
    // kitchen's bubbling as it's selected, Banjo's 10% gag and the bed and Game Boy reacting as it starts.
    // #### `result`
    // ```c
    // true                                                  // the props, idle sounds and Game Boy music
    // game_number == CH_GAME_SELECT_SAVEFILE_2_KITCHEN      // the kitchen's bubbling
    // randf() < 0.1                                         // Banjo's gag
    // game_number == CH_GAME_SELECT_SAVEFILE_0_BED          // the bed reacting
    // game_number == CH_GAME_SELECT_SAVEFILE_1_GAMING_CHAIR // the Game Boy reacting
    // ```
    // #### `args`
    // - `*Actor` (the file's game select actor)
    VB_GAMESELECT_FILE_EXTRAS,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum sfx_e: SFX_3EA_BANJO_GUH_HUH for a saved file, SFX_4F_BANJO_WAHOO for an empty one)
    VB_GAMESELECT_START_VOICE,

    // A listener that returns false sets the camera.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the selected file's game select actor)
    VB_GAMESELECT_CAMERA,

    // A listener that returns false draws only the zoomboxes.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*ActorMarker` (the actor's)
    VB_GAMESELECT_DRAW_BANJO,

    // Whether one of the numbers on the note door model shows. Each door shows only its cost.
    // #### `result`
    // ```c
    // actor->noteDoorIdx + 1 == i + 2
    // ```
    // #### `args`
    // - `*Actor` (the door)
    // - `s32` (i, the number, 0 to 11)
    VB_NOTEDOOR_DRAW_NUMBER,

    // A note door with its volatile flag set despawning as it loads.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_NOTEDOOR_VOLATILE_DESPAWN,

    // #### `result`
    // ```c
    // (ml_vec3f_distance(spAC, this->position) < 500.0f) && (gcdialog_getCurrentTextId() != 0xF64)
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_NOTEDOOR_SHOW_NOTE_COUNT,

    // A note door the player has enough notes for starting or going on with its fade. A listener that returns false
    // keeps it closed this frame.
    // #### `result`
    // ```c
    // (ml_vec3f_distance(spAC, sp9C) < phi_f20) || (this->alpha_124_19 != 0xFF)
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_NOTEDOOR_IN_RANGE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_NOTEDOOR_NOT_ENOUGH_NOTES_DIALOG,

    // #### `result`
    // ```c
    // jiggyscore_total() < 3
    // ```
    // #### `args`
    // - None
    VB_JIGGY_COLLECT_TUTORIAL,

    // MMM's floorboard honeycomb needing the pumpkin. A listener that returns true lets any transformation collect it.
    // #### `result`
    // ```c
    // player_getTransformation() == TRANSFORM_3_PUMPKIN
    // ```
    // #### `args`
    // - None
    VB_HONEYCOMB_PUMPKIN_REQUIREMENT_MET,

    // What Brentilda says after her hint: her offer to heal, or ASSET_D38_DIALOG_BOTTLES_ALL_MOVES_LEARNED when
    // there's nothing to heal.
    // #### `result`
    // ```c
    // text_id == ((ActorLocal_lair_5640 *)&this->local)->unk0 + 2
    // ```
    // #### `args`
    // - None
    VB_BRENTILDA_HEAL_DIALOG,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_SKY_UPDATE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_SKY_DRAW_BACKDROP_RECT,

    // A season door starting raised once its season is open.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_CCW_SEASON_DOOR_RAISED_INIT,

    // A season door raising its target height 250 above its position. A listener that returns false sets unk1C[1].
    // #### `result`
    // ```c
    // this->state != CH_CCW_SEASON_SWITCH_DOOR_STATE_3_RAISED
    // ```
    // #### `args`
    // - `*Actor` (the door)
    VB_CCW_SEASON_DOOR_RAISE_HEIGHT,

    // Boggy at home in FP once his third jiggy is out.
    // #### `result`
    // ```c
    // jiggyscore_isCollected(JIGGY_2C_FP_BOGGY_3) || jiggyscore_isSpawned(JIGGY_2C_FP_BOGGY_3)
    // ```
    // #### `args`
    // - `*Actor` (Boggy)
    VB_BOGGY_HOME_VISIBLE,

    // A level's last jiggy, which plays its fanfare.
    // #### `result`
    // ```c
    // item_getCount(ITEM_E_JIGGY) == lastJiggyCount // the jig, before the count goes up
    // item_getCount(ITEM_E_JIGGY) == 10             // the fanfare
    // ```
    // #### `args`
    // - `*ActorMarker` (the jiggy; NULL from the fanfare)
    VB_LAST_JIGGY_FANFARE,

    // A jigsaw podium marked as stood on when the player touches it.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*ActorMarker` (the podium)
    VB_JIGSAW_PODIUM_COLLIDE,

    // #### `result`
    // ```c
    // sp50
    // ```
    // #### `args`
    // - `s32` (the map)
    VB_HEALTH_HUD_SHOW,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (item)
    // - `*s32` (diff)
    VB_ITEM_ADJUST_BY_DIFF,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the hut)
    VB_MM_HUT_SPAWN_EXPLOSION,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*ActorMarker` (Nabnut)
    VB_NABNUT_SNORE_SFX,

    // A sound of the carried acorn as it comes out, which a listener may change. The result is unused.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*s32` (enum sfx_e: SFX_3F2_BOING, then SFX_5_BANJO_LANDING_01)
    VB_CARRIED_ACORN_SFX,

    // Snacker chasing a swimmer in TTC: below y 600 and outside the sandcastle's and Blubber's ship's circles.
    // #### `result`
    // ```c
    // player_position[1] < 600.0f && !__snackerctl_player_within_distance(2478.0f, 4586.0f, 1750.0f) &&
    //     !__snackerctl_player_within_distance(-400.0, 2315.0f, 2000.0f)
    // ```
    // #### `args`
    // - `*f32` (player_position)
    VB_SNACKER_TTC_ZONE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the baddie)
    VB_HUMANOID_BADDIE_NOTICE_PLAYER,

    // A humanoid baddie that has turned to the player going on alert and playing its found-player sound. A listener
    // that returns false has to set its state.
    // #### `result`
    // ```c
    // func_80329480(this)
    // ```
    // #### `args`
    // - `*Actor` (the baddie)
    VB_HUMANOID_BADDIE_ALERT,

    // #### `result`
    // ```c
    // fileProgressFlag_get(this->modelCacheIndex - ACTOR_368_5_MUMBO_TOKEN_SIGN + FILEPROG_90_PAID_TERMITE_COST)
    // ```
    // #### `args`
    // - `*Actor` (the sign)
    VB_MUMBO_SIGN_PAID,

    // Sir Slush arming his snowballs once he has been drawn.
    // #### `result`
    // ```c
    // this->marker->unk14_21
    // ```
    // #### `args`
    // - `*Actor` (Sir Slush)
    VB_SNOWMAN_ARM,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum sfx_e: SFX_A7_WOODEN_SWOSH or SFX_3F5_UNKNOWN)
    VB_SNOWMAN_ATTACK_SFX,

    // The static camera of a switch's reveal as the player arrives on its map.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (the static camera)
    VB_SWITCH_CUTSCENE_STATIC_CAMERA,

    // A cutscene puppet's appendages shown or hidden by its anim sequence before it draws.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the puppet)
    VB_CUTSCENE_ACTOR_APPENDAGES,

    // The appendage selectors zeroed before the player's or a prop model's draw.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_MODEL_APPENDAGES_CLEAR,

    // A listener that returns false sets the depth mode of an emitter's next model particle.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*ParticleEmitter`
    VB_PARTICLE_MODEL_DEPTH_MODE,

    // #### `result`
    // ```c
    // jiggyscore_isCollected(JIGGY_43_GV_HISTUP)  // Rubee
    // jiggyscore_isSpawned(JIGGY_45_GV_GOBI_2)    // Trunker
    // jiggyscore_isCollected(JIGGY_4B_CCW_GNAWTY) // Gnawty, summer and swimming
    // ```
    // #### `args`
    // - `*Actor` (the actor)
    VB_ACTOR_JIGGY_CHECK,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_CLANKER_CREAK_SFX,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the Grublin Hood)
    VB_GRUBLIN_HOOD_EMIT_HAT,

    // A listener that returns false skips activateDoubleHealth and gcpausemenu_80314AC8.
    // #### `result`
    // ```c
    // this->actorTypeSpecificField == 0xB
    // ```
    // #### `args`
    // - `*Actor` (the picture)
    VB_DOUBLE_HEALTH_PICTURE_COMPLETE,

    // #### `result`
    // ```c
    // mapSpecificFlags_get(SM_SPECIFIC_FLAG_1_TALKED_TO_BOTTLES)
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_SM_BOTTLES_TALKED,

    // The intro Bottles' first talk marking him talked to. A listener that returns false has to record it.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_SM_BOTTLES_SET_TALKED,

    // The intro Bottles' first talk pointing the camera at the lair. A listener that returns false sets the camera.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_SM_BOTTLES_INTRO_CAMERA,

    // Bottles holding the player to face him as a talk starts.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    VB_SM_BOTTLES_LOCK_PLAYER,

    // B at the intro or bridge Bottles, or at one whose move is known, starting a talk.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (Bottles)
    // - `s32` (his move is known)
    VB_SM_BOTTLES_B_PRESS_TALK,

    // A carried object leaving the player's hands taking one from its item count.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum actor_e, the carried actor)
    VB_CARRIED_OBJECT_ITEM_DEC,

    // A listener that returns false sets the alpha.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the shadow)
    VB_PLAYER_SHADOW_OPAQUE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_CLANKER_DRAW,

    // An unlocked Stop 'N' Swop item changing the music: the cellar's and Wozza's cave's second tracks, and the map
    // tracks the eggs swap.
    // #### `result`
    // ```c
    // sns_get_item_state(item, SNS_UNLOCKED)
    // ```
    // #### `args`
    // - `s32` (enum StopNSwop_Item)
    VB_SNS_MUSIC_UNLOCKED,

    // A listener that returns false leaves gSaveData alone and has to store the state.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (enum StopNSwop_Item)
    // - `s32` (SNS_COLLECTED or SNS_UNLOCKED)
    // - `s32` (the state)
    VB_SNS_SET_ITEM_STATE,

    // #### `result`
    // ```c
    // sns_get_item_state(SNS_ITEM_ICE_KEY, SNS_COLLECTED)
    // ```
    // #### `args`
    // - `*Actor` (the key)
    VB_ICE_KEY_COLLECTED,

    // Picking up the ice key marking it collected. A listener that returns false has to record it.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the key)
    VB_ICE_KEY_PICKUP_COLLECT,

    // A Stop 'N' Swop egg's pickup queuing the text for the first or second egg.
    // #### `result`
    // ```c
    // tmp1 < 3
    // ```
    // #### `args`
    // - `s32` (tmp1, the eggs collected)
    VB_SNS_EGG_PICKUP_DIALOG,

    // #### `result`
    // ```c
    // randf() < 0.015
    // ```
    // #### `args`
    // - `*Actor` (the jiggy)
    VB_JIGGY_SHINE,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `*Actor` (the collectible)
    VB_COLLECTIBLE_LANDING_SFX,

    // #### `result`
    // ```c
    // level_get() == LEVEL_6_LAIR || level_get() == LEVEL_C_BOSS
    // ```
    // #### `args`
    // - `*s32` (the value shown)
    VB_NOTE_COUNTER_SHOWS_TOTAL,

    // A touched warp cauldron's partner being active.
    // #### `result`
    // ```c
    // fileProgressFlag_get(((actor->actorTypeSpecificField - 1) ^ 1) + 0x49)
    // ```
    // #### `args`
    // - `s32` (enum file_progress_e, the partner's flag)
    VB_WARP_CAULDRON_PARTNER_ACTIVE,

    // A listener that returns true has filled the position.
    // #### `result`
    // ```c
    // player_getExitPosition(sp20, sp24)
    // ```
    // #### `args`
    // - `s32` (the exit)
    // - `*s32` (the position, 3)
    VB_PLAYER_EXIT_POSITION,

    // A listener that returns false has filled the yaw.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - `s32` (the exit)
    // - `*s32` (the yaw)
    VB_PLAYER_EXIT_YAW,

    // #### `result`
    // ```c
    // sCore2_37E50Underwater.camera_underwater
    // ```
    // #### `args`
    // - None
    VB_UNDERWATER_TINT_DRAW,

    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_TERMITE_FOOTSTEP_SFX,

    // A listener that returns false hides the map's translucent model; its collision stays.
    // #### `result`
    // ```c
    // true
    // ```
    // #### `args`
    // - None
    VB_MAP_MODEL_XLU_DRAW,

    // A model's matrix rotating by yaw, then pitch, then roll. A listener that returns false has rotated it.
    // #### `result`
    // ```c
    // rotation != NULL
    // ```
    // #### `args`
    // - `*f32` (the rotation: pitch, yaw, roll, or NULL)
    VB_MODEL_MATRIX_ROTATE,

    // Text in a font other than the dialog font drawing in white, whatever its color. A listener that returns false
    // draws it in its color and alpha.
    // #### `result`
    // ```c
    // print_sCurrentFont != 0
    // ```
    // #### `args`
    // - `*u8` (the text)
    VB_PRINT_FONT_WHITE,

    VB_COUNT,
} VBehaviorID;

typedef enum DoorCameraId {
    GV_DOOR_CAM_SUN,     // sun switch (flag 3)
    GV_DOOR_CAM_STAR,    // star switch / trapdoor (flag 5)
    GV_DOOR_CAM_KAZOOIE, // beak-bomb door (flag 6)
    GV_DOOR_CAM_JINXY,   // Jinxy sneeze (flags 0, 1)
    MMM_DOOR_CAM_CHURCH, // church door, Tumblar challenge (flag 0)
} DoorCameraId;

typedef enum InvertControlType {
    INVERT_CAMERA_X,
    INVERT_CAMERA_Y,
    INVERT_FIRST_PERSON_X,
} InvertControlType;

DEFINE_EVENT(VanillaBehavior, VBehaviorID id; bool* should; va_list * originalArgs;);

#ifdef __cplusplus
extern "C" {
#endif
extern bool EventSystem_Should(VBehaviorID id, uint32_t result, ...);
extern int EventSystem_InvertControl(InvertControlType type);
#ifdef __cplusplus
}

// functions.h includes this header, and C++ files include functions.h inside extern "C".
extern "C++" {
ListenerID VanillaBehavior_RegisterListener(VBehaviorID id, const char* name, EventPriority priority,
                                            EventCallback callback, const char* file, int line);
void VanillaBehavior_UnregisterListener(VBehaviorID id, ListenerID listenerId);
ListenerID ActorEvent_RegisterListener(EventID* event, EventCallback forward, const char* name, int32_t actorId,
                                       EventCallback callback, EventPriority priority, const char* file, int line);
void ActorEvent_UnregisterListener(EventID* event, int32_t actorId, ListenerID listenerId);
void ActorEvent_Forward(EventID* event, IEvent* payload);
template <EventID* Event> void ActorEvent_ForwardTo(IEvent* payload) {
    ActorEvent_Forward(Event, payload);
}
}
#endif

// Lighthouse variant of CALL_CANCELLABLE_RETURN_EVENT: returns the event payload's
// `result` field when a listener cancels, rather than a bare void return.
#undef CALL_CANCELLABLE_RETURN_EVENT
#define CALL_CANCELLABLE_RETURN_EVENT(eventType, ...)                                      \
    eventType eventType##_ = { { false }, __VA_ARGS__ };                                   \
    EventSystemCallEvent(eventType##ID, &eventType##_, __FILE__, __LINE__, FILE_AND_LINE); \
    if (eventType##_.Event.Cancelled) {                                                    \
        return eventType##_.result;                                                        \
    }

#define REGISTER_VB_SHOULD(idToCheck, priority, ...)              \
    VanillaBehavior_RegisterListener(                             \
        idToCheck, #idToCheck, priority,                          \
        [](IEvent* event) {                                       \
            auto* ev = reinterpret_cast<VanillaBehavior*>(event); \
            bool* should = ev->should;                            \
            va_list args;                                         \
            va_copy(args, *ev->originalArgs);                     \
            __VA_ARGS__;                                          \
            va_end(args);                                         \
        },                                                        \
        __FILE__, __LINE__)

#define COND_HOOK(eventId, priority, condition, ...)                                                          \
    {                                                                                                         \
        static ListenerID listenerId = -1;                                                                    \
        if (listenerId != -1) {                                                                               \
            UNREGISTER_LISTENER(eventId, listenerId);                                                         \
            listenerId = -1;                                                                                  \
        }                                                                                                     \
        if (condition) {                                                                                      \
            listenerId = EventSystemRegisterListener(eventId##ID, __VA_ARGS__, priority, __FILE__, __LINE__); \
        }                                                                                                     \
    }
// Its priority orders it only against other COND_ID_HOOKs on the same actor id; they all run inside one
// NORMAL-priority listener on the event.
#define COND_ID_HOOK(eventId, actorId, priority, condition, ...)                                                   \
    {                                                                                                              \
        static_assert(offsetof(eventId, actor) == offsetof(ActorEventPayload, actor), "needs Actor* actor first"); \
        static ListenerID listenerId = -1;                                                                         \
        if (listenerId != -1) {                                                                                    \
            ActorEvent_UnregisterListener(&eventId##ID, actorId, listenerId);                                      \
            listenerId = -1;                                                                                       \
        }                                                                                                          \
        if (condition) {                                                                                           \
            listenerId = ActorEvent_RegisterListener(&eventId##ID, ActorEvent_ForwardTo<&eventId##ID>, #eventId,   \
                                                     actorId, __VA_ARGS__, priority, __FILE__, __LINE__);          \
        }                                                                                                          \
    }
#define COND_VB_SHOULD(id, priority, condition, ...)                    \
    {                                                                   \
        static ListenerID listenerId = -1;                              \
        if (listenerId != -1) {                                         \
            VanillaBehavior_UnregisterListener(id, listenerId);         \
            listenerId = -1;                                            \
        }                                                               \
        if (condition) {                                                \
            listenerId = REGISTER_VB_SHOULD(id, priority, __VA_ARGS__); \
        }                                                               \
    }

#include "List/EngineEvent.h"
#include "List/BehaviorEvent.h"
#include "List/GameEvent.h"

typedef struct {
    IEvent Event;
    Actor* actor;
} ActorEventPayload;

#ifdef __cplusplus
extern "C" {
#endif
bool EventSystem_ShouldActorDraw(Actor* actor);
bool EventSystem_ShouldActorUpdate(Actor* actor);
#ifdef __cplusplus
}
#endif
