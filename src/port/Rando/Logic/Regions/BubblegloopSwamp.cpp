#include "port/Rando/Logic/Logic.h"
#include "port/ShipInit.hpp"

using namespace Rando::Logic;

// clang-format off
static RegisterShipInitFunc initFunc([]() {
    Regions[RR_BUBBLEGLOOP_SWAMP] = Region{ .name = "Bubblegloop Swamp",
        .checks = {
            // The eggs by Bottles in BGS
            CHECK(RC_BGS_BLUE_EGG_BEHIND_ENTRANCE_1,                    true),
            CHECK(RC_BGS_BLUE_EGG_BEHIND_ENTRANCE_2,                    true),
            CHECK(RC_BGS_BLUE_EGG_BEHIND_ENTRANCE_3,                    true),
            CHECK(RC_BGS_BLUE_EGG_BEHIND_ENTRANCE_4,                    true),
            CHECK(RC_BGS_BLUE_EGG_BEHIND_ENTRANCE_5,                    true),
            // The eggs clustered in an alcove along the elevated walkway path
            CHECK(RC_BGS_BLUE_EGG_ELEVATED_WALKWAY_1,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_BLUE_EGG_ELEVATED_WALKWAY_2,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_BLUE_EGG_ELEVATED_WALKWAY_3,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_BLUE_EGG_ELEVATED_WALKWAY_4,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_BLUE_EGG_ELEVATED_WALKWAY_5,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_BLUE_EGG_ELEVATED_WALKWAY_6,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            //
            CHECK(RC_BGS_BLUE_EGG_MAZE_WALKWAY_1,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_BLUE_EGG_MAZE_WALKWAY_2,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_BLUE_EGG_MAZE_WALKWAY_3,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_BLUE_EGG_MAZE_WALKWAY_4,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_BLUE_EGG_MAZE_WALKWAY_5,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            // May need flap flip in addition to climb, if jump higher doesn't do it
            CHECK(RC_BGS_BLUE_EGG_POLE_NEAR_BLUE_JINJO_1,               CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_BLUE_EGG_POLE_NEAR_BLUE_JINJO_2,               CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_BLUE_EGG_POLE_NEAR_BLUE_JINJO_3,               CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_BLUE_EGG_POLE_NEAR_ENTRANCE_1,                 CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_BLUE_EGG_POLE_NEAR_ENTRANCE_2,                 CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_BLUE_EGG_POLE_NEAR_ENTRANCE_3,                 CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            // Two red flibbits and two blue eggs on the way to the big pink egg
            CHECK(RC_BGS_BLUE_EGG_STUMP_NEAR_BIG_EGG_1,                 true),
            CHECK(RC_BGS_BLUE_EGG_STUMP_NEAR_BIG_EGG_2,                 true),
            // Blue eggs behind tanktup in the swamp hazard
            CHECK(RC_BGS_BLUE_EGG_SWAMP_BEHIND_TANKTUP_1,               true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_BEHIND_TANKTUP_2,               true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_BEHIND_TANKTUP_3,               true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_BEHIND_TANKTUP_4,               true),
            // These can also be collected by taking some damage
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_HUTS_1,                    true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_HUTS_2,                    true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_HUTS_3,                    true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_MR_VILES_1,                true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_MR_VILES_2,                true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_MR_VILES_3,                true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_MR_VILES_4,                true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_MR_VILES_5,                true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_MR_VILES_6,                true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_SWITCH_1,                  true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_SWITCH_2,                  true),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_NEAR_SWITCH_3,                  true),
            // The checks underneath the huts need small height (croc)
            CHECK(RC_BGS_BLUE_EGG_SWAMP_UNDER_HUTS_1,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_UNDER_HUTS_2,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_UNDER_HUTS_3,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_BLUE_EGG_SWAMP_UNDER_HUTS_4,                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            // The extra life above the big pink egg needs flap flip and may be missable if the player solves the egg first
            CHECK(RC_BGS_EXTRA_LIFE_ABOVE_THE_EGG, 		                CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP)),
            //
            CHECK(RC_BGS_EXTRA_LIFE_SWAMP_BY_THE_HUTS, 		            true),
            //
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_ELEVATED_WALKWAY_1, 		    CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || (CAN_USE_ABILITY(ABILITY_10_TALON_TROT) && CAN_ATTACK)),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_ELEVATED_WALKWAY_2, 		    CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || (CAN_USE_ABILITY(ABILITY_10_TALON_TROT) && CAN_ATTACK)),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_ELEVATED_WALKWAY_3, 		    CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || (CAN_USE_ABILITY(ABILITY_10_TALON_TROT) && CAN_ATTACK)),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_MAZE_ENTRANCE_1, 		CAN_ATTACK),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_MAZE_ENTRANCE_2, 		CAN_ATTACK),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_MAZE_ENTRANCE_3, 		CAN_ATTACK),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_TANKTUP_1, 		        CAN_ATTACK),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_TANKTUP_2, 		        CAN_ATTACK),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_TANKTUP_3, 		        CAN_ATTACK),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_WARP_PAD_1, 		    CAN_ATTACK),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_WARP_PAD_2, 		    CAN_ATTACK),
            CHECK(RC_BGS_HONEYCOMB_BEEHIVE_NEAR_WARP_PAD_3, 		    CAN_ATTACK),
            // Croctus needs eggs, talon trot for elevated walkway, beak buster for the mud huts, and shock spring to get to the top of them
            CHECK(RC_BGS_JIGGY_CROCTUS, 		                    	CAN_USE_ABILITY(ABILITY_6_EGGS) && CAN_USE_ABILITY(ABILITY_10_TALON_TROT) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) && CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP)),
            // Needs beak buster to be able to activate the switch and talon trot for elevated walkway
            CHECK(RC_BGS_JIGGY_ELEVATED_WALKWAY, 		        	    CAN_USE_ABILITY(ABILITY_10_TALON_TROT) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            // Yellow flibbits need only be attacked, wonderwing included. A croc's bite kills them too
            CHECK(RC_BGS_JIGGY_FLIBBITS,	                           	CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_ATTACK),
            //
            CHECK(RC_BGS_JIGGY_HUTS, 			                        CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            //
            CHECK(RC_BGS_JIGGY_JINJO,            		            	CAN_COLLECT_JINJOS(LEVEL_4_BUBBLEGLOOP_SWAMP)),
            // The player can take damage in the maze, but usually they won't have enough health to survive it
            CHECK(RC_BGS_JIGGY_MAZE,                            		CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            //
            CHECK(RC_BGS_JIGGY_PINKEGG, 		                	    CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) && CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP) && CAN_USE_ABILITY(ABILITY_0_BARGE)),
            //
            CHECK(RC_BGS_JIGGY_TANKTUP,                 		    	CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            //
            CHECK(RC_BGS_JINJO_BLUE,             	        	    	CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_JINJO_GREEN,                   		    	CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_JINJO_ORANGE,           	        	    	true),
            CHECK(RC_BGS_JINJO_PINK,             	        	    	CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_JINJO_YELLOW,           		            	true),
            //
            CHECK(RC_BGS_MOLEHILL_WADING_BOOTS,                         true),
            //
            CHECK(RC_BGS_MUMBO_TOKEN_ALCOVE_ABOVE_YELLOW_FLIBBITS,   	CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_MUMBO_TOKEN_BEHIND_MUMBOS_SKULL,            	CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_MUMBO_TOKEN_BEHIND_YELLOW_JINJO,      	    	true),
            CHECK(RC_BGS_MUMBO_TOKEN_FLOATING_BETWEEN_HUT_AND_CROCTUS, 	CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            CHECK(RC_BGS_MUMBO_TOKEN_TOP_OF_POLE_NEXT_TO_BIG_EGG,   	CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_MUMBO_TOKEN_UNDER_HUT_1,          		    	CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_MUMBO_TOKEN_UNDER_HUT_2,                     	CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            //
            CHECK(RC_BGS_NOTE_ABOVE_MR_VILES_1,                         true),
            CHECK(RC_BGS_NOTE_ABOVE_MR_VILES_2,                         true),
            CHECK(RC_BGS_NOTE_ABOVE_MR_VILES_3,                         true),
            CHECK(RC_BGS_NOTE_ABOVE_MR_VILES_4,                         true),
            CHECK(RC_BGS_NOTE_ABOVE_MR_VILES_5,                         true),
            //
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_1, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_2, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_3, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_4, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_5, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_6, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_7, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_8, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_9, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_10, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_11, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_12, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_13, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_14, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_15, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_16, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_17, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_18, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_19, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            CHECK(RC_BGS_NOTE_ELEVATED_WALKWAY_20, 			            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_10_TALON_TROT)),
            //
            CHECK(RC_BGS_NOTE_FIFTH_SHORT_SWAMP_LOG_1, 			        true),
            CHECK(RC_BGS_NOTE_FIFTH_SHORT_SWAMP_LOG_2, 			        true),
            CHECK(RC_BGS_NOTE_FIFTH_SHORT_SWAMP_LOG_3, 			        true),
            CHECK(RC_BGS_NOTE_FIRST_SHORT_SWAMP_LOG_1, 			        true),
            CHECK(RC_BGS_NOTE_FIRST_SHORT_SWAMP_LOG_2, 			        true),
            CHECK(RC_BGS_NOTE_FIRST_SHORT_SWAMP_LOG_3, 			        true),
            CHECK(RC_BGS_NOTE_FOURTH_SHORT_SWAMP_LOG_1, 		        true),
            CHECK(RC_BGS_NOTE_FOURTH_SHORT_SWAMP_LOG_2, 		        true),
            CHECK(RC_BGS_NOTE_FOURTH_SHORT_SWAMP_LOG_3, 		        true),
            //
            CHECK(RC_BGS_NOTE_HUT_BUNDLE_1,                             CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            CHECK(RC_BGS_NOTE_HUT_BUNDLE_2,                             CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            CHECK(RC_BGS_NOTE_HUT_BUNDLE_3,                             CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            CHECK(RC_BGS_NOTE_HUT_BUNDLE_4,                             CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            CHECK(RC_BGS_NOTE_HUT_BUNDLE_5,                             CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            //
            CHECK(RC_BGS_NOTE_LOG_BRIDGE_NEAR_WARP_PAD_1, 		    	true),
            CHECK(RC_BGS_NOTE_LOG_BRIDGE_NEAR_WARP_PAD_2, 		    	true),
            CHECK(RC_BGS_NOTE_LOG_BRIDGE_NEAR_WARP_PAD_3, 		    	true),
            CHECK(RC_BGS_NOTE_LOG_BRIDGE_NEAR_WARP_PAD_4, 		    	true),
            CHECK(RC_BGS_NOTE_LOG_BRIDGE_NEAR_WARP_PAD_5, 		    	true),
            // Technically the maze can be walked through without moves, but the player would likely take too much damage before reaching the end
            CHECK(RC_BGS_NOTE_MAZE_1,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_2,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_3,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_4,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_5,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_6,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_7,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_8,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_9,                                   CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_10,                                  CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_11,                                  CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_BGS_NOTE_MAZE_12,                                  CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) || CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            //
            CHECK(RC_BGS_NOTE_POLE_NEAR_BLUE_JINJO_1,                   CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_NOTE_POLE_NEAR_BLUE_JINJO_2,                   CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            CHECK(RC_BGS_NOTE_POLE_NEAR_BLUE_JINJO_3,                   CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            //
            CHECK(RC_BGS_NOTE_SECOND_SHORT_SWAMP_LOG_1, 	            true),
            CHECK(RC_BGS_NOTE_SECOND_SHORT_SWAMP_LOG_2, 		        true),
            CHECK(RC_BGS_NOTE_SECOND_SHORT_SWAMP_LOG_3, 		        true),
            //
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_BLUE_JINJO_1,                true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_BLUE_JINJO_2,                true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_BLUE_JINJO_3,                true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_BLUE_JINJO_4,                true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_BLUE_JINJO_5,                true),
            //
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_HUTS_1,                      true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_HUTS_2,                      true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_HUTS_3,                      true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_HUTS_4,                      true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_HUTS_5,                      true),
            //
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_LARGE_EGG_1, 		        true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_LARGE_EGG_2, 	            true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_LARGE_EGG_3, 	            true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_LARGE_EGG_4, 	            true),
            CHECK(RC_BGS_NOTE_SWAMP_BEHIND_LARGE_EGG_5, 	            true),
            //
            CHECK(RC_BGS_NOTE_SWAMP_UNDER_HUTS_1,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_NOTE_SWAMP_UNDER_HUTS_2,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_NOTE_SWAMP_UNDER_HUTS_3,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_NOTE_SWAMP_UNDER_HUTS_4,                       CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            //
            CHECK(RC_BGS_NOTE_TANKTUP_FEET_1,                           true),
            CHECK(RC_BGS_NOTE_TANKTUP_FEET_2,                           true),
            CHECK(RC_BGS_NOTE_TANKTUP_FEET_3,                           true),
            CHECK(RC_BGS_NOTE_TANKTUP_FEET_4,                           true),
            //
            CHECK(RC_BGS_NOTE_THIRD_SHORT_SWAMP_LOG_1, 			        true),
            CHECK(RC_BGS_NOTE_THIRD_SHORT_SWAMP_LOG_2, 			        true),
            CHECK(RC_BGS_NOTE_THIRD_SHORT_SWAMP_LOG_3, 			        true),
        },
        .connections = {
            CONNECTION(RR_BUBBLEGLOOP_SWAMP_INTERIOR_MR_VILES,              CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CONNECTION(RR_BUBBLEGLOOP_SWAMP_INTERIOR_MUMBOS_SKULL,          CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CONNECTION(RR_BUBBLEGLOOP_SWAMP_INTERIOR_TANKTUP,               CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            CONNECTION(RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_BUBBLEGLOOP_SWAMP,  true),
        },
        .events = {
            EVENT(RA_WITCH_SWITCH_BUBBLEGLOOP_SWAMP, CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) && CAN_USE_ABILITY(ABILITY_D_SHOCK_JUMP)),
        },
    };
    Regions[RR_BUBBLEGLOOP_SWAMP_INTERIOR_MR_VILES] = Region{ .name = "Mr. Vile Interior",
        .checks = {
            CHECK(RC_BGS_BLUE_EGG_INSIDE_MR_VILES_1,            true),
            CHECK(RC_BGS_BLUE_EGG_INSIDE_MR_VILES_2,            true),
            // Testing this is so annoying
            CHECK(RC_BGS_EXTRA_LIFE_MR_VILE_1,          	    CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) && CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            CHECK(RC_BGS_EXTRA_LIFE_MR_VILE_2,          	    CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) && CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            CHECK(RC_BGS_EXTRA_LIFE_MR_VILE_3,          	    CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC) && CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            //
            CHECK(RC_BGS_JIGGY_MR_VILE,          	            CAN_USE_TRANSFORMATION(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_MUMBO_TOKEN_INSIDE_MR_VILES,           true),
            CHECK(RC_BGS_NOTE_INSIDE_MR_VILES_LEFT_NOSTRIL_1,   true),
            CHECK(RC_BGS_NOTE_INSIDE_MR_VILES_LEFT_NOSTRIL_2,   true),
            CHECK(RC_BGS_NOTE_INSIDE_MR_VILES_LEFT_NOSTRIL_3,   true),
            CHECK(RC_BGS_NOTE_INSIDE_MR_VILES_RIGHT_NOSTRIL_1,  true),
            CHECK(RC_BGS_NOTE_INSIDE_MR_VILES_RIGHT_NOSTRIL_2,  true),
            CHECK(RC_BGS_NOTE_INSIDE_MR_VILES_RIGHT_NOSTRIL_3,  true),
        },
        .connections = {
            CONNECTION(RR_BUBBLEGLOOP_SWAMP, true),
        },
    };

    Regions[RR_BUBBLEGLOOP_SWAMP_INTERIOR_MUMBOS_SKULL] = Region{ .name = "Inside Mumbo's Skull",
        .checks = {
            CHECK(RC_BGS_EMPTY_HONEYCOMB_MUMBOS, 		    CAN_USE_ABILITY(ABILITY_7_FEATHERY_FLAP) || CAN_USE_ABILITY(ABILITY_B_RATATAT_RAP)),
            CHECK(RC_BGS_MUMBOS_SKULL_PAYMENT, CAN_PAY_MUMBO(TRANSFORM_5_CROC)),
            CHECK(RC_BGS_MUMBO_TOKEN_INSIDE_MUMBOS_SKULL,   true),
    
        },
        .connections = {
            CONNECTION(RR_BUBBLEGLOOP_SWAMP, true),
        },
    };

    Regions[RR_BUBBLEGLOOP_SWAMP_INTERIOR_TANKTUP] = Region{ .name = "Tanktup Interior",
        .checks = {
            CHECK(RC_BGS_BLUE_EGG_INSIDE_TANKTUP_1, true),
            CHECK(RC_BGS_BLUE_EGG_INSIDE_TANKTUP_2, true),
            CHECK(RC_BGS_BLUE_EGG_INSIDE_TANKTUP_3, true),
            CHECK(RC_BGS_BLUE_EGG_INSIDE_TANKTUP_4, true),
            CHECK(RC_BGS_EMPTY_HONEYCOMB_TANKTUP, 	CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP)),
            CHECK(RC_BGS_JIGGY_TIPTUP,              CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            CHECK(RC_BGS_MUMBO_TOKEN_BEHIND_TIPTUP, true),
            CHECK(RC_BGS_NOTE_TANKTUP_INTERIOR_1,   true),
            CHECK(RC_BGS_NOTE_TANKTUP_INTERIOR_2,   true),
            CHECK(RC_BGS_NOTE_TANKTUP_INTERIOR_3,   true),
            CHECK(RC_BGS_NOTE_TANKTUP_INTERIOR_4,   true),
            CHECK(RC_BGS_NOTE_TANKTUP_INTERIOR_5,   true),
            CHECK(RC_BGS_NOTE_TANKTUP_INTERIOR_6,   true),
        },
        .connections = {
            CONNECTION(RR_BUBBLEGLOOP_SWAMP, true),
        },
    };

});
// clang-format on
