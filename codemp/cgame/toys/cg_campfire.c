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

// cg_campfire.c -- the lights of the evening, toys of issue #21:
//
//   v_campfire		a campfire on the floor in front (again: it is put out): logs in a ring of stones, the fire of
//					the level's effects, a flickering light with shadows, embers that rise and drift, its crackle
//   v_lantern		a camping lantern on the floor in front, v_candle a candle; TOY_LANTERNS of them at once, the
//					oldest goes; "v_lantern clear" takes them all away
//   v_lights		a string of lights: the first time where the player looks is one end, the second time the other,
//					a third time takes it down; coloured bulbs that twinkle along a sagging wire
//   v_skylantern	a sky lantern from the hand: it rises slowly, glowing, and drifts with a wind of its own
//   v_glowstick	a glow stick is cracked and thrown; it bounces, rolls and glows in its colour for a while
//
// What stands (fire, lanterns, string) is told to the others again every PLACED_REPEAT_MSEC, so who comes later sees
// it too; one not heard of for PLACED_LOST_MSEC is gone. What flies (sky lanterns, glow sticks) is told once and every
// cgame lets it fly the same way.

#include "cgame/cg_local.h"
#include "cgame/toys/cg_toys.h"

#define PLACED_REPEAT_MSEC	4000
#define PLACED_LOST_MSEC	13000
#define PLACE_REACH			120.0f		// how far in front something is put down
#define FIRE_EFFECT_MSEC	140			// the fire effect of the level is short: it is played again so often
#define FIRE_RADIUS			360.0f
#define LIGHTS_STEP			20.0f		// units between the bulbs of a string
#define LIGHTS_MOST			80			// bulbs of a string at most
#define SKY_LANTERNS		12
#define SKY_LIFE_MSEC		80000
#define GLOWSTICKS			24
#define GLOW_LIFE_MSEC		90000
#define CAMPFIRE_EVERY_MSEC	600			// the own commands at most this often

static const float glowColors[TOY_GLOWSTICK_COLORS][3] = {
	{ 0.35f, 1.0f, 0.3f }, { 1.0f, 0.3f, 0.7f }, { 0.3f, 0.6f, 1.0f },
	{ 1.0f, 0.95f, 0.3f }, { 1.0f, 0.55f, 0.15f }, { 0.75f, 0.35f, 1.0f },
};
// the bulbs of a string of lights, in turn
static const float bulbColors[5][3] = {
	{ 1.0f, 0.25f, 0.2f }, { 1.0f, 0.75f, 0.2f }, { 0.3f, 1.0f, 0.35f }, { 0.3f, 0.55f, 1.0f }, { 1.0f, 0.4f, 0.9f },
};

typedef struct {
	qboolean	on;
	int			heard;				// when the others said it is there (the own: when it was told last)
	int			kind;				// a lantern: 0, a candle: 1
	vec3_t		origin, end;		// a string of lights: from origin to end
	int			lit;				// cg.time it was put there
} placed_t;

typedef struct {
	int			start;				// 0: none
	int			seed;
	vec3_t		from, origin;
	float		height;				// how far it rose, for the ceiling
	qboolean	stopped;
} skyLantern_t;

typedef struct {
	int			start;				// 0: none
	int			color;
	vec3_t		origin, velocity;
	float		spin, yaw;
	qboolean	resting;
} glowstick_t;

static struct {
	qboolean		registered;
	qboolean		shadowLight;		// the renderer has lights with shadows
	placed_t		fires[MAX_CLIENTS];
	placed_t		lanterns[MAX_CLIENTS][TOY_LANTERNS];
	placed_t		strings[MAX_CLIENTS];
	int				nextLantern;		// the own place a new lantern takes
	qboolean		lightsStarted;		// the own first end is set
	vec3_t			lightsStart;
	skyLantern_t	sky[SKY_LANTERNS];
	glowstick_t		sticks[GLOWSTICKS];
	int				nextSky, nextStick;
	int				lastOwn;
	int				fireEffectTime;
	float			emberOwed[MAX_CLIENTS];
	int				fireEffect;
	qhandle_t		fireModel, lanternModel, candleModel, skyModel, stickModel, glow, flame;
	sfxHandle_t		fireLoop, snap, match, place, rise;
} camp;

