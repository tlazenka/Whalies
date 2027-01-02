/*
 * What Ada has to know to come with Whaley: ADA_GAME in lovelace/frontend/raylib/main.c.
 */
#ifndef WHALEY_ADA_H
#define WHALEY_ADA_H

#include "clooney_play.h"
#include "cullen.h"
#include "whaley_log.h"
#include "whaley_moments.h"
#include "whaley_pictures.h"
#include "whaley_play.h"
#include "whaley_script.h"
#include "whaley_tables.h"
#include "whaley_world.h"

#define ada_game_program "whaley-ada"
#define ada_game_path whaley_log_path
#define ada_game_open whaley_log_open
#define ada_game_pictures whaley_pictures, WHALEY_PICTURES
#define ada_game_map whaley_tiles, WHALEY_TILES
#define ada_game_moments &whaley_moments
#define ada_game_world &whaley_world_scene
#define ada_game_scripts &whaley_scripting
#define ada_game_tables whaley_tables
#define ada_game_colleague &countee_cullen
#define ada_game_player &whaley_playable
#define ada_game_beside &clooney_playable

#endif
