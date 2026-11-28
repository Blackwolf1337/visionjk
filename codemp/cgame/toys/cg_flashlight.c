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


// cg_flashlight.c -- the flashlight, a toy of issue #21. v_flashlight switches it on and off: a cone of light from the
// head of the player along where he looks, with the shadows of the players and the level (ext.R_AddSpotLight of
// rd-vulkan-vision), the body of who holds it casting none. The others hear of it as TOY_FLASHLIGHT, again every
// FLASH_REPEAT_MSEC while it is on, so a player who comes later sees it too; one not heard of for FLASH_LOST_MSEC is
// taken as off. Seen from the front its lamp glows.

#include "cgame/cg_local.h"
#include "cgame/toys/cg_toys.h"

#define FLASH_ANGLE			60.0f		// degrees the cone is wide, its spill (the hot spot is a third of it)
#define FLASH_RANGE			1100.0f
#define FLASH_REPEAT_MSEC	3000
#define FLASH_LOST_MSEC		8000

static struct {
	qboolean	checked, spot;			// the renderer draws cones of light
	qboolean	on[MAX_CLIENTS];
	int			heard[MAX_CLIENTS];		// when the others said it is on
	int			sent;					// when the own state went out last
	sfxHandle_t	click;
	qhandle_t	glow;
} flash;

static void Flash_Register( void ) {
	char value[8];

	if ( flash.checked ) {
		return;
	}
	flash.checked = qtrue;
	trap->Cvar_VariableStringBuffer( "v_cgameSpotLight", value, sizeof( value ) );
	flash.spot = (qboolean)( atoi( value ) && trap->ext.R_AddSpotLight );
	flash.click = trap->S_RegisterSound( "sound/vision/toys/flashlight_click.wav" );
	flash.glow = trap->R_RegisterShader( "gfx/effects/whiteGlow" );
}

void CG_FlashlightInit( void ) {
	memset( &flash, 0, sizeof( flash ) );
}

static void Flash_Send( qboolean on ) {
	toyThrow_t	toy;
	int			i;

	memset( &toy, 0, sizeof( toy ) );
	toy.kind = TOY_FLASHLIGHT;
	for ( i = 0; i < 3; i++ ) {
		toy.origin[i] = (int)cg.refdef.vieworg[i];
	}
	toy.velocity[0] = on ? 1 : 0;
	CG_ToySend( &toy );
	flash.sent = cg.time ? cg.time : 1;
}

// v_flashlight: on, off
void CG_Flashlight_f( void ) {
	const int me = cg.clientNum;

	Flash_Register();
	if ( !CG_ToyCanUse() ) {
		return;
	}
	if ( !flash.spot ) {
		Com_Printf( "The flashlight needs the renderer rd-vulkan-vision.\n" );
		return;
	}
	flash.on[me] = (qboolean)!flash.on[me];
	trap->S_StartLocalSound( flash.click, CHAN_LOCAL_SOUND );
	Flash_Send( flash.on[me] );
}

void CG_FlashlightHeard( int client, const vec3_t velocity ) {
	const qboolean on = (qboolean)( velocity[0] > 0.5f );

	Flash_Register();
	if ( on != flash.on[client] && cg_entities[client].currentValid ) {
		trap->S_StartSound( NULL, client, CHAN_AUTO, flash.click );
	}
	flash.on[client] = on;
	flash.heard[client] = cg.time ? cg.time : 1;
}