static void Camp_Register( void ) {
	char value[8];

	if ( camp.registered ) {
		return;
	}
	camp.registered = qtrue;
	trap->Cvar_VariableStringBuffer( "v_cgameShadowLight", value, sizeof( value ) );
	camp.shadowLight = (qboolean)( atoi( value ) && trap->ext.R_AddShadowLight );
	camp.fireEffect = trap->FX_RegisterEffect( "env/small_fire" );
	camp.fireModel = trap->R_RegisterModel( "models/vision/toys/campfire/campfire.md3" );
	camp.lanternModel = trap->R_RegisterModel( "models/vision/toys/lantern/lantern.md3" );
	camp.candleModel = trap->R_RegisterModel( "models/vision/toys/candle/candle.md3" );
	camp.skyModel = trap->R_RegisterModel( "models/vision/toys/skylantern/skylantern.md3" );
	camp.stickModel = trap->R_RegisterModel( "models/vision/toys/glowstick/glowstick.md3" );
	camp.glow = trap->R_RegisterShader( "gfx/effects/whiteGlow" );
	camp.flame = trap->R_RegisterShader( "gfx/vision/toys/flame" );
	camp.fireLoop = trap->S_RegisterSound( "sound/vision/toys/campfire_loop.wav" );
	camp.snap = trap->S_RegisterSound( "sound/vision/toys/glowstick_snap.wav" );
	camp.match = trap->S_RegisterSound( "sound/vision/toys/match_strike.wav" );
	camp.place = trap->S_RegisterSound( "sound/vision/toys/lantern_place.wav" );
	camp.rise = trap->S_RegisterSound( "sound/vision/toys/skylantern_rise.wav" );
}

void CG_CampfireInit( void ) {
	memset( &camp, 0, sizeof( camp ) );
}

static void Camp_Send( int kind, const vec3_t origin, int x, int y, int z ) {
	toyThrow_t	toy;
	int			i;

	toy.kind = kind;
	for ( i = 0; i < 3; i++ ) {
		toy.origin[i] = (int)origin[i];
	}
	toy.velocity[0] = x;
	toy.velocity[1] = y;
	toy.velocity[2] = z;
	CG_ToySend( &toy );
}

static qboolean Camp_OwnReady( void ) {
	if ( !CG_ToyCanUse() ) {
		return qfalse;
	}
	Camp_Register();
	if ( camp.lastOwn && cg.time - camp.lastOwn < CAMPFIRE_EVERY_MSEC && cg.time >= camp.lastOwn ) {
		return qfalse;
	}
	camp.lastOwn = cg.time ? cg.time : 1;
	return qtrue;
}

// where the own player looks, at most reach away
static void Camp_Aim( float reach, trace_t *tr ) {
	vec3_t eyes, forward, end;

	VectorCopy( cg.predictedPlayerState.origin, eyes );
	eyes[2] += cg.predictedPlayerState.viewheight;
	AngleVectors( cg.predictedPlayerState.viewangles, forward, NULL, NULL );
	VectorMA( eyes, reach, forward, end );
	CG_Trace( tr, eyes, NULL, NULL, end, cg.clientNum, MASK_SOLID );
}

// a place on the floor in front of the own player: where he looks if that is a floor near enough, else on the floor a
// step in front of him. qfalse: there is none (over an abyss).
static qboolean Camp_Floor( vec3_t out ) {
	trace_t	tr;
	vec3_t	forward, above, below;

	Camp_Aim( PLACE_REACH, &tr );
	if ( tr.fraction < 1.0f && tr.plane.normal[2] > 0.7f ) {
		VectorCopy( tr.endpos, out );
		return qtrue;
	}
	VectorSet( forward, cosf( DEG2RAD( cg.predictedPlayerState.viewangles[YAW] ) ), sinf( DEG2RAD( cg.predictedPlayerState.viewangles[YAW] ) ), 0.0f );
	VectorMA( cg.predictedPlayerState.origin, 48.0f, forward, above );
	CG_Trace( &tr, cg.predictedPlayerState.origin, NULL, NULL, above, cg.clientNum, MASK_SOLID );
	VectorCopy( tr.endpos, above );
	VectorCopy( above, below );
	below[2] -= 128.0f;
	CG_Trace( &tr, above, NULL, NULL, below, cg.clientNum, MASK_SOLID );
	if ( tr.fraction >= 1.0f || tr.plane.normal[2] < 0.7f ) {
		return qfalse;
	}
	VectorCopy( tr.endpos, out );
	return qtrue;
}

// the yaw a thing that stands there is turned by, the same for everybody
static float Camp_Yaw( const vec3_t origin ) {
	const int h = (int)origin[0] * 73 + (int)origin[1] * 151 + (int)origin[2] * 37;

	return (float)( ( h % 360 + 360 ) % 360 );
}

/*
=================
Commands
=================
*/

// v_campfire: lit on the floor in front, or put out
void CG_Campfire_f( void ) {
	placed_t	*fire = &camp.fires[cg.clientNum];
	vec3_t		at;

	if ( !Camp_OwnReady() ) {
		return;
	}
	if ( fire->on ) {
		fire->on = qfalse;
		Camp_Send( TOY_CAMPFIRE, fire->origin, 0, 0, 0 );
		return;
	}
	if ( !Camp_Floor( at ) ) {
		Com_Printf( "There is no floor in front for a campfire.\n" );
		return;
	}
	fire->on = qtrue;
	fire->lit = fire->heard = cg.time ? cg.time : 1;
	VectorCopy( at, fire->origin );
	trap->S_StartSound( at, ENTITYNUM_WORLD, CHAN_AUTO, camp.match );
	Camp_Send( TOY_CAMPFIRE, at, 1, 0, 0 );
}

