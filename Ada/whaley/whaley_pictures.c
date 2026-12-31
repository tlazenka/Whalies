/*
 * The paintings and the tiles (see whaley_pictures.h), as the game has them in Assets
 */
#include "whaley_pictures.h"

#include "african_setting_png.h"
#include "coin_png.h"
#include "creation_png.h"
#include "lacemaker_png.h"
#include "meninas_png.h"
#include "omnibus_png.h"
#include "scapegoat_png.h"
#include "whaleland_flame01_png.h"
#include "whaleland_tileset2_png.h"
#include "whaleland_tileset3_png.h"
#include "whaleland_tileset_png.h"
#include "whaley_expressions_png.h"

const picture whaley_pictures[WHALEY_PICTURES] = {
	{ "Aspects of Negro Life: The Negro in an African Setting", african_setting_png, african_setting_png_size },
	{ "The Creation", creation_png, creation_png_size },
	{ "In the Omnibus", omnibus_png, omnibus_png_size },
	{ "Las Meninas", meninas_png, meninas_png_size },
	{ "The Scapegoat", scapegoat_png, scapegoat_png_size },
	{ "The Lacemaker", lacemaker_png, lacemaker_png_size }
};

/* The letters are those of the questions that write a level: # is wall, ^ a flame, $ a coin, + one that somebody took, * where the whale
 * has jumped, and X where it burnt. Three levels are built of sand, of grass and of something pink, and the other three of the same. */
#define SAND whaleland_tileset2_png, whaleland_tileset2_png_size, { 2, 2, 32, 32 }, 1
#define GRASS whaleland_tileset_png, whaleland_tileset_png_size, { 2, 2, 32, 32 }, 1
#define ROSE whaleland_tileset3_png, whaleland_tileset3_png_size, { 2, 2, 32, 32 }, 1
#define FACE(row) whaley_expressions_png, whaley_expressions_png_size, { 0, (row) * 32, 32, 32 }
const map_tile whaley_tiles[WHALEY_TILES] = {
	{ '#', 1, SAND }, { '#', 2, GRASS }, { '#', 3, ROSE }, { '#', 4, SAND }, { '#', 5, GRASS }, { '#', 6, ROSE },
	{ '^', 0, whaleland_flame01_png, whaleland_flame01_png_size, { 0, 0, 24, 24 }, 1 },
	{ '$', 0, coin_png, coin_png_size, { 1, 1, 32, 32 }, 1 },
	{ '+', 0, coin_png, coin_png_size, { 1, 1, 32, 32 }, 0.35f },
	{ '*', 0, FACE(4), 1 },
	{ 'X', 0, FACE(2), 1 }, { 'X', 0, whaleland_flame01_png, whaleland_flame01_png_size, { 0, 0, 24, 24 }, 0.7f }
};
