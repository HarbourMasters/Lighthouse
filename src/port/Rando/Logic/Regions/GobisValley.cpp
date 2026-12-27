#include "port/Rando/Logic/Logic.h"
#include "port/ShipInit.hpp"

using namespace Rando::Logic;

// clang-format off
static RegisterShipInitFunc initFunc([]() {
    Regions[RR_GOBIS_VALLEY_ENTRANCE] = Region{ .name = "Gobi's Valley",
        .checks = {
            CHECK(RC_GV_BLUE_EGG_ENTRANCE_1,                CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_BLUE_EGG_ENTRANCE_2,                CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_BLUE_EGG_ENTRANCE_3,                CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_BLUE_EGG_ENTRANCE_4,                CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_BLUE_EGG_ENTRANCE_5,                CAN_USE_ABILITY(ABILITY_F_DIVE)),
            //
            CHECK(RC_GV_EMPTY_HONEYCOMB_GOBI, 	            CAN_ACCESS_REGION(RR_GOBIS_VALLEY_UPPER_AREA) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) && CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_9_FLIGHT)),
            //
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_NEAR_WARP_PAD_1, 	CAN_ATTACK),
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_NEAR_WARP_PAD_2, 	CAN_ATTACK),
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_NEAR_WARP_PAD_3, 	CAN_ATTACK),
            //
            CHECK(RC_GV_JIGGY_GOBI_2, 			            CAN_ACCESS_REGION(RR_GOBIS_VALLEY_UPPER_AREA) && CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) && CAN_EXTEND_JUMP_DISTANCE && CAN_USE_ABILITY(ABILITY_5_CLIMB)),
            //
            CHECK(RC_GV_JIGGY_JINJO, 			            CAN_COLLECT_JINJOS(LEVEL_7_GOBIS_VALLEY)),
            //
            CHECK(RC_GV_JINJO_BLUE, 			            true),
            CHECK(RC_GV_JINJO_YELLOW, 			            true),
            //
            CHECK(RC_GV_MUMBO_TOKEN_BOTTOM_OF_MOAT,         true),
            //
            CHECK(RC_GV_NOTE_ENTRANCE_1, 		            true),
            CHECK(RC_GV_NOTE_ENTRANCE_2, 		            true),
            CHECK(RC_GV_NOTE_ENTRANCE_3, 		            CAN_USE_ABILITY(ABILITY_10_TALON_TROT) || CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            CHECK(RC_GV_NOTE_ENTRANCE_4, 		            CAN_USE_ABILITY(ABILITY_10_TALON_TROT) || CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            CHECK(RC_GV_NOTE_ENTRANCE_5, 		            CAN_USE_ABILITY(ABILITY_10_TALON_TROT) || CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            //
            CHECK(RC_GV_NOTE_MOAT_BOTTOM_1, 	            CAN_ACCESS(RA_DRAIN_WATER_PYRAMID)),
            CHECK(RC_GV_NOTE_MOAT_BOTTOM_2, 	            CAN_ACCESS(RA_DRAIN_WATER_PYRAMID)),
            CHECK(RC_GV_NOTE_MOAT_BOTTOM_3, 	            CAN_ACCESS(RA_DRAIN_WATER_PYRAMID)),
            CHECK(RC_GV_NOTE_MOAT_BOTTOM_4, 	            CAN_ACCESS(RA_DRAIN_WATER_PYRAMID)),
            CHECK(RC_GV_NOTE_MOAT_BOTTOM_5, 	            CAN_ACCESS(RA_DRAIN_WATER_PYRAMID)),
            CHECK(RC_GV_NOTE_MOAT_BOTTOM_6, 	            CAN_ACCESS(RA_DRAIN_WATER_PYRAMID)),
        },
        .connections = {
            CONNECTION(RR_GOBIS_VALLEY_UPPER_AREA,                      CAN_USE_ABILITY(ABILITY_10_TALON_TROT) || CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            CONNECTION(RR_GRUNTILDAS_LAIR_NEAR_ENTRANCE_GOBIS_VALLEY,   true),
        },
    };

    Regions[RR_GOBIS_VALLEY_INTERIOR_MATCH_GAME_PYRAMID] = Region{ .name = "Match Game Pyramid Interior",
        .checks = {
            CHECK(RC_GV_JIGGY_MATCHING_GAME, 				    CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            //
            CHECK(RC_GV_MUMBO_TOKEN_INSIDE_MEMORY_GAME_ROOM,    true),
            //
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_INTERIOR_1,     true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_INTERIOR_2,     true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_INTERIOR_3,     true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_INTERIOR_4,     true),
        },
        .connections = {
            CONNECTION(RR_GOBIS_VALLEY_UPPER_AREA, true),
        },
    };

    Regions[RR_GOBIS_VALLEY_INTERIOR_MAZE_PYRAMID] = Region{ .name = "Maze Pyramid Interior",
        .checks = {
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_1,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_2,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_3,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_4,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_5,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_6,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_7,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_8,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_9,           true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_10,          true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_11,          true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_12,          true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_13,          true),
            CHECK(RC_GV_BLUE_EGG_MAZE_PYRAMID_INTERIOR_14,          true),
            //
            CHECK(RC_GV_EXTRA_LIFE_INSIDE_SANDYBUTTS_TOMB, 			true),
            //
            CHECK(RC_GV_JIGGY_MAZE, 								true),
            //
            CHECK(RC_GV_JINJO_PINK, 								true),
            //
            CHECK(RC_GV_MUMBO_TOKEN_BEHIND_SANDYBUTTS_SARCOPHAGUS, 	true),
            //
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_INTERIOR_1, 				true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_INTERIOR_2, 				true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_INTERIOR_3, 				true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_INTERIOR_4, 				true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_INTERIOR_5, 				true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_INTERIOR_6, 				true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_INTERIOR_7, 				true),
        },
        .connections = {
            CONNECTION(RR_GOBIS_VALLEY_UPPER_AREA, true),
        },
        .events = {
            EVENT(RA_WITCH_SWITCH_GOBIS_VALLEY, CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
        }
    };

    Regions[RR_GOBIS_VALLEY_INTERIOR_RUBEES_PYRAMID] = Region{ .name = "Rubee's Pyramid Interior",
        .checks = {
            CHECK(RC_GV_JIGGY_HISTUP, 			    CAN_USE_ABILITY(ABILITY_6_EGGS) && CAN_USE_ABILITY(ABILITY_5_CLIMB) && CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP)),
            //
            CHECK(RC_GV_MUMBO_TOKEN_NEXT_TO_RUBEE,  true),
            //
            CHECK(RC_GV_NOTE_NEAR_RUBEE_1, 		    true),
            CHECK(RC_GV_NOTE_NEAR_RUBEE_2, 		    true),
            CHECK(RC_GV_NOTE_NEAR_RUBEE_3, 		    true),
            CHECK(RC_GV_NOTE_NEAR_RUBEE_4, 		    true),
            CHECK(RC_GV_NOTE_NEAR_RUBEE_5, 		    true),
            CHECK(RC_GV_NOTE_NEAR_RUBEE_6, 		    true),
            CHECK(RC_GV_NOTE_NEAR_RUBEE_7, 		    true),
            CHECK(RC_GV_NOTE_NEAR_RUBEE_8, 		    true),
        },
        .connections = {
            CONNECTION(RR_GOBIS_VALLEY_UPPER_AREA, true),
        },
    };

    Regions[RR_GOBIS_VALLEY_INTERIOR_SPHYNX] = Region{ .name = "Sphynx Interior",
        .checks = {
            CHECK(RC_GV_BLUE_EGG_SPHYNX_INTERIOR_1, true),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_INTERIOR_2, true),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_INTERIOR_3, true),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_INTERIOR_4, true),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_INTERIOR_5, true),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_INTERIOR_6, true),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_INTERIOR_7, true),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_INTERIOR_8, true),
            //
            CHECK(RC_GV_JIGGY_SHYINX, 			    CAN_USE_ABILITY(ABILITY_6_EGGS)),
            //
            CHECK(RC_GV_JINJO_ORANGE, 			    CAN_USE_ABILITY(ABILITY_6_EGGS)),
            //
            CHECK(RC_GV_MUMBO_TOKEN_INSIDE_JINXY,   true),
            //
            CHECK(RC_GV_NOTE_SPHYNX_INTERIOR_1,     true),
            CHECK(RC_GV_NOTE_SPHYNX_INTERIOR_2,     true),
            CHECK(RC_GV_NOTE_SPHYNX_INTERIOR_3,     CAN_EXTEND_JUMP_DISTANCE && CAN_USE_ABILITY(ABILITY_6_EGGS)),
            CHECK(RC_GV_NOTE_SPHYNX_INTERIOR_4,     CAN_EXTEND_JUMP_DISTANCE && CAN_USE_ABILITY(ABILITY_6_EGGS)),
            CHECK(RC_GV_NOTE_SPHYNX_INTERIOR_5,     CAN_USE_ABILITY(ABILITY_6_EGGS)),
            CHECK(RC_GV_NOTE_SPHYNX_INTERIOR_6,     true),
            CHECK(RC_GV_NOTE_SPHYNX_INTERIOR_7,     true),
        },
        .connections = {
            CONNECTION(RR_GOBIS_VALLEY_UPPER_AREA, true),
        },
    };

    Regions[RR_GOBIS_VALLEY_INTERIOR_WATER_PYRAMID] = Region{ .name = "Water Pyramid Interior",
        .checks = {
            CHECK(RC_GV_BLUE_EGG_WATER_PYRAMID_INTERIOR_1,  CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_BLUE_EGG_WATER_PYRAMID_INTERIOR_2,  CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_BLUE_EGG_WATER_PYRAMID_INTERIOR_3,  CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_BLUE_EGG_WATER_PYRAMID_INTERIOR_4,  CAN_USE_ABILITY(ABILITY_F_DIVE)),
            //
            CHECK(RC_GV_JIGGY_WATER_PYRAMID, 			    CAN_USE_ABILITY(ABILITY_F_DIVE)),
            //
            CHECK(RC_GV_MUMBO_TOKEN_INSIDE_WATER_PYRAMID,   true),
            //
            CHECK(RC_GV_NOTE_WATER_PYRAMID_INTERIOR_1, 	    CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_NOTE_WATER_PYRAMID_INTERIOR_2, 	    CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_NOTE_WATER_PYRAMID_INTERIOR_3, 	    CAN_USE_ABILITY(ABILITY_F_DIVE)),
            CHECK(RC_GV_NOTE_WATER_PYRAMID_INTERIOR_4, 	    CAN_USE_ABILITY(ABILITY_F_DIVE)),
        },
        .connections = {
            CONNECTION(RR_GOBIS_VALLEY_UPPER_AREA, CAN_USE_ABILITY(ABILITY_F_DIVE)),
        },
        .events = {
            EVENT(RA_DRAIN_WATER_PYRAMID, CAN_USE_ABILITY(ABILITY_F_DIVE)),
        }
    };

    Regions[RR_GOBIS_VALLEY_SECRET_CHAMBER] = Region{ .name = "Secret Chamber",
        .checks = {
            CHECK(RC_GV_SNS_BLUE_EGG, CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
        },
        .connections = {
            CONNECTION(RR_GOBIS_VALLEY_UPPER_AREA, true),
        },
    };

    Regions[RR_GOBIS_VALLEY_UPPER_AREA] = Region{ .name = "Upper Areas",
        .checks = {
            CHECK(RC_GV_BLUE_EGG_BEHIND_WATER_PYRAMID_1,            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_BLUE_EGG_BEHIND_WATER_PYRAMID_2,            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_BLUE_EGG_BEHIND_WATER_PYRAMID_3,            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            //
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_1,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_2,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_3,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_4,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_5,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_6,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_7,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_8,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_9,               true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_10,              true),
            CHECK(RC_GV_BLUE_EGG_NEAR_MAZE_PYRAMID_11,              true),
            //
            CHECK(RC_GV_BLUE_EGG_SPHYNX_LEFT_1,                     CAN_EXTEND_JUMP_DISTANCE),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_LEFT_2,                     CAN_EXTEND_JUMP_DISTANCE),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_LEFT_3,                     CAN_EXTEND_JUMP_DISTANCE),
            //
            CHECK(RC_GV_BLUE_EGG_SPHYNX_RIGHT_1,                    CAN_EXTEND_JUMP_DISTANCE),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_RIGHT_2,                    CAN_EXTEND_JUMP_DISTANCE),
            CHECK(RC_GV_BLUE_EGG_SPHYNX_RIGHT_3,                    CAN_EXTEND_JUMP_DISTANCE),
            //
            CHECK(RC_GV_BLUE_EGG_WATER_PYRAMID_TOP_1,               true),
            CHECK(RC_GV_BLUE_EGG_WATER_PYRAMID_TOP_2,               true),
            CHECK(RC_GV_BLUE_EGG_WATER_PYRAMID_TOP_3,               true),
            CHECK(RC_GV_BLUE_EGG_WATER_PYRAMID_TOP_4,               true),
            //
            CHECK(RC_GV_EXTRA_LIFE_BEHIND_JINXY, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            //
            CHECK(RC_GV_EXTRA_LIFE_ON_TOP_OF_WATER_PYRAMID,         true),
            //
            CHECK(RC_GV_EMPTY_HONEYCOMB_CACTUS, 		            CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER) && CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_9_FLIGHT)),
            //
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_BEHIND_WATER_PYRAMID_1, 	CAN_ATTACK),
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_BEHIND_WATER_PYRAMID_2, 	CAN_ATTACK),
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_BEHIND_WATER_PYRAMID_3, 	CAN_ATTACK),
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_NEAR_PUZZLE_PYRAMID_1, 	CAN_ATTACK),
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_NEAR_PUZZLE_PYRAMID_2, 	CAN_ATTACK),
            CHECK(RC_GV_HONEYCOMB_BEEHIVE_NEAR_PUZZLE_PYRAMID_3, 	CAN_ATTACK),
            //
            CHECK(RC_GV_JIGGY_ANCIENT_ONES, 			            CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_9_FLIGHT)),
            //
            CHECK(RC_GV_JIGGY_GOBI_1, 					            CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            //
            CHECK(RC_GV_JIGGY_GRABBA, 					            CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            //
            CHECK(RC_GV_JINJO_GREEN, 					            true),
            //
            CHECK(RC_GV_MOLEHILL_TURBO_TALON, 			            true),
            //
            CHECK(RC_GV_MUMBO_TOKEN_FRONT_OF_STAR_DOOR,             true),
            CHECK(RC_GV_MUMBO_TOKEN_SAND_RIGHT_OF_JINXY,            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_MUMBO_TOKEN_TOP_OF_JINXYS_NOSE,             CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP)),
            CHECK(RC_GV_MUMBO_TOKEN_TOP_OF_WATER_PYRAMID,           CAN_USE_ABILITY(ABILITY_6_EGGS)),
            //
            CHECK(RC_GV_NOTE_DESERT_DOOR_ALCOVE_1, 		            CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_9_FLIGHT)),
            CHECK(RC_GV_NOTE_DESERT_DOOR_ALCOVE_2, 		            CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_9_FLIGHT)),
            CHECK(RC_GV_NOTE_DESERT_DOOR_ALCOVE_3, 		            CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_9_FLIGHT)),
            CHECK(RC_GV_NOTE_DESERT_DOOR_ALCOVE_4, 		            CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_9_FLIGHT)),
            CHECK(RC_GV_NOTE_DESERT_DOOR_ALCOVE_5, 		            CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_9_FLIGHT)),
            //
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_SIDE_1,             true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_SIDE_2,             true),
            //
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_STAIRS_1,           true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_STAIRS_2,           true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_STAIRS_3,           true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_STAIRS_4,           true),
            //
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_TOP_1, 	            true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_TOP_2, 	            true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_TOP_3, 	            true),
            CHECK(RC_GV_NOTE_MATCH_GAME_PYRAMID_TOP_4, 	            true),
            //
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_STAIRS_1, 	            true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_STAIRS_2, 	            true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_STAIRS_3, 	            true),
            CHECK(RC_GV_NOTE_MAZE_PYRAMID_STAIRS_4, 	            true),
            //
            CHECK(RC_GV_NOTE_MOAT_EDGE_1, 				            true),
            CHECK(RC_GV_NOTE_MOAT_EDGE_2, 				            true),
            CHECK(RC_GV_NOTE_MOAT_EDGE_3, 				            true),
            CHECK(RC_GV_NOTE_MOAT_EDGE_4, 				            true),
            CHECK(RC_GV_NOTE_MOAT_EDGE_5, 				            true),
            CHECK(RC_GV_NOTE_MOAT_EDGE_6, 				            true),
            CHECK(RC_GV_NOTE_MOAT_EDGE_7, 				            true),
            CHECK(RC_GV_NOTE_MOAT_EDGE_8, 				            true),
            CHECK(RC_GV_NOTE_MOAT_EDGE_9, 				            true),
            //
            CHECK(RC_GV_NOTE_NEAR_GRABBA_1, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_2, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_3, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_4, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_5, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_6, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_7, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_8, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_9, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_10, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_NEAR_GRABBA_11, 			            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            //
            CHECK(RC_GV_NOTE_NEAR_TURBO_TRAINERS_1, 	            true),
            CHECK(RC_GV_NOTE_NEAR_TURBO_TRAINERS_2, 	            true),
            //
            CHECK(RC_GV_NOTE_SAND_NEAR_SPHYNX_1, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_SAND_NEAR_SPHYNX_2, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_SAND_NEAR_SPHYNX_3, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_SAND_NEAR_SPHYNX_4, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_SAND_NEAR_SPHYNX_5, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_SAND_NEAR_SPHYNX_6, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_SAND_NEAR_SPHYNX_7, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            CHECK(RC_GV_NOTE_SAND_NEAR_SPHYNX_8, 		            CAN_USE_ABILITY(ABILITY_E_WADING_BOOTS)),
            //
            CHECK(RC_GV_NOTE_SPHYNX_FOOT_LEFT_1, 		            true),
            CHECK(RC_GV_NOTE_SPHYNX_FOOT_LEFT_2, 		            true),
            CHECK(RC_GV_NOTE_SPHYNX_FOOT_LEFT_3, 		            true),
            //
            CHECK(RC_GV_NOTE_SPHYNX_FOOT_RIGHT_1, 		            true),
            CHECK(RC_GV_NOTE_SPHYNX_FOOT_RIGHT_2, 		            true),
            CHECK(RC_GV_NOTE_SPHYNX_FOOT_RIGHT_3, 		            true),
            //
            CHECK(RC_GV_NOTE_WATER_PYRAMID_TOP_1, 		            true),
            CHECK(RC_GV_NOTE_WATER_PYRAMID_TOP_2, 		            true),
            CHECK(RC_GV_NOTE_WATER_PYRAMID_TOP_3, 		            true),
            CHECK(RC_GV_NOTE_WATER_PYRAMID_TOP_4, 		            true),
        },
        .connections = {
            CONNECTION(RR_GOBIS_VALLEY_ENTRANCE,                    true),
            CONNECTION(RR_GOBIS_VALLEY_INTERIOR_MATCH_GAME_PYRAMID, CAN_USE_ABILITY(ABILITY_2_BEAK_BUSTER)),
            CONNECTION(RR_GOBIS_VALLEY_INTERIOR_RUBEES_PYRAMID,     CAN_USE_ABILITY(ABILITY_9_FLIGHT) && CAN_USE_ABILITY(ABILITY_1_BEAK_BOMB)),
            CONNECTION(RR_GOBIS_VALLEY_INTERIOR_SPHYNX,             CAN_USE_ABILITY(ABILITY_8_FLAP_FLIP) && CAN_USE_ABILITY(ABILITY_6_EGGS)),
            CONNECTION(RR_GOBIS_VALLEY_INTERIOR_WATER_PYRAMID,      CAN_USE_ABILITY(ABILITY_11_TURBO_TALON)),
            CONNECTION(RR_GOBIS_VALLEY_SECRET_CHAMBER,              true),
            CONNECTION(RR_GOBIS_VALLEY_INTERIOR_MAZE_PYRAMID,       CAN_USE_ABILITY(ABILITY_6_EGGS)),
        },
    };

});
// clang-format on