static void Camp_PlaceLantern( int kind ) {
	placed_t	*own = camp.lanterns[cg.clientNum];
	vec3_t		at;
	int			slot;

	if ( !Camp_OwnReady() ) {
		return;
	}
	if ( !Q_stricmp( CG_Argv( 1 ), "clear" ) ) {
		for ( slot = 0; slot < TOY_LANTERNS; slot++ ) {
			if ( own[slot].on ) {
				own[slot].on = qfalse;
				Camp_Send( TOY_LANTERN, own[slot].origin, own[slot].kind, slot, 0 );
			}
		}
		return;
	}
	if ( !Camp_Floor( at ) ) {
		Com_Printf( "There is no floor in front to put it on.\n" );
		return;
	}
	slot = camp.nextLantern;
	camp.nextLantern = ( camp.nextLantern + 1 ) % TOY_LANTERNS;
	own[slot].on = qtrue;
	own[slot].kind = kind;
	own[slot].lit = own[slot].heard = cg.time ? cg.time : 1;
	VectorCopy( at, own[slot].origin );
	trap->S_StartSound( at, ENTITYNUM_WORLD, CHAN_AUTO, kind ? camp.match : camp.place );
	Camp_Send( TOY_LANTERN, at, kind, slot, 1 );
}

void CG_Lantern_f( void ) {
	Camp_PlaceLantern( 0 );
}

void CG_Candle_f( void ) {
	Camp_PlaceLantern( 1 );
}

// v_lights: one end, the other end, taken down
void CG_Lights_f( void ) {
	placed_t	*string = &camp.strings[cg.clientNum];
	trace_t		tr;
	vec3_t		span;

	if ( !Camp_OwnReady() ) {
		return;
	}
	if ( string->on ) {
		string->on = qfalse;
		Camp_Send( TOY_LIGHTS, string->origin, 0, 0, 0 );
		return;
	}
	Camp_Aim( 1024.0f, &tr );
	if ( tr.fraction >= 1.0f ) {
		Com_Printf( "Look at a wall, a post or the floor where an end of the string goes.\n" );
		return;
	}
	if ( !camp.lightsStarted ) {
		camp.lightsStarted = qtrue;
		VectorMA( tr.endpos, 2.0f, tr.plane.normal, camp.lightsStart );
		Com_Printf( "One end is set: look where the other end goes and use v_lights again.\n" );
		return;
	}
	camp.lightsStarted = qfalse;
	VectorMA( tr.endpos, 2.0f, tr.plane.normal, string->end );
	VectorSubtract( string->end, camp.lightsStart, span );
	if ( VectorLength( span ) > TOY_MAX_SPEED - 8 || VectorLength( span ) < 32.0f ) {
		Com_Printf( "The ends are too far apart or too near (32 to 1590 units).\n" );
		return;
	}
	// (the others take a string only with its first end near the player: from where he stands now if that is far)
	{
		vec3_t eyes;

		VectorCopy( cg.predictedPlayerState.origin, eyes );
		eyes[2] += cg.predictedPlayerState.viewheight;
		if ( Distance( eyes, camp.lightsStart ) > 150.0f && Distance( eyes, string->end ) <= 150.0f ) {
			vec3_t swap;

			VectorCopy( string->end, swap );
			VectorCopy( camp.lightsStart, string->end );
			VectorCopy( swap, camp.lightsStart );
		}
	}
	VectorCopy( camp.lightsStart, string->origin );
	string->on = qtrue;
	string->lit = string->heard = cg.time ? cg.time : 1;
	trap->S_StartSound( string->origin, ENTITYNUM_WORLD, CHAN_AUTO, camp.place );
	VectorSubtract( string->end, string->origin, span );
	Camp_Send( TOY_LIGHTS, string->origin, (int)span[0], (int)span[1], (int)span[2] );
}

static void Camp_LetGo( const vec3_t from, int seed ) {
	skyLantern_t *s = &camp.sky[camp.nextSky];

	camp.nextSky = ( camp.nextSky + 1 ) % SKY_LANTERNS;
	memset( s, 0, sizeof( *s ) );
	s->start = cg.time ? cg.time : 1;
	s->seed = seed;
	VectorCopy( from, s->from );
	VectorCopy( from, s->origin );
	trap->S_StartSound( (float *)from, ENTITYNUM_WORLD, CHAN_AUTO, camp.rise );
}