// where the lamp of a player is and the way it shines
static qboolean Flash_Lamp( int client, vec3_t origin, vec3_t dir ) {
	centity_t		*cent = &cg_entities[client];
	clientInfo_t	*ci = &cgs.clientinfo[client];
	vec3_t			right, up;

	if ( client == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		// (a little below and right of the eyes, in front of the face: with ray traced shadows the own body would
		// stand in its light)
		AngleVectors( cg.refdef.viewangles, dir, right, up );
		VectorMA( cg.refdef.vieworg, 12.0f, dir, origin );
		VectorMA( origin, 4.0f, right, origin );
		VectorMA( origin, -4.0f, up, origin );
		return qtrue;
	}
	// (the own player is no entity of the snapshot: never currentValid)
	if ( ( !cent->currentValid && client != cg.snap->ps.clientNum ) || !cent->ghoul2 || ( cent->currentState.eFlags & ( EF_DEAD | EF_NODRAW ) ) ) {
		return qfalse;
	}
	AngleVectors( client == cg.snap->ps.clientNum ? cg.predictedPlayerState.viewangles : cent->lerpAngles, dir, right, up );
	if ( ci->bolt_head > 0 ) {
		mdxaBone_t m;

		trap->G2API_GetBoltMatrix( cent->ghoul2, 0, ci->bolt_head, &m, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale );
		BG_GiveMeVectorFromMatrix( &m, ORIGIN, origin );
		VectorMA( origin, -4.0f, up, origin );
	} else {
		VectorCopy( cent->lerpOrigin, origin );
		origin[2] += DEFAULT_VIEWHEIGHT;
	}
	// (in front of the face, not in the head: with ray traced shadows the head stood in its light, every wall dark)
	VectorMA( origin, 14.0f, dir, origin );
	VectorMA( origin, 4.0f, right, origin );
	return qtrue;
}

// The flashlights that are on now as lamps, for the dust that floats in their light (level/cg_motes.c): a cone along
// normal. Returns how many.
int CG_FlashlightBeams( levelLamp_t *out, int max ) {
	int i, count = 0;

	if ( !flash.checked || !flash.spot || !cg.snap ) {
		return 0;
	}
	for ( i = 0; i < MAX_CLIENTS && count < max; i++ ) {
		vec3_t origin, dir;

		if ( !flash.on[i] || !Flash_Lamp( i, origin, dir ) ) {
			continue;
		}
		memset( &out[count], 0, sizeof( out[count] ) );
		VectorCopy( origin, out[count].origin );
		VectorCopy( dir, out[count].normal );
		VectorSet( out[count].color, 1.0f, 0.96f, 0.86f );
		out[count].strength = 1.0f;
		count++;
	}
	return count;
}

// While the scene is built: the lights of all flashlights that are on
void CG_FlashlightScene( void ) {
	int i;

	if ( !flash.checked || !flash.spot || !cg.snap ) {
		return;
	}
	// the own one is told again now and then; it goes out with the player
	if ( flash.on[cg.clientNum] ) {
		if ( !CG_ToyCanUse() ) {
			flash.on[cg.clientNum] = qfalse;
			Flash_Send( qfalse );
		} else if ( !flash.sent || cg.time - flash.sent >= FLASH_REPEAT_MSEC || cg.time < flash.sent ) {
			Flash_Send( qtrue );
		}
	}
	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		vec3_t origin, dir;

		if ( !flash.on[i] ) {
			continue;
		}
		if ( i != cg.clientNum && ( !v_toys.integer || cg.time - flash.heard[i] > FLASH_LOST_MSEC || cg.time < flash.heard[i] ) ) {
			flash.on[i] = qfalse;
			continue;
		}
		if ( !Flash_Lamp( i, origin, dir ) ) {
			continue;
		}
		trap->ext.R_AddSpotLight( origin, dir, FLASH_ANGLE, FLASH_RANGE, 1.0f, 0.96f, 0.86f, cg_entities[i].ghoul2 );
		// the lamp glows for those it shines at
		if ( i != cg.snap->ps.clientNum || cg.renderingThirdPerson ) {
			vec3_t		to;
			float		facing;
			refEntity_t	re;

			VectorSubtract( cg.refdef.vieworg, origin, to );
			VectorNormalize( to );
			facing = DotProduct( to, dir );
			if ( facing > 0.3f ) {
				memset( &re, 0, sizeof( re ) );
				re.reType = RT_SPRITE;
				re.customShader = flash.glow;
				VectorCopy( origin, re.origin );
				re.radius = 2.0f + 5.0f * facing * facing;
				re.shaderRGBA[0] = re.shaderRGBA[1] = re.shaderRGBA[2] = (byte)( 255.0f * Com_Clamp( 0.0f, 1.0f, ( facing - 0.3f ) / 0.7f ) );
				re.shaderRGBA[3] = 255;
				trap->R_AddRefEntityToScene( &re );
			}
		}
	}
}
