/*
===========================================================================
Copyright (C) 2026, VisionJK contributors

This file is part of the VisionJK source code.

VisionJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

// cg_toys.h -- what the toys of issue #9 share inside cgame/toys: cg_toys.c (the snowball, the way to the others,
// the pictures) and the files of the other toys.

#pragma once

#include "game/toys/bg_toys.h"

#define TOY_PICTURE_NAME	64		// a line of gfx/vision/sprays.txt

// cg_toys.c
qboolean	CG_ToyCanUse( void );
int			CG_ToyPictures( void );
const char	*CG_ToyPictureName( int picture );
int			CG_ToyPicture( const char *name );
void		CG_ToySend( const toyThrow_t *toy );
void		CG_ToyLight( const vec3_t point, vec3_t out );

// cg_board.c
void		CG_BoardInit( void );
void		CG_BoardScene( void );
void		CG_BoardHeard( int client, const vec3_t velocity );
qboolean	CG_BoardFetch( int picture, byte *pixels );

// cg_emote.c
void		CG_EmoteInit( void );
void		CG_EmoteScene( void );
void		CG_EmoteDraw( void );
void		CG_EmoteHeard( int client, int kind, const vec3_t origin, const vec3_t velocity );

// cg_pong.c
void		CG_PongInit( void );
void		CG_PongScene( void );
void		CG_PongHeard( int client, int kind, const vec3_t origin, const vec3_t velocity );

// cg_flashlight.c (issue #21)
void		CG_FlashlightInit( void );
void		CG_FlashlightScene( void );
void		CG_FlashlightHeard( int client, const vec3_t velocity );

// cg_fireworks.c (issue #21): rockets, the confetti cannon, balloons, sparklers
void		CG_FireworksInit( void );
void		CG_FireworksScene( void );
void		CG_FireworksHeard( int client, int kind, const vec3_t origin, const vec3_t velocity );

// cg_music.c (issue #21): instruments played with the keys of the weapons
void		CG_MusicInit( void );
void		CG_MusicScene( void );
void		CG_MusicHeard( int client, const vec3_t velocity );
// cg_campfire.c (issue #21): campfire, lanterns and candles, a string of lights, sky lanterns, glow sticks
void		CG_CampfireInit( void );
void		CG_CampfireScene( void );
void		CG_CampfireHeard( int client, int kind, const vec3_t origin, const vec3_t velocity );
// cg_rccar.c
void		CG_RcInit( void );
void		CG_RcScene( void );
void		CG_RcHeard( int client, int kind, const vec3_t origin, const vec3_t velocity );

// cg_spray.c
void		CG_SprayInit( void );
void		CG_SprayFrame( void );
void		CG_SprayScene( void );
void		CG_SprayHeard( int client, int kind, const vec3_t origin, const vec3_t velocity );

// cg_water.c
void		CG_WaterInit( void );
void		CG_WaterFrame( void );
void		CG_WaterScene( void );
void		CG_WaterHeard( int client, const vec3_t origin, const vec3_t velocity );