// v_skylantern: let go a little above the hands
void CG_Skylantern_f( void ) {
	vec3_t	from, forward;
	trace_t	tr;
	int		seed;

	if ( !Camp_OwnReady() ) {
		return;
	}
	VectorSet( forward, cosf( DEG2RAD( cg.predictedPlayerState.viewangles[YAW] ) ), sinf( DEG2RAD( cg.predictedPlayerState.viewangles[YAW] ) ), 0.0f );
	VectorCopy( cg.predictedPlayerState.origin, from );
	from[2] += cg.predictedPlayerState.viewheight - 4.0f;
	VectorMA( from, 22.0f, forward, forward );
	CG_Trace( &tr, from, NULL, NULL, forward, cg.clientNum, MASK_SOLID );
	VectorCopy( tr.endpos, from );
	seed = Q_irand( 0, 999 );
	Camp_LetGo( from, seed );
	Camp_Send( TOY_SKYLANTERN, from, seed, 0, 0 );
}

static void Camp_Throw( const vec3_t from, const vec3_t velocity ) {
	glowstick_t	*g = &camp.sticks[camp.nextStick];
	int			v[3];

	camp.nextStick = ( camp.nextStick + 1 ) % GLOWSTICKS;
	memset( g, 0, sizeof( *g ) );
	g->start = cg.time ? cg.time : 1;
	v[0] = (int)velocity[0];
	v[1] = (int)velocity[1];
	v[2] = (int)velocity[2];
	g->color = BG_GlowstickColor( v );
	VectorCopy( from, g->origin );
	VectorSet( g->velocity, (float)v[0], (float)v[1], (float)v[2] );
	g->spin = 400.0f + ( v[0] & 255 );
	g->yaw = (float)( ( v[1] * 7 ) % 360 );
	trap->S_StartSound( (float *)from, ENTITYNUM_WORLD, CHAN_AUTO, camp.snap );
}

// v_glowstick: cracked and thrown where the player looks
void CG_Glowstick_f( void ) {
	vec3_t	from, dir, velocity, right;
	trace_t	tr;

	if ( !Camp_OwnReady() ) {
		return;
	}
	VectorCopy( cg.predictedPlayerState.origin, from );
	from[2] += cg.predictedPlayerState.viewheight - 6.0f;
	AngleVectors( cg.predictedPlayerState.viewangles, dir, right, NULL );
	VectorMA( from, 10.0f, dir, velocity );
	VectorMA( velocity, -6.0f, right, velocity );
	CG_Trace( &tr, from, NULL, NULL, velocity, cg.clientNum, MASK_SOLID );
	VectorCopy( tr.endpos, from );
	dir[2] += 0.25f;
	VectorNormalize( dir );
	VectorScale( dir, 560.0f, velocity );
	VectorAdd( velocity, cg.predictedPlayerState.velocity, velocity );
	if ( VectorLength( velocity ) > TOY_MAX_SPEED - 10 ) {
		VectorNormalize( velocity );
		VectorScale( velocity, TOY_MAX_SPEED - 10, velocity );
	}
	Camp_Throw( from, velocity );
	Camp_Send( TOY_GLOWSTICK, from, (int)velocity[0], (int)velocity[1], (int)velocity[2] );
}

void CG_CampfireHeard( int client, int kind, const vec3_t origin, const vec3_t velocity ) {
	placed_t *p;

	Camp_Register();
	switch ( kind ) {
	case TOY_CAMPFIRE:
		p = &camp.fires[client];
		if ( velocity[0] > 0.5f && !p->on ) {
			p->lit = cg.time ? cg.time : 1;
			trap->S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, camp.match );
		}
		p->on = (qboolean)( velocity[0] > 0.5f );
		VectorCopy( origin, p->origin );
		p->heard = cg.time ? cg.time : 1;
		break;
	case TOY_LANTERN:
		p = &camp.lanterns[client][(int)velocity[1]];
		if ( velocity[2] > 0.5f && ( !p->on || Distance( p->origin, origin ) > 1.0f ) ) {
			p->lit = cg.time ? cg.time : 1;
			trap->S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, velocity[0] > 0.5f ? camp.match : camp.place );
		}
		p->on = (qboolean)( velocity[2] > 0.5f );
		p->kind = (int)velocity[0];
		VectorCopy( origin, p->origin );
		p->heard = cg.time ? cg.time : 1;
		break;
	case TOY_LIGHTS:
		p = &camp.strings[client];
		p->on = (qboolean)( VectorLengthSquared( velocity ) > 1.0f );
		if ( p->on && !p->lit ) {
			p->lit = cg.time ? cg.time : 1;
		}
		VectorCopy( origin, p->origin );
		VectorAdd( origin, velocity, p->end );
		p->heard = cg.time ? cg.time : 1;
		break;
	case TOY_SKYLANTERN:
		Camp_LetGo( origin, (int)velocity[0] );
		break;
	case TOY_GLOWSTICK:
		Camp_Throw( origin, velocity );
		break;
	default:
		break;
	}
}

/*
=================
What is drawn
=================
*/

// a flicker of a flame, 0.75 to 1.15, its own for each number
static float Camp_Flicker( int salt, float speed ) {
	const float t = cg.time * 0.001f * speed + salt * 1.7f;

	return 0.95f + 0.1f * sinf( t * 7.3f ) + 0.06f * sinf( t * 13.1f + 1.3f ) + 0.04f * sinf( t * 23.7f + 0.4f );
}

static void Camp_Model( qhandle_t model, const vec3_t origin, float yaw, float scale ) {
	refEntity_t	re;
	vec3_t		angles;

	memset( &re, 0, sizeof( re ) );
	re.reType = RT_MODEL;
	re.hModel = model;
	VectorCopy( origin, re.origin );
	VectorCopy( origin, re.lightingOrigin );
	re.lightingOrigin[2] += 8.0f;
	VectorSet( angles, 0.0f, yaw, 0.0f );
	AnglesToAxis( angles, re.axis );
	if ( scale != 1.0f ) {
		VectorScale( re.axis[0], scale, re.axis[0] );
		VectorScale( re.axis[1], scale, re.axis[1] );
		VectorScale( re.axis[2], scale, re.axis[2] );
		re.nonNormalizedAxes = qtrue;
	}
	re.renderfx = RF_LIGHTING_ORIGIN;
	trap->R_AddRefEntityToScene( &re );
}

static void Camp_Sprite( qhandle_t shader, const vec3_t origin, float radius, const float *color, float alpha ) {
	refEntity_t	re;
	int			c;

	memset( &re, 0, sizeof( re ) );
	re.reType = RT_SPRITE;
	re.customShader = shader;
	VectorCopy( origin, re.origin );
	re.radius = radius;
	for ( c = 0; c < 3; c++ ) {
		re.shaderRGBA[c] = (byte)Com_Clamp( 0.0f, 255.0f, 255.0f * color[c] * alpha );
	}
	re.shaderRGBA[3] = (byte)Com_Clamp( 0.0f, 255.0f, 255.0f * alpha );
	trap->R_AddRefEntityToScene( &re );
}

static void Camp_Light( const vec3_t at, float radius, float r, float g, float b, qboolean shadows ) {
	if ( shadows && camp.shadowLight ) {
		trap->ext.R_AddShadowLight( at, radius, r, g, b, 0, NULL );
	} else {
		trap->R_AddLightToScene( at, radius, r, g, b );
	}
}

static void Camp_Fire( int client, placed_t *fire, qboolean playEffect ) {
	static const vec3_t	up = { 0.0f, 0.0f, 1.0f };
	static const vec3_t	zero = { 0.0f, 0.0f, 0.0f };
	vec3_t				at;
	const float			flicker = Camp_Flicker( client, 1.0f );
	const float			grow = Com_Clamp( 0.0f, 1.0f, ( cg.time - fire->lit ) / 2500.0f );

	Camp_Model( camp.fireModel, fire->origin, Camp_Yaw( fire->origin ), 1.0f );
	// (the fire of the level's effects is a small one: three of them over the logs, a fourth higher in the middle)
	if ( playEffect && camp.fireEffect ) {
		int k;

		for ( k = 0; k < 4; k++ ) {
			const float a = k * ( 2.0f * M_PI / 3.0f ) + client;

			VectorCopy( fire->origin, at );
			if ( k < 3 ) {
				at[0] += cosf( a ) * 5.0f;
				at[1] += sinf( a ) * 5.0f;
				at[2] += 4.0f;
			} else {
				at[2] += 10.0f;
			}
			trap->FX_PlayEffectID( camp.fireEffect, at, (float *)up, -1, -1, qfalse );
		}
	}
	// the light stands over the logs and sways a little with the flames
	VectorCopy( fire->origin, at );
	at[0] += sinf( cg.time * 0.0031f + client ) * 2.0f;
	at[1] += cosf( cg.time * 0.0027f + client ) * 2.0f;
	at[2] += 26.0f;
	Camp_Light( at, FIRE_RADIUS * ( 0.92f + 0.08f * flicker ) * ( 0.4f + 0.6f * grow ), 0.8f * flicker, 0.42f * flicker, 0.15f * flicker, qtrue );
	trap->S_AddLoopingSound( MAX_CLIENTS + client, at, zero, camp.fireLoop );
	// embers that rise from the logs, glow on, drift in the air and go out
	if ( CG_GpuSparksReady() ) {
		camp.emberOwed[client] += 14.0f * Com_Clamp( 0.0f, 0.1f, cg.frametime * 0.001f );
		if ( camp.emberOwed[client] >= 1.0f ) {
			sparkBurst_t b;

			memset( &b, 0, sizeof( b ) );
			VectorCopy( fire->origin, b.origin );
			b.origin[0] += flrand( -6.0f, 6.0f );
			b.origin[1] += flrand( -6.0f, 6.0f );
			b.origin[2] += 10.0f;
			VectorCopy( up, b.dir );
			b.count = (int)camp.emberOwed[client];
			b.speed = 70.0f;
			b.spread = 0.5f;
			b.life = 2.6f;
			b.size = 0.35f;
			b.gravity = -40.0f;
			b.drag = 0.8f;
			b.cooling = 1.0f;
			VectorSet( b.color, 3.0f, 1.3f, 0.35f );
			b.swirl = 22.0f;
			b.streak = 0.04f;
			CG_EmitSparks( &b );
			camp.emberOwed[client] -= (int)camp.emberOwed[client];
		}
	}
}

static void Camp_Lantern( int client, int slot, const placed_t *p ) {
	static const float	warm[3] = { 1.0f, 0.7f, 0.35f };
	static const float	core[3] = { 1.0f, 0.95f, 0.8f };
	const float			flicker = Camp_Flicker( client * TOY_LANTERNS + slot + 7, p->kind ? 1.4f : 0.6f );
	vec3_t				at;

	if ( p->kind == 0 ) {
		// a lantern: a steady warm light from its glass
		Camp_Model( camp.lanternModel, p->origin, Camp_Yaw( p->origin ), 1.0f );
		VectorCopy( p->origin, at );
		at[2] += 6.75f;		// (the middle of its glass, tools/toys/props.py LANTERN_LIGHT)
		Camp_Light( at, 230.0f * ( 0.97f + 0.03f * flicker ), 1.0f, 0.78f, 0.45f, qfalse );
		Camp_Sprite( camp.glow, at, 7.0f, warm, 0.35f );
		return;
	}
	// a candle: a small flame that sways, its glow, a little light
	Camp_Model( camp.candleModel, p->origin, Camp_Yaw( p->origin ), 1.0f );
	VectorCopy( p->origin, at );
	// (the flame stands on the wick, tools/toys/props.py CANDLE_WICK at 0.12 0 6.62, turned with the candle)
	{
		const float yaw = DEG2RAD( Camp_Yaw( p->origin ) );

		at[0] += cosf( yaw ) * 0.12f;
		at[1] += sinf( yaw ) * 0.12f;
	}
	at[2] += 6.62f + 1.1f * flicker;
	at[0] += sinf( cg.time * 0.004f + slot ) * 0.12f;
	Camp_Sprite( camp.flame, at, 1.3f * flicker, core, 1.0f );
	Camp_Sprite( camp.glow, at, 5.0f * flicker, warm, 0.45f );
	Camp_Light( at, 120.0f * flicker, 1.0f * flicker, 0.62f * flicker, 0.28f * flicker, qfalse );
}

// the wire of a string hangs as a chain does: t from 0 to 1 along it
static void Camp_StringPoint( const placed_t *p, float t, vec3_t out ) {
	const float sag = 6.0f + 0.07f * Distance( p->origin, p->end );

	VectorSubtract( p->end, p->origin, out );
	VectorMA( p->origin, t, out, out );
	out[2] -= sag * 4.0f * t * ( 1.0f - t );
}

static void Camp_String( int client, const placed_t *p ) {
	const float	length = Distance( p->origin, p->end );
	const int	bulbs = Com_Clampi( 2, LIGHTS_MOST, (int)( length / LIGHTS_STEP ) );
	vec3_t		prev, at;
	vec3_t		sum = { 0.0f, 0.0f, 0.0f };
	int			i, lights = 0;

	Camp_StringPoint( p, 0.0f, prev );
	for ( i = 1; i <= bulbs; i++ ) {
		const float	t = i / (float)bulbs;
		refEntity_t	re;

		Camp_StringPoint( p, t, at );
		memset( &re, 0, sizeof( re ) );
		re.reType = RT_LINE;
		re.customShader = cgs.media.whiteShader;
		VectorCopy( prev, re.origin );
		VectorCopy( at, re.oldorigin );
		re.radius = 0.18f;
		re.shaderRGBA[0] = re.shaderRGBA[1] = re.shaderRGBA[2] = 28;
		re.shaderRGBA[3] = 255;
		trap->R_AddRefEntityToScene( &re );
		VectorCopy( at, prev );
	}
	for ( i = 0; i < bulbs; i++ ) {
		const float	*c = bulbColors[i % 5];
		// each bulb breathes slowly on its own, and now and then a wave runs along the string
		const float	wave = 0.5f + 0.5f * sinf( cg.time * 0.0024f - i * 0.45f );
		const float	glow = 0.55f + 0.3f * sinf( cg.time * 0.0011f + i * 2.3f + client ) + 0.25f * wave;
		vec3_t		bulb;

		Camp_StringPoint( p, ( i + 0.5f ) / (float)bulbs, bulb );
		bulb[2] -= 1.6f;
		Camp_Sprite( camp.glow, bulb, 1.8f, c, 1.0f );
		Camp_Sprite( camp.glow, bulb, 0.9f, colorWhite, 0.6f * glow );
		Camp_Sprite( camp.glow, bulb, 7.0f, c, 0.5f * glow );
		VectorMA( sum, glow, c, sum );
		// a light for every eighth bulb, in the colours of the eight
		if ( ( i % 8 ) == 7 || i == bulbs - 1 ) {
			const float n = (float)( ( i % 8 ) + 1 );

			if ( lights < 6 ) {
				Camp_Light( bulb, 110.0f, sum[0] / n * 0.8f, sum[1] / n * 0.8f, sum[2] / n * 0.8f, qfalse );
				lights++;
			}
			VectorClear( sum );
		}
	}
}

// a sky lantern: it rises faster as it warms, drifts with a wind of its own (the same for everybody, from its seed),
// sways and turns slowly; under a ceiling it stays; it goes out high up at the end of its life
static qboolean Camp_SkyLantern( skyLantern_t *s ) {
	static const float	warm[3] = { 1.0f, 0.62f, 0.25f };
	const int			age = cg.time - s->start;
	const float			t = age * 0.001f;
	const float			windAngle = ( ( s->seed * 37 ) % 360 ) * ( M_PI / 180.0f );
	const float			wind = 10.0f + ( s->seed % 17 );
	const float			out = age > SKY_LIFE_MSEC - 8000 ? Com_Clamp( 0.0f, 1.0f, ( SKY_LIFE_MSEC - age ) / 8000.0f ) : 1.0f;
	vec3_t				want, at;
	float				rise, yaw;
	trace_t				tr;

	if ( age < 0 || age >= SKY_LIFE_MSEC ) {
		return qfalse;
	}
	// how far it rose: slowly at first while the air in it warms, then about 40 units a second
	rise = t < 3.0f ? 4.0f * t * t : 36.0f + ( t - 3.0f ) * 40.0f;
	VectorCopy( s->from, want );
	want[0] += cosf( windAngle ) * wind * t + sinf( t * 0.7f + s->seed ) * 6.0f;
	want[1] += sinf( windAngle ) * wind * t + cosf( t * 0.6f + s->seed ) * 6.0f;
	want[2] += rise;
	if ( !s->stopped ) {
		CG_Trace( &tr, s->origin, NULL, NULL, want, ENTITYNUM_NONE, MASK_SOLID );
		VectorCopy( tr.endpos, s->origin );
		if ( tr.fraction < 1.0f && tr.plane.normal[2] < -0.5f ) {
			s->stopped = qtrue;
		}
	}
	yaw = t * 9.0f + s->seed;
	Camp_Model( camp.skyModel, s->origin, yaw, 1.0f );
	// the flame in its opening and the light it gives, a little less as it gets far
	VectorCopy( s->origin, at );
	at[2] += 3.0f;
	Camp_Sprite( camp.flame, at, 2.0f * Camp_Flicker( s->seed, 1.2f ), warm, out );
	at[2] += 6.0f;
	Camp_Sprite( camp.glow, at, 16.0f, warm, 0.22f * out );
	Camp_Light( at, 170.0f * Camp_Flicker( s->seed, 0.8f ) * out, 1.0f * out, 0.62f * out, 0.28f * out, qfalse );
	return qtrue;
}

// a glow stick: it flies, bounces off what it hits a little, rolls out and lies; its light fades at the end
static qboolean Camp_Glowstick( glowstick_t *g ) {
	const float	dt = Com_Clamp( 0.0f, 0.05f, cg.frametime * 0.001f );
	const int	age = cg.time - g->start;
	const float	*c = glowColors[g->color];
	const float	fade = age > GLOW_LIFE_MSEC - 10000 ? Com_Clamp( 0.0f, 1.0f, ( GLOW_LIFE_MSEC - age ) / 10000.0f ) : 1.0f;
	refEntity_t	re;
	vec3_t		angles, next;
	trace_t		tr;
	int			k;
	static const vec3_t mins = { -1.0f, -1.0f, -0.5f }, maxs = { 1.0f, 1.0f, 0.5f };

	if ( age < 0 || age >= GLOW_LIFE_MSEC ) {
		return qfalse;
	}
	if ( !g->resting ) {
		g->velocity[2] -= 800.0f * dt;
		VectorMA( g->origin, dt, g->velocity, next );
		CG_Trace( &tr, g->origin, mins, maxs, next, ENTITYNUM_NONE, MASK_SOLID );
		VectorCopy( tr.endpos, g->origin );
		if ( tr.fraction < 1.0f ) {
			const float into = DotProduct( g->velocity, tr.plane.normal );

			// off the surface with a third of its speed into it, and slowed along it
			VectorMA( g->velocity, -1.35f * into, tr.plane.normal, g->velocity );
			VectorScale( g->velocity, 0.6f, g->velocity );
			g->spin *= 0.5f;
			if ( tr.plane.normal[2] > 0.7f && VectorLength( g->velocity ) < 40.0f ) {
				g->resting = qtrue;
				VectorClear( g->velocity );
			}
		}
		g->yaw += g->spin * dt;
	}
	memset( &re, 0, sizeof( re ) );
	re.reType = RT_MODEL;
	re.hModel = camp.stickModel;
	VectorCopy( g->origin, re.origin );
	VectorCopy( g->origin, re.lightingOrigin );
	VectorSet( angles, g->resting ? 0.0f : g->yaw * 1.3f, g->yaw, 0.0f );
	AnglesToAxis( angles, re.axis );
	re.renderfx = RF_LIGHTING_ORIGIN | RF_RGB_TINT;
	for ( k = 0; k < 3; k++ ) {
		re.shaderRGBA[k] = (byte)( 255.0f * Com_Clamp( 0.0f, 1.0f, c[k] * ( 0.35f + 0.65f * fade ) ) );
	}
	re.shaderRGBA[3] = 255;
	trap->R_AddRefEntityToScene( &re );
	Camp_Sprite( camp.glow, g->origin, 5.0f, c, 0.4f * fade );
	Camp_Light( g->origin, 105.0f * ( 0.5f + 0.5f * fade ), c[0] * fade, c[1] * fade, c[2] * fade, qfalse );
	return qtrue;
}

// While the scene is built: what stands and what flies, and the own things are told again now and then
void CG_CampfireScene( void ) {
	qboolean	playEffect;
	int			i, k;

	if ( !camp.registered || !cg.snap ) {
		return;
	}
	// the own things go out with the player (a new level, a spectator); else they are told again
	if ( !CG_ToyCanUse() ) {
		camp.fires[cg.clientNum].on = qfalse;
		camp.strings[cg.clientNum].on = qfalse;
		camp.lightsStarted = qfalse;
		for ( k = 0; k < TOY_LANTERNS; k++ ) {
			camp.lanterns[cg.clientNum][k].on = qfalse;
		}
	} else {
		placed_t *p = &camp.fires[cg.clientNum];

		if ( p->on && ( cg.time - p->heard >= PLACED_REPEAT_MSEC || cg.time < p->heard ) ) {
			p->heard = cg.time;
			Camp_Send( TOY_CAMPFIRE, p->origin, 1, 0, 0 );
		}
		for ( k = 0; k < TOY_LANTERNS; k++ ) {
			p = &camp.lanterns[cg.clientNum][k];
			if ( p->on && ( cg.time - p->heard >= PLACED_REPEAT_MSEC + k * 250 || cg.time < p->heard ) ) {
				p->heard = cg.time;
				Camp_Send( TOY_LANTERN, p->origin, p->kind, k, 1 );
			}
		}
		p = &camp.strings[cg.clientNum];
		if ( p->on && ( cg.time - p->heard >= PLACED_REPEAT_MSEC + 500 || cg.time < p->heard ) ) {
			vec3_t span;

			p->heard = cg.time;
			VectorSubtract( p->end, p->origin, span );
			Camp_Send( TOY_LIGHTS, p->origin, (int)span[0], (int)span[1], (int)span[2] );
		}
	}
	playEffect = (qboolean)( cg.time - camp.fireEffectTime >= FIRE_EFFECT_MSEC || cg.time < camp.fireEffectTime );
	if ( playEffect ) {
		camp.fireEffectTime = cg.time;
	}
	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		// (the others' things are gone when nobody told of them for a while, or when toys are switched off)
		const qboolean	lost = (qboolean)( i != cg.clientNum );
		placed_t		*p = &camp.fires[i];

		if ( p->on && lost && ( !v_toys.integer || cg.time - p->heard > PLACED_LOST_MSEC || cg.time < p->heard ) ) {
			p->on = qfalse;
		}
		if ( p->on ) {
			Camp_Fire( i, p, playEffect );
		}
		for ( k = 0; k < TOY_LANTERNS; k++ ) {
			p = &camp.lanterns[i][k];
			if ( p->on && lost && ( !v_toys.integer || cg.time - p->heard > PLACED_LOST_MSEC || cg.time < p->heard ) ) {
				p->on = qfalse;
			}
			if ( p->on ) {
				Camp_Lantern( i, k, p );
			}
		}
		p = &camp.strings[i];
		if ( p->on && lost && ( !v_toys.integer || cg.time - p->heard > PLACED_LOST_MSEC || cg.time < p->heard ) ) {
			p->on = qfalse;
		}
		if ( p->on ) {
			Camp_String( i, p );
		}
	}
	for ( i = 0; i < SKY_LANTERNS; i++ ) {
		if ( camp.sky[i].start && !Camp_SkyLantern( &camp.sky[i] ) ) {
			camp.sky[i].start = 0;
		}
	}
	for ( i = 0; i < GLOWSTICKS; i++ ) {
		if ( camp.sticks[i].start && !Camp_Glowstick( &camp.sticks[i] ) ) {
			camp.sticks[i].start = 0;
		}
	}
}
