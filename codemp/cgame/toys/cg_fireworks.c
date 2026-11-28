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


// cg_fireworks.c -- fireworks, toys of issue #21:
//   v_firework [kind]  a rocket goes up from in front of the player, trailing sparks, and bursts high up (under a
//                      ceiling below it) into a peony, a chrysanthemum, a willow, a ring, a crackle or a palm, in one of
//                      eight colours, lighting the level round it. Without a kind it is one by chance.
//   v_confetti         the confetti cannon: a pop and a cloud of coloured paper that flutters down
//   v_balloon [colour] a balloon is let go; it rises and drifts on its string, stays under a ceiling and pops after a while
//   v_sparkler         a sparkler in the left hand, on and off; it burns down by itself
// The sparks are the renderer's (sparkBurst_t, GPU Sparks), the light the moving lights of the level, the sounds come
// from free recordings (tools/toys/cc0_sounds.py), the balloon from tools/toys/balloon.py. The others hear of each as
// a toy (bg_toys.h) and let it go off the same way; what is left to chance in a rocket goes with its number.

#include "cgame/cg_local.h"
#include "cgame/toys/cg_toys.h"
#include "cgame/level/cg_smoke.h"

#define FW_ROCKETS			16
#define FW_LEADERS			14			// stars of a burst that leave a glowing trail, worked out here
#define FW_FLASH_MSEC		220			// the flash at the heart of a burst
#define FW_SPEED			850.0f		// units a second a rocket rises at first
#define FW_HEIGHT			820.0f		// how high it goes at most
#define FW_UNDER_CEILING	96.0f		// it bursts this far under a ceiling
#define FW_LIGHT_MSEC		1400
#define FW_CRACKLE_MSEC		1700
#define FW_EVERY_MSEC		1100		// the own rockets, confetti and balloons at most this often
#define FW_BALLOONS			16
#define FW_FLAKES			900			// pieces of confetti at once, the oldest go
#define FW_FLAKES_A_SHOT	280
#define FW_FLAKE_LIE_MSEC	15000		// a flake on the floor lies there so long, and goes in the last two seconds
#define FW_BALLOON_RISE		75.0f
#define FW_STREAMERS		48			// streamers at once, the oldest go
#define FW_STREAMERS_A_SHOT	12
#define FW_STREAMER_POINTS	14			// a streamer is a ribbon through so many points
#define FW_STREAMER_STEP	5.0f		// units between them
#define SPARK_REPEAT_MSEC	3000
#define SPARK_LOST_MSEC		8000
#define SPARK_BURN_MSEC		40000		// a sparkler burns down
#define SPARK_RATE			170.0f		// sparks a second

typedef struct {
	qboolean	active;
	int			owner, kind, color, seed;
	int			start, flight;		// msec it rises
	int			burst;				// cg.time it burst, 0: not yet
	vec3_t		from, apex;
	float		owed;				// sparks of the trail owed
	qboolean	crackled;
	// the stars that trail glitter as they fly and fall (the others are the renderer's alone)
	int			numLeaders;
	vec3_t		leaderAt[FW_LEADERS], leaderVel[FW_LEADERS];
	float		leaderDrag, leaderGravity, leaderLife, leaderOwed[FW_LEADERS];
	vec3_t		trailColor;
} fwRocket_t;

typedef struct {
	int			start;				// 0: none
	qboolean	foil, lying;
	byte		color[3];
	vec3_t		origin, velocity, axis;
	float		angle, spin, sway, phase, w, h;
	int			traced;				// when it looked for the floor last
	vec3_t		light;				// of the place it is in
} fwFlake_t;

typedef struct {
	int			start;				// 0: none
	qboolean	lying;
	byte		color[3];
	vec3_t		head, velocity;
	vec3_t		points[FW_STREAMER_POINTS];	// from its head back
	float		phase, sway, twist;
	int			traced;
	vec3_t		light;
} fwStreamer_t;

typedef struct {
	qboolean	active;
	int			color, start, pop, time;
	vec3_t		origin, velocity;
	float		phase;
} fwBalloon_t;

static struct {
	qboolean	registered;
	fwRocket_t	rockets[FW_ROCKETS];
	fwBalloon_t	balloons[FW_BALLOONS];
	fwFlake_t	flakes[FW_FLAKES];
	int			nextFlake;
	fwStreamer_t	streamers[FW_STREAMERS];
	int			nextStreamer;
	qhandle_t	confettiShader;
	int			lastOwn;
	qboolean	sparkOn[MAX_CLIENTS];
	int			sparkHeard[MAX_CLIENTS], sparkStart, sparkSent;
	float		sparkOwed[MAX_CLIENTS];
	sfxHandle_t	launch[2], whistle, burst[6], crackle[2], pop, balloonPop, sparkLoop;
	qhandle_t	glow, balloonModel;
	qboolean	shadowLight;		// the renderer has lights with shadows for the bursts
} fw;

// the colours of the stars, hot for the bloom of HDR
static const vec3_t fwColors[TOY_FIREWORK_COLORS] = {
	{ 5.0f, 0.6f, 0.4f }, { 0.8f, 5.0f, 1.0f }, { 0.8f, 1.4f, 6.0f }, { 5.0f, 3.0f, 0.8f },
	{ 3.6f, 0.9f, 5.2f }, { 0.8f, 4.4f, 5.2f }, { 4.5f, 4.5f, 4.5f }, { 5.5f, 2.0f, 0.4f },
};
// and of paper and rubber
static const byte fwPaper[TOY_FIREWORK_COLORS][3] = {
	{ 225, 45, 50 }, { 60, 190, 80 }, { 55, 110, 230 }, { 245, 210, 50 },
	{ 200, 80, 210 }, { 60, 200, 215 }, { 240, 240, 240 }, { 245, 130, 40 },
};

static void Fw_Register( void ) {
	int i;

	if ( fw.registered ) {
		return;
	}
	fw.registered = qtrue;
	for ( i = 0; i < 2; i++ ) {
		fw.launch[i] = trap->S_RegisterSound( va( "sound/vision/toys/firework_launch%i.wav", i + 1 ) );
		fw.crackle[i] = trap->S_RegisterSound( va( "sound/vision/toys/firework_crackle%i.wav", i + 1 ) );
	}
	for ( i = 0; i < 6; i++ ) {
		fw.burst[i] = trap->S_RegisterSound( va( "sound/vision/toys/firework_burst%i.wav", i + 1 ) );
	}
	fw.whistle = trap->S_RegisterSound( "sound/vision/toys/firework_whistle.wav" );
	fw.pop = trap->S_RegisterSound( "sound/vision/toys/confetti_pop.wav" );
	fw.balloonPop = trap->S_RegisterSound( "sound/vision/toys/balloon_pop.wav" );
	fw.sparkLoop = trap->S_RegisterSound( "sound/vision/toys/sparkler_loop.wav" );
	fw.glow = trap->R_RegisterShader( "gfx/effects/whiteGlow" );
	{
		char value[8];

		trap->Cvar_VariableStringBuffer( "v_cgameShadowLight", value, sizeof( value ) );
		fw.shadowLight = (qboolean)( atoi( value ) && trap->ext.R_AddShadowLight );
	}
	fw.balloonModel = trap->R_RegisterModel( "models/vision/toys/balloon/balloon.md3" );
	fw.confettiShader = trap->R_RegisterShader( "gfx/vision/toys/confetti" );
}

void CG_FireworksInit( void ) {
	memset( &fw, 0, sizeof( fw ) );
}

// a number from 0 to 1 from the number of a rocket and a salt, the same for everybody
static float Fw_Chance( int seed, int salt ) {
	unsigned int x = (unsigned int)( seed * 2654435761u ) ^ (unsigned int)( salt * 40503u + 0x9e3779b9u );

	x ^= x >> 15;
	x *= 0x2c1b3c6du;
	x ^= x >> 12;
	return ( x & 0xffffff ) / 16777215.0f;
}

static qboolean Fw_Hand( int client, vec3_t out );

// where a toy of the own player leaves the hand (the left one: the right holds the weapon); in first person in front of
// the view where the hand would be
static void Fw_OwnHand( vec3_t out ) {
	vec3_t forward, right, up;

	if ( cg.renderingThirdPerson && Fw_Hand( cg.clientNum, out ) ) {
		return;
	}

	AngleVectors( cg.refdef.viewangles, forward, right, up );
	VectorMA( cg.refdef.vieworg, 18.0f, forward, out );
	VectorMA( out, -8.0f, right, out );
	VectorMA( out, -10.0f, up, out );
}

// where the left hand of a player is, qfalse: not to be seen
static qboolean Fw_Hand( int client, vec3_t out ) {
	centity_t		*cent = &cg_entities[client];
	clientInfo_t	*ci = &cgs.clientinfo[client];
	mdxaBone_t		m;

	if ( client == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
		Fw_OwnHand( out );
		return qtrue;
	}
	// (the own player is no entity of the snapshot: never currentValid)
	if ( ( !cent->currentValid && client != cg.snap->ps.clientNum ) || !cent->ghoul2 || ( cent->currentState.eFlags & ( EF_DEAD | EF_NODRAW ) )
		|| ci->bolt_lhand <= 0 ) {
		return qfalse;
	}
	trap->G2API_GetBoltMatrix( cent->ghoul2, 0, ci->bolt_lhand, &m, cent->turAngles, cent->lerpOrigin, cg.time, cgs.gameModels, cent->modelScale );
	BG_GiveMeVectorFromMatrix( &m, ORIGIN, out );
	return qtrue;
}

static qboolean Fw_OwnReady( void ) {
	if ( !CG_ToyCanUse() ) {
		return qfalse;
	}
	if ( fw.lastOwn && cg.time - fw.lastOwn < FW_EVERY_MSEC && cg.time >= fw.lastOwn ) {
		return qfalse;
	}
	fw.lastOwn = cg.time ? cg.time : 1;
	return qtrue;
}

static void Fw_Send( int kind, const vec3_t origin, int x, int y, int z ) {
	toyThrow_t	toy;
	int			i;

	toy.kind = kind;
	for ( i = 0; i < 3; i++ ) {
		toy.origin[i] = (int)origin[i];
	}
	toy.velocity[0] = x;
	toy.velocity[1] = y;
	toy.velocity[2] = z;
	if ( BG_ToyValid( &toy ) ) {
		CG_ToySend( &toy );
	}
}

/*
=================
Rockets
=================
*/

// the frame is drawn in HDR (v_hdr of rd-vulkan-vision), asked now and then
static qboolean Fw_Hdr( void ) {
	static int		asked;
	static qboolean	hdr;

	if ( !asked || cg.time - asked > 2000 || cg.time < asked ) {
		char value[8];

		trap->Cvar_VariableStringBuffer( "v_hdr", value, sizeof( value ) );
		hdr = (qboolean)( atoi( value ) != 0 );
		asked = cg.time ? cg.time : 1;
	}
	return hdr;
}

static void Fw_Spark( sparkBurst_t *b, const vec3_t at, const vec3_t dir, int count, float speed, float spread, float life,
	float size, float gravity, float drag, float cooling, const float *color, float scale ) {
	memset( b, 0, sizeof( *b ) );
	VectorCopy( at, b->origin );
	VectorCopy( dir, b->dir );
	b->count = count;
	b->speed = speed;
	b->spread = spread;
	b->life = life;
	b->size = size * fabsf( scale );
	// (a scale below 0: a star of fireworks, which keeps its colour as it cools, sparkBurst_t streak)
	b->streak = scale < 0.0f ? -1.0f : 0.0f;
	b->gravity = gravity;
	b->drag = drag;
	b->cooling = cooling;
	VectorCopy( color, b->color );
	// Without the frame of HDR (v_hdr 0) a colour past white clips: a red star of 5, 0.6, 0.4 was white with a pink
	// rim. Its brightest channel a little past one keeps the hue there; with HDR it stays bright for the bloom.
	if ( scale < 0.0f && !Fw_Hdr() ) {
		const float most = Q_max( color[0], Q_max( color[1], color[2] ) );

		if ( most > 1.0f ) {
			VectorScale( color, 1.3f / most, b->color );
		}
	}
	CG_EmitSparks( b );
}

static void Fw_Launch( int owner, const vec3_t from, int kind, int color, int seed ) {
	fwRocket_t	*r = &fw.rockets[0];
	trace_t		tr;
	vec3_t		top;
	int			i;

	Fw_Register();
	for ( i = 0; i < FW_ROCKETS; i++ ) {
		if ( !fw.rockets[i].active ) {
			r = &fw.rockets[i];
			break;
		}
		if ( fw.rockets[i].start < r->start ) {
			r = &fw.rockets[i];
		}
	}
	memset( r, 0, sizeof( *r ) );
	r->active = qtrue;
	r->owner = owner;
	r->kind = kind;
	r->color = color;
	r->seed = seed;
	r->start = cg.time;
	VectorCopy( from, r->from );
	// up, a little to the side, and not through a ceiling
	VectorSet( top, from[0] + ( Fw_Chance( seed, 1 ) - 0.5f ) * 160.0f, from[1] + ( Fw_Chance( seed, 2 ) - 0.5f ) * 160.0f,
		from[2] + FW_HEIGHT * ( 0.8f + 0.2f * Fw_Chance( seed, 3 ) ) );
	CG_Trace( &tr, from, NULL, NULL, top, ENTITYNUM_NONE, MASK_SOLID );
	VectorSubtract( tr.endpos, from, top );
	VectorMA( from, Q_max( 0.0f, VectorLength( top ) - ( tr.fraction < 1.0f ? FW_UNDER_CEILING : 0.0f ) ) / Q_max( VectorLength( top ), 1.0f ), top, r->apex );
	r->flight = (int)Com_Clamp( 300.0f, 1900.0f, Distance( from, r->apex ) / FW_SPEED * 2000.0f );
	trap->S_StartSound( (float *)from, ENTITYNUM_WORLD, CHAN_AUTO, kind == 2 || kind == 5 ? fw.whistle : fw.launch[seed & 1] );
}

static void Fw_Burst( sparkBurst_t *b, const vec3_t at, const vec3_t dir, int count, float speed, float spread, float life,
	float size, float gravity, float drag, float cooling, const float *color ) {
	Fw_Spark( b, at, dir, count, speed, spread, life, size, gravity, drag, cooling, color, 1.0f );
}

// the stars of a burst high up: the sparks of the renderer are made for a hit close by, a burst seen from far below
// needs them faster, larger and longer
#define FW_STAR_SPEED	1.5f
#define FW_STAR_SIZE	4.5f
#define FW_STAR_LIFE	1.7f

static void Fw_Star( sparkBurst_t *b, const vec3_t at, const vec3_t dir, int count, float speed, float spread, float life,
	float size, float gravity, float drag, float cooling, const float *color ) {
	Fw_Spark( b, at, dir, count, speed * FW_STAR_SPEED, spread, life * FW_STAR_LIFE, size * FW_STAR_SIZE, gravity, drag * 0.7f,
		cooling, color, -1.0f );
}

// count stars of the burst that trail glitter: they fly as the renderer's stars of the same burst do (speed, drag,
// gravity of Fw_Star), dir: their way, NULL: all round
static void Fw_Leaders( fwRocket_t *r, int count, float speed, float life, float gravity, float drag, const float *trail, const vec3_t dir ) {
	int i;

	r->numLeaders = Q_min( count, FW_LEADERS );
	r->leaderDrag = drag * 0.7f;
	r->leaderGravity = gravity;
	r->leaderLife = life * FW_STAR_LIFE * 0.8f;
	VectorCopy( trail, r->trailColor );
	for ( i = 0; i < r->numLeaders; i++ ) {
		vec3_t way;

		if ( dir ) {
			VectorCopy( dir + 3 * i, way );
		} else {
			VectorSet( way, Fw_Chance( r->seed, 40 + i * 3 ) - 0.5f, Fw_Chance( r->seed, 41 + i * 3 ) - 0.5f, Fw_Chance( r->seed, 42 + i * 3 ) - 0.5f );
		}
		VectorNormalize( way );
		VectorCopy( r->apex, r->leaderAt[i] );
		VectorScale( way, speed * FW_STAR_SPEED * ( dir ? 1.0f : 0.75f + 0.25f * Fw_Chance( r->seed, 90 + i ) ), r->leaderVel[i] );
		r->leaderOwed[i] = 0.0f;
	}
}

// the stars of a rocket at its top
static void Fw_Explode( fwRocket_t *r ) {
	static const vec3_t up = { 0.0f, 0.0f, 1.0f };
	static const vec3_t gold = { 5.0f, 2.8f, 0.7f };
	static const vec3_t white = { 4.5f, 4.5f, 4.2f };
	const float	*c = fwColors[r->color];
	sparkBurst_t b;
	int			i;

	trap->S_StartSound( r->apex, ENTITYNUM_WORLD, CHAN_AUTO, fw.burst[( r->seed + r->kind ) % 6] );
	r->burst = cg.time ? cg.time : 1;
	if ( !CG_GpuSparksReady() ) {
		return;
	}
	switch ( r->kind ) {
	default:	// peony: a ball of stars
		Fw_Star( &b, r->apex, up, 260, 360.0f, 2.0f, 1.7f, 0.55f, 110.0f, 1.0f, 1.1f, c );
		Fw_Leaders( r, 8, 360.0f, 1.2f, 110.0f, 1.0f, c, NULL );
		break;
	case 1:		// chrysanthemum: long trails, a white heart
		Fw_Star( &b, r->apex, up, 260, 330.0f, 2.0f, 2.6f, 0.45f, 90.0f, 0.8f, 0.6f, c );
		Fw_Star( &b, r->apex, up, 60, 150.0f, 2.0f, 1.2f, 0.4f, 80.0f, 1.0f, 1.0f, white );
		Fw_Leaders( r, FW_LEADERS, 330.0f, 2.2f, 90.0f, 0.8f, gold, NULL );
		break;
	case 2:		// willow: slow gold that hangs and droops
		Fw_Star( &b, r->apex, up, 220, 300.0f, 2.0f, 3.6f, 0.4f, 170.0f, 1.6f, 0.35f, r->color == 6 ? gold : c );
		Fw_Leaders( r, FW_LEADERS, 300.0f, 3.2f, 170.0f, 1.6f, gold, NULL );
		break;
	case 3: {	// a ring, tilted by chance
		vec3_t axis, side, other;

		VectorSet( axis, Fw_Chance( r->seed, 11 ) - 0.5f, Fw_Chance( r->seed, 12 ) - 0.5f, 1.0f );
		VectorNormalize( axis );
		PerpendicularVector( side, axis );
		CrossProduct( axis, side, other );
		for ( i = 0; i < 18; i++ ) {
			const float a = i * ( 2.0f * M_PI / 18.0f );
			vec3_t dir;

			VectorScale( side, cosf( a ), dir );
			VectorMA( dir, sinf( a ), other, dir );
			Fw_Star( &b, r->apex, dir, 9, 340.0f, 0.04f, 1.8f, 0.55f, 90.0f, 1.0f, 1.0f, c );
		}
		Fw_Star( &b, r->apex, up, 30, 90.0f, 2.0f, 1.0f, 0.45f, 80.0f, 1.0f, 1.0f, white );
		break;
	}
	case 4:		// crackle: a ball, then stars that pop all over (Fw_Crackle)
		Fw_Star( &b, r->apex, up, 140, 320.0f, 2.0f, 1.2f, 0.5f, 110.0f, 1.0f, 1.2f, c );
		break;
	case 5: {	// palm: thick arms that fall in arcs, gold with the colour at their tips
		vec3_t arms[9];

		for ( i = 0; i < 8; i++ ) {
			const float a = i * ( 2.0f * M_PI / 8.0f ) + Fw_Chance( r->seed, 20 ) * M_PI;

			VectorSet( arms[i], cosf( a ), sinf( a ), 0.55f );
			Fw_Star( &b, r->apex, arms[i], 28, 430.0f, 0.07f, 2.2f, 0.6f, 220.0f, 0.9f, 0.5f, i & 1 ? gold : c );
		}
		VectorSet( arms[8], 0.0f, 0.0f, 1.0f );
		Fw_Star( &b, r->apex, up, 28, 380.0f, 0.06f, 2.2f, 0.6f, 220.0f, 0.9f, 0.5f, gold );
		Fw_Leaders( r, 9, 410.0f, 2.0f, 220.0f, 0.9f, gold, arms[0] );
		break;
	}
	}
}

// a crackle: small white pops all over where the stars are now
static void Fw_Crackle( fwRocket_t *r, int age ) {
	static const vec3_t white = { 6.0f, 6.0f, 5.5f };
	sparkBurst_t	b;
	vec3_t			at;
	int				i;

	if ( !r->crackled && age > 450 ) {
		r->crackled = qtrue;
		trap->S_StartSound( r->apex, ENTITYNUM_WORLD, CHAN_AUTO, fw.crackle[r->seed & 1] );
	}
	if ( !CG_GpuSparksReady() || age < 400 ) {
		return;
	}
	for ( i = 0; i < 2; i++ ) {
		if ( flrand( 0.0f, 1.0f ) > 0.6f ) {
			continue;
		}
		VectorSet( at, flrand( -1.0f, 1.0f ), flrand( -1.0f, 1.0f ), flrand( -1.0f, 1.0f ) );
		VectorNormalize( at );
		VectorScale( at, flrand( 0.4f, 1.0f ) * 320.0f * Q_min( 1.0f, age / 900.0f ), at );
		at[2] -= age * age * 0.00006f;
		VectorAdd( at, r->apex, at );
		Fw_Star( &b, at, vec3_origin, 6, 90.0f, 2.0f, 0.18f, 0.5f, 0.0f, 3.0f, 2.0f, white );
	}
}

// the stars that trail: they fly on as the renderer's do and leave glitter that glows on and falls as it cools
static void Fw_Trails( fwRocket_t *r, int since ) {
	const float	dt = Com_Clamp( 0.0f, 0.1f, cg.frametime * 0.001f );
	const float	t = since * 0.001f;
	int			i;

	if ( !r->numLeaders || t >= r->leaderLife || !CG_GpuSparksReady() ) {
		return;
	}
	for ( i = 0; i < r->numLeaders; i++ ) {
		sparkBurst_t	b;
		vec3_t			glitter;
		const float		left = 1.0f - t / r->leaderLife;

		VectorScale( r->leaderVel[i], expf( -r->leaderDrag * dt ), r->leaderVel[i] );
		r->leaderVel[i][2] -= r->leaderGravity * dt;
		VectorMA( r->leaderAt[i], dt, r->leaderVel[i], r->leaderAt[i] );
		r->leaderOwed[i] = Q_min( r->leaderOwed[i] + 70.0f * left * dt, 4.0f );
		if ( r->leaderOwed[i] < 1.0f ) {
			continue;
		}
		// glitter: little hot sparks that hang back, cool through orange to red and drift down
		VectorScale( r->trailColor, 0.6f, glitter );
		Fw_Burst( &b, r->leaderAt[i], vec3_origin, (int)r->leaderOwed[i], 18.0f, 2.0f, 1.1f, 1.1f, 45.0f, 1.8f, 0.8f, glitter );
		r->leaderOwed[i] -= (int)r->leaderOwed[i];
	}
}

static void Fw_Rockets( void ) {
	static const vec3_t	trailColor = { 5.0f, 2.6f, 0.8f };
	static const vec3_t	down = { 0.0f, 0.0f, -1.0f };
	int					i;

	for ( i = 0; i < FW_ROCKETS; i++ ) {
		fwRocket_t	*r = &fw.rockets[i];
		const int	age = cg.time - r->start;

		if ( !r->active ) {
			continue;
		}
		if ( age < 0 ) {
			r->active = qfalse;
			continue;
		}
		if ( !r->burst ) {
			const float	t = Com_Clamp( 0.0f, 1.0f, age / (float)r->flight );
			// (slowing as it climbs)
			const float	k = 1.0f - ( 1.0f - t ) * ( 1.0f - t );
			vec3_t		at;
			refEntity_t	re;

			VectorSubtract( r->apex, r->from, at );
			VectorMA( r->from, k, at, at );
			r->owed = Q_min( r->owed + 90.0f * cg.frametime * 0.001f, 8.0f );
			if ( r->owed >= 1.0f && CG_GpuSparksReady() ) {
				sparkBurst_t b;

				Fw_Burst( &b, at, down, (int)r->owed, 70.0f, 0.5f, 0.7f, 1.2f, 220.0f, 1.5f, 1.4f, trailColor );
				r->owed -= (int)r->owed;
			}
			memset( &re, 0, sizeof( re ) );
			re.reType = RT_SPRITE;
			re.customShader = fw.glow;
			VectorCopy( at, re.origin );
			re.radius = 5.0f;
			re.shaderRGBA[0] = 255;
			re.shaderRGBA[1] = 170;
			re.shaderRGBA[2] = 70;
			re.shaderRGBA[3] = 255;
			trap->R_AddRefEntityToScene( &re );
			trap->R_AddLightToScene( at, 140.0f, 1.0f, 0.55f, 0.2f );
			if ( t >= 1.0f ) {
				Fw_Explode( r );
			}
			continue;
		}
		{
			const int	since = cg.time - r->burst;
			const float	*c = fwColors[r->color];
			const float	top = Q_max( c[0], Q_max( c[1], c[2] ) );
			float		f;

			if ( r->kind == 4 && since < FW_CRACKLE_MSEC ) {
				Fw_Crackle( r, since );
			}
			Fw_Trails( r, since );
			if ( since >= FW_LIGHT_MSEC && ( r->kind != 4 || since >= FW_CRACKLE_MSEC )
				&& ( !r->numLeaders || since >= (int)( r->leaderLife * 1000.0f ) ) ) {
				r->active = qfalse;
				continue;
			}
			// the flash at its heart, white hot, gone in a moment (the bloom spreads it)
			if ( since < FW_FLASH_MSEC ) {
				const float	k = 1.0f - since / (float)FW_FLASH_MSEC;
				refEntity_t	re;

				memset( &re, 0, sizeof( re ) );
				re.reType = RT_SPRITE;
				re.customShader = fw.glow;
				VectorCopy( r->apex, re.origin );
				re.radius = 60.0f + 140.0f * ( 1.0f - k * k );
				re.shaderRGBA[0] = (byte)( 255.0f * k );
				re.shaderRGBA[1] = (byte)( 255.0f * k * ( 0.6f + 0.4f * c[1] / top ) );
				re.shaderRGBA[2] = (byte)( 255.0f * k * ( 0.6f + 0.4f * c[2] / top ) );
				re.shaderRGBA[3] = 255;
				trap->R_AddRefEntityToScene( &re );
			}
			// the light of the burst: bright at once, then it fades as the stars cool and fall
			f = 1.0f - since / (float)FW_LIGHT_MSEC;
			if ( f > 0.0f ) {
				vec3_t at;

				VectorCopy( r->apex, at );
				at[2] -= since * 0.08f;
				// (with the shadows of the players and the level where the renderer has them: the burst throws them on
				// the ground below)
				if ( fw.shadowLight ) {
					trap->ext.R_AddShadowLight( at, 400.0f + 1400.0f * f, c[0] / top * f * 1.8f, c[1] / top * f * 1.8f, c[2] / top * f * 1.8f, 0, NULL );
				} else {
					trap->R_AddLightToScene( at, 300.0f + 1100.0f * f, c[0] / top * f * 1.6f, c[1] / top * f * 1.6f, c[2] / top * f * 1.6f );
				}
			}
		}
	}
}

/*
=================
Confetti
=================
*/

// The cannon goes off: a pop, a puff of smoke, a few hot sparks, and a cloud of flakes of paper and foil that tumble
// as they flutter down, catch the light as they turn (foil flashes), and lie on the floor a while. The flakes are
// worked out here and drawn as small quads (polys), so each turns and is lit on its own.
static void Fw_Confetti( const vec3_t origin, const vec3_t velocity ) {
	static const vec3_t	hot = { 5.0f, 3.6f, 1.6f };
	vec3_t				dir, side, up, light;
	float				speed;
	int					i;

	Fw_Register();
	trap->S_StartSound( (float *)origin, ENTITYNUM_WORLD, CHAN_AUTO, fw.pop );
	VectorCopy( velocity, dir );
	// (not inside Q_min: the macro normalised it twice and the second length was 1, the confetti fell at the hand)
	speed = VectorNormalize( dir );
	speed = Q_min( speed, 900.0f );
	PerpendicularVector( side, dir );
	CrossProduct( dir, side, up );
	CG_ToyLight( origin, light );
	if ( CG_GpuSparksReady() ) {
		sparkBurst_t b;

		Fw_Burst( &b, origin, dir, 24, speed * 0.6f, 0.4f, 0.35f, 0.25f, 300.0f, 2.5f, 1.4f, hot );
	}
	for ( i = 0; i < FW_FLAKES_A_SHOT; i++ ) {
		fwFlake_t	*f = &fw.flakes[fw.nextFlake];
		const int	c = Q_irand( 0, TOY_FIREWORK_COLORS - 1 );
		const float	a = flrand( 0.0f, 2.0f * M_PI ), r = sqrtf( flrand( 0.0f, 1.0f ) ) * 0.45f;
		vec3_t		way;

		fw.nextFlake = ( fw.nextFlake + 1 ) % FW_FLAKES;
		memset( f, 0, sizeof( *f ) );
		f->start = cg.time ? cg.time : 1;
		// (a cone round the way it shoots, most of them near its middle)
		VectorMA( dir, cosf( a ) * r, side, way );
		VectorMA( way, sinf( a ) * r, up, way );
		VectorNormalize( way );
		VectorScale( way, speed * flrand( 0.35f, 1.15f ), f->velocity );
		VectorMA( origin, flrand( 0.0f, 6.0f ), way, f->origin );
		f->foil = (qboolean)( flrand( 0.0f, 1.0f ) < 0.3f );
		if ( f->foil ) {
			// foil: silver, gold or the colour, bright
			const int k = Q_irand( 0, 2 );

			f->color[0] = k == 0 ? 205 : k == 1 ? 235 : fwPaper[c][0];
			f->color[1] = k == 0 ? 210 : k == 1 ? 195 : fwPaper[c][1];
			f->color[2] = k == 0 ? 220 : k == 1 ? 90 : fwPaper[c][2];
		} else {
			f->color[0] = fwPaper[c][0];
			f->color[1] = fwPaper[c][1];
			f->color[2] = fwPaper[c][2];
		}
		VectorSet( f->axis, flrand( -1.0f, 1.0f ), flrand( -1.0f, 1.0f ), flrand( -1.0f, 1.0f ) );
		VectorNormalize( f->axis );
		f->angle = flrand( 0.0f, 2.0f * M_PI );
		f->spin = flrand( 5.0f, 14.0f ) * ( rand() & 1 ? 1.0f : -1.0f );
		f->sway = flrand( 18.0f, 40.0f );
		f->phase = flrand( 0.0f, 2.0f * M_PI );
		// (larger than real paper: at 1.2 units a flake was gone a few steps away)
		f->w = flrand( 2.6f, 3.8f );
		f->h = f->w * flrand( 0.45f, 0.7f );
		f->traced = cg.time;
		VectorCopy( light, f->light );
	}
	// streamers: ribbons of paper that unroll behind their heads, curl as they fall and lie in loops on the floor
	for ( i = 0; i < FW_STREAMERS_A_SHOT; i++ ) {
		fwStreamer_t	*st = &fw.streamers[fw.nextStreamer];
		const int		c = Q_irand( 0, TOY_FIREWORK_COLORS - 1 );
		const float		a = flrand( 0.0f, 2.0f * M_PI ), r = sqrtf( flrand( 0.0f, 1.0f ) ) * 0.35f;
		vec3_t			way;
		int				k;

		fw.nextStreamer = ( fw.nextStreamer + 1 ) % FW_STREAMERS;
		memset( st, 0, sizeof( *st ) );
		st->start = cg.time ? cg.time : 1;
		VectorMA( dir, cosf( a ) * r, side, way );
		VectorMA( way, sinf( a ) * r, up, way );
		VectorNormalize( way );
		VectorScale( way, speed * flrand( 0.6f, 1.2f ), st->velocity );
		VectorCopy( origin, st->head );
		for ( k = 0; k < FW_STREAMER_POINTS; k++ ) {
			VectorCopy( origin, st->points[k] );
		}
		st->color[0] = fwPaper[c][0];
		st->color[1] = fwPaper[c][1];
		st->color[2] = fwPaper[c][2];
		st->phase = flrand( 0.0f, 2.0f * M_PI );
		st->sway = flrand( 30.0f, 60.0f );
		st->twist = flrand( 0.5f, 1.1f );
		st->traced = cg.time;
		VectorCopy( light, st->light );
	}
}

// the streamers: the head flies as a heavier flake does, the ribbon follows it point by point (each keeps its step
// from the one before), and when the head lies on the floor the rest settles down onto it
static void Fw_Streamers( void ) {
	const float	dt = Com_Clamp( 0.0f, 0.1f, cg.frametime * 0.001f );
	int			i, k;

	for ( i = 0; i < FW_STREAMERS; i++ ) {
		fwStreamer_t	*st = &fw.streamers[i];
		const int		age = cg.time - st->start;
		float			size = 1.0f;
		vec3_t			toEye;

		if ( !st->start ) {
			continue;
		}
		if ( age < 0 || age > FW_FLAKE_LIE_MSEC + 8000 ) {
			st->start = 0;
			continue;
		}
		if ( !st->lying ) {
			const float t = age * 0.001f;
			vec3_t		next;

			VectorScale( st->velocity, expf( -2.4f * dt ), st->velocity );
			st->velocity[2] -= 240.0f * dt;
			if ( st->velocity[2] < -60.0f ) {
				st->velocity[2] += ( -60.0f - st->velocity[2] ) * ( 1.0f - expf( -5.0f * dt ) );
			}
			VectorMA( st->head, dt, st->velocity, next );
			next[0] += cosf( t * 4.3f + st->phase ) * st->sway * dt;
			next[1] += sinf( t * 3.7f + st->phase ) * st->sway * dt;
			if ( cg.time - st->traced > 60 || cg.time < st->traced ) {
				trace_t tr;
				vec3_t	below;

				st->traced = cg.time;
				VectorCopy( next, below );
				below[2] -= 6.0f;
				CG_Trace( &tr, st->head, NULL, NULL, below, ENTITYNUM_NONE, MASK_SOLID );
				if ( tr.fraction < 1.0f && tr.plane.normal[2] > 0.6f ) {
					VectorMA( tr.endpos, 0.4f, tr.plane.normal, next );
					st->lying = qtrue;
					st->start = cg.time - 8000;
				}
				CG_ToyLight( next, st->light );
			}
			VectorCopy( next, st->head );
		}
		// the ribbon follows: each point a step behind the one before; lying, it sinks to the floor of the head
		VectorCopy( st->head, st->points[0] );
		for ( k = 1; k < FW_STREAMER_POINTS; k++ ) {
			vec3_t	d;
			float	len;

			if ( st->lying && st->points[k][2] > st->head[2] ) {
				st->points[k][2] += ( st->head[2] - st->points[k][2] ) * ( 1.0f - expf( -4.0f * dt ) );
			} else if ( !st->lying ) {
				st->points[k][2] -= 30.0f * dt;		// (it hangs down a little behind the head)
			}
			VectorSubtract( st->points[k], st->points[k - 1], d );
			len = VectorNormalize( d );
			if ( len > FW_STREAMER_STEP ) {
				VectorMA( st->points[k - 1], FW_STREAMER_STEP, d, st->points[k] );
			}
		}
		if ( age > 8000 + FW_FLAKE_LIE_MSEC - 2000 ) {
			size = Com_Clamp( 0.0f, 1.0f, ( 8000 + FW_FLAKE_LIE_MSEC - age ) / 2000.0f );
		}
		if ( size <= 0.0f ) {
			continue;
		}
		VectorSubtract( cg.refdef.vieworg, st->head, toEye );
		VectorNormalize( toEye );
		for ( k = 0; k + 1 < FW_STREAMER_POINTS; k++ ) {
			polyVert_t	verts[4];
			vec3_t		seg, across[2];
			float		width[2];
			int			j, c;

			VectorSubtract( st->points[k + 1], st->points[k], seg );
			if ( VectorLengthSquared( seg ) < 0.01f ) {
				continue;
			}
			for ( j = 0; j < 2; j++ ) {
				// the ribbon twists along its length: as wide as it is where it faces the eye, a line on edge
				const float turn = ( k + j ) * st->twist + st->phase + age * 0.004f * ( st->lying ? 0.0f : 1.0f );

				if ( st->lying ) {
					vec3_t upv = { 0.0f, 0.0f, 1.0f };

					CrossProduct( seg, upv, across[j] );
				} else {
					CrossProduct( seg, toEye, across[j] );
				}
				VectorNormalize( across[j] );
				width[j] = 0.9f * size * ( st->lying ? 1.0f : 0.25f + 0.75f * fabsf( cosf( turn ) ) );
			}
			for ( j = 0; j < 4; j++ ) {
				const int		at = j < 2 ? 0 : 1;
				const float		sideSign = ( j == 0 || j == 3 ) ? -1.0f : 1.0f;
				const float		bright = st->lying ? 0.8f : 0.55f + 0.45f * width[at] / ( 0.9f * size );

				VectorMA( st->points[k + at], sideSign * width[at], across[at], verts[j].xyz );
				verts[j].st[0] = sideSign > 0.0f ? 1.0f : 0.0f;
				verts[j].st[1] = (float)at;
				for ( c = 0; c < 3; c++ ) {
					verts[j].modulate[c] = (byte)Com_Clamp( 0.0f, 255.0f, st->color[c] * bright * st->light[c] * 1.15f );
				}
				verts[j].modulate[3] = 255;
			}
			trap->R_AddPolysToScene( fw.confettiShader, 4, verts, 1 );
		}
	}
}

static void Fw_Flakes( void ) {
	const float	dt = Com_Clamp( 0.0f, 0.1f, cg.frametime * 0.001f );
	polyVert_t	verts[4];
	int			i, k;

	for ( i = 0; i < FW_FLAKES; i++ ) {
		fwFlake_t	*f = &fw.flakes[i];
		const int	age = cg.time - f->start;
		vec3_t		normal, a, b, toEye;
		float		bright, size = 1.0f;

		if ( !f->start ) {
			continue;
		}
		if ( age < 0 || age > FW_FLAKE_LIE_MSEC + 8000 ) {
			f->start = 0;
			continue;
		}
		if ( !f->lying ) {
			const float t = age * 0.001f;
			vec3_t		next;

			// paper: the air stops it soon and it falls slowly, swaying from side to side as it turns
			VectorScale( f->velocity, expf( -3.2f * dt ), f->velocity );
			f->velocity[2] -= 260.0f * dt;
			if ( f->velocity[2] < -38.0f ) {
				f->velocity[2] += ( -38.0f - f->velocity[2] ) * ( 1.0f - expf( -6.0f * dt ) );
			}
			VectorMA( f->origin, dt, f->velocity, next );
			next[0] += cosf( t * 3.1f + f->phase ) * f->sway * dt;
			next[1] += sinf( t * 2.7f + f->phase ) * f->sway * dt;
			f->angle += f->spin * dt;
			// the floor, now and then: there it lies flat
			if ( cg.time - f->traced > 90 || cg.time < f->traced ) {
				trace_t tr;
				vec3_t	below;

				f->traced = cg.time;
				VectorCopy( next, below );
				below[2] -= 6.0f;
				CG_Trace( &tr, f->origin, NULL, NULL, below, ENTITYNUM_NONE, MASK_SOLID );
				if ( tr.fraction < 1.0f && tr.plane.normal[2] > 0.6f ) {
					VectorMA( tr.endpos, 0.3f, tr.plane.normal, f->origin );
					VectorCopy( tr.plane.normal, f->axis );
					f->lying = qtrue;
					f->start = cg.time - 8000;	// (from here its time on the floor counts)
					CG_ToyLight( f->origin, f->light );
					continue;
				}
				CG_ToyLight( next, f->light );
			}
			VectorCopy( next, f->origin );
		} else if ( age > 8000 + FW_FLAKE_LIE_MSEC - 2000 ) {
			size = Com_Clamp( 0.0f, 1.0f, ( 8000 + FW_FLAKE_LIE_MSEC - age ) / 2000.0f );
		}

		// its corners: turned by its angle round its axis, or flat on the floor
		if ( f->lying ) {
			VectorCopy( f->axis, normal );
			PerpendicularVector( a, normal );
			CrossProduct( normal, a, b );
		} else {
			vec3_t base;

			PerpendicularVector( base, f->axis );
			CrossProduct( f->axis, base, b );
			VectorScale( base, cosf( f->angle ), a );
			VectorMA( a, sinf( f->angle ), b, a );
			CrossProduct( f->axis, a, b );
			CrossProduct( a, b, normal );
		}
		VectorSubtract( cg.refdef.vieworg, f->origin, toEye );
		VectorNormalize( toEye );
		// it catches the light as it turns: bright when it faces up and to the eye, dim on edge; foil flashes
		bright = 0.35f + 0.45f * fabsf( normal[2] ) + 0.35f * fabsf( DotProduct( normal, toEye ) );
		if ( f->foil ) {
			const float glint = fabsf( DotProduct( normal, toEye ) );

			bright = 0.4f + 0.3f * fabsf( normal[2] ) + 2.2f * glint * glint * glint * glint;
		}
		for ( k = 0; k < 4; k++ ) {
			const float sa = ( k == 0 || k == 3 ? -1.0f : 1.0f ) * f->w * 0.5f * size;
			const float sb = ( k < 2 ? -1.0f : 1.0f ) * f->h * 0.5f * size;
			int c;

			VectorMA( f->origin, sa, a, verts[k].xyz );
			VectorMA( verts[k].xyz, sb, b, verts[k].xyz );
			verts[k].st[0] = k == 1 || k == 2 ? 1.0f : 0.0f;
			verts[k].st[1] = k >= 2 ? 1.0f : 0.0f;
			for ( c = 0; c < 3; c++ ) {
				verts[k].modulate[c] = (byte)Com_Clamp( 0.0f, 255.0f, f->color[c] * bright * f->light[c] * 1.15f );
			}
			verts[k].modulate[3] = 255;
		}
		trap->R_AddPolysToScene( fw.confettiShader, 4, verts, 1 );
	}
}

/*
=================
Balloons
=================
*/

static void Fw_LetGo( const vec3_t origin, int color ) {
	fwBalloon_t	*bl = &fw.balloons[0];
	int			i;

	Fw_Register();
	for ( i = 0; i < FW_BALLOONS; i++ ) {
		if ( !fw.balloons[i].active ) {
			bl = &fw.balloons[i];
			break;
		}
		if ( fw.balloons[i].start < bl->start ) {
			bl = &fw.balloons[i];
		}
	}
	memset( bl, 0, sizeof( *bl ) );
	bl->active = qtrue;
	bl->color = color;
	bl->start = bl->time = cg.time;
	bl->pop = cg.time + Q_irand( 11000, 16000 );
	bl->phase = flrand( 0.0f, 2.0f * M_PI );
	VectorCopy( origin, bl->origin );
	VectorSet( bl->velocity, 0.0f, 0.0f, 20.0f );
}

static void Fw_Pop( fwBalloon_t *bl ) {
	vec3_t	up = { 0.0f, 0.0f, 1.0f }, at, light;

	bl->active = qfalse;
	VectorCopy( bl->origin, at );
	at[2] += 8.0f;
	trap->S_StartSound( at, ENTITYNUM_WORLD, CHAN_AUTO, fw.balloonPop );
	if ( CG_GpuSparksReady() ) {
		sparkBurst_t b;

		// shreds of rubber in its colour
		CG_ToyLight( at, light );
		memset( &b, 0, sizeof( b ) );
		VectorCopy( at, b.origin );
		VectorCopy( up, b.dir );
		b.count = 14;
		b.speed = 140.0f;
		b.spread = 2.0f;
		b.life = 2.5f;
		b.size = 0.9f;
		b.gravity = 250.0f;
		b.drag = 1.0f;
		b.swirl = 10.0f;
		b.age = 0.2f;
		VectorSet( b.color, fwPaper[bl->color][0] / 255.0f * light[0], fwPaper[bl->color][1] / 255.0f * light[1],
			fwPaper[bl->color][2] / 255.0f * light[2] );
		CG_EmitSparks( &b );
	}
}

static void Fw_Balloons( void ) {
	static vec3_t mins = { -6.0f, -6.0f, 0.0f }, maxs = { 6.0f, 6.0f, 16.0f };
	int i;

	for ( i = 0; i < FW_BALLOONS; i++ ) {
		fwBalloon_t	*bl = &fw.balloons[i];
		const float	dt = Com_Clamp( 0.0f, 0.1f, ( cg.time - bl->time ) * 0.001f );
		const float	t = ( cg.time - bl->start ) * 0.001f;
		refEntity_t	re;
		vec3_t		next, angles, tip, sway;
		trace_t		tr;

		if ( !bl->active ) {
			continue;
		}
		if ( cg.time >= bl->pop || cg.time < bl->start ) {
			Fw_Pop( bl );
			continue;
		}
		bl->time = cg.time;
		// it rises to its speed and the air rocks it
		bl->velocity[0] += ( sinf( t * 0.7f + bl->phase ) * 22.0f - bl->velocity[0] ) * dt;
		bl->velocity[1] += ( cosf( t * 0.55f + bl->phase * 1.3f ) * 22.0f - bl->velocity[1] ) * dt;
		bl->velocity[2] += ( FW_BALLOON_RISE - bl->velocity[2] ) * dt * 0.8f;
		VectorMA( bl->origin, dt, bl->velocity, next );
		CG_Trace( &tr, bl->origin, mins, maxs, next, ENTITYNUM_NONE, MASK_SOLID );
		if ( !tr.startsolid ) {
			VectorCopy( tr.endpos, bl->origin );
		}
		if ( tr.fraction < 1.0f ) {
			// against a ceiling or a wall it stops there and only rocks
			VectorScale( bl->velocity, 0.2f, bl->velocity );
		}

		memset( &re, 0, sizeof( re ) );
		re.reType = RT_MODEL;
		re.hModel = fw.balloonModel;
		VectorCopy( bl->origin, re.origin );
		VectorCopy( bl->origin, re.lightingOrigin );
		VectorSet( angles, bl->velocity[0] * 0.4f, t * 12.0f + bl->phase * 57.0f, bl->velocity[1] * 0.4f );
		AnglesToAxis( angles, re.axis );
		re.renderfx = RF_LIGHTING_ORIGIN | RF_RGB_TINT;
		re.shaderRGBA[0] = fwPaper[bl->color][0];
		re.shaderRGBA[1] = fwPaper[bl->color][1];
		re.shaderRGBA[2] = fwPaper[bl->color][2];
		re.shaderRGBA[3] = 255;
		trap->R_AddRefEntityToScene( &re );

		// its string hangs down and trails behind as it moves, bending more lower down, and swings a little
		{
			vec3_t	mid, prev, at;
			int		k;

			VectorSet( sway, -bl->velocity[0] * 0.3f + sinf( t * 1.7f + bl->phase ) * 3.0f,
				-bl->velocity[1] * 0.3f + cosf( t * 1.3f + bl->phase ) * 3.0f, -36.0f );
			VectorAdd( bl->origin, sway, tip );
			VectorSet( mid, bl->origin[0] - bl->velocity[0] * 0.05f, bl->origin[1] - bl->velocity[1] * 0.05f, bl->origin[2] - 18.0f );
			VectorCopy( bl->origin, prev );
			for ( k = 1; k <= 6; k++ ) {
				const float u = k / 6.0f;
				int c;

				// (a curve from the knot through mid to the tip)
				for ( c = 0; c < 3; c++ ) {
					at[c] = ( 1.0f - u ) * ( 1.0f - u ) * bl->origin[c] + 2.0f * u * ( 1.0f - u ) * mid[c] + u * u * tip[c];
				}
				memset( &re, 0, sizeof( re ) );
				re.reType = RT_LINE;
				re.customShader = cgs.media.whiteShader;
				VectorCopy( prev, re.origin );
				VectorCopy( at, re.oldorigin );
				re.radius = 0.12f;
				re.shaderRGBA[0] = re.shaderRGBA[1] = re.shaderRGBA[2] = 190;
				re.shaderRGBA[3] = 255;
				trap->R_AddRefEntityToScene( &re );
				VectorCopy( at, prev );
			}
		}
	}
}

/*
=================
Sparklers
=================
*/

static void Spark_Send( qboolean on ) {
	vec3_t hand;

	Fw_OwnHand( hand );
	Fw_Send( TOY_SPARKLER, hand, on ? 1 : 0, 0, 0 );
	fw.sparkSent = cg.time ? cg.time : 1;
}

static void Fw_Sparklers( void ) {
	static const vec3_t	hot = { 6.0f, 4.6f, 2.6f };
	int					i;

	if ( fw.sparkOn[cg.clientNum] ) {
		if ( !CG_ToyCanUse() || cg.time - fw.sparkStart > SPARK_BURN_MSEC || cg.time < fw.sparkStart ) {
			fw.sparkOn[cg.clientNum] = qfalse;
			Spark_Send( qfalse );
		} else if ( !fw.sparkSent || cg.time - fw.sparkSent >= SPARK_REPEAT_MSEC || cg.time < fw.sparkSent ) {
			Spark_Send( qtrue );
		}
	}
	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		vec3_t		hand, tip, forward, zero = { 0.0f, 0.0f, 0.0f };
		refEntity_t	re;

		if ( !fw.sparkOn[i] ) {
			continue;
		}
		if ( i != cg.clientNum && ( !v_toys.integer || cg.time - fw.sparkHeard[i] > SPARK_LOST_MSEC || cg.time < fw.sparkHeard[i] ) ) {
			fw.sparkOn[i] = qfalse;
			continue;
		}
		if ( !Fw_Hand( i, hand ) ) {
			continue;
		}
			// the wire stands up out of the hand and a little forward
		AngleVectors( i == cg.snap->ps.clientNum ? cg.refdef.viewangles : cg_entities[i].lerpAngles, forward, NULL, NULL );
		forward[2] = 0.0f;
		VectorNormalize( forward );
		VectorMA( hand, 5.0f, forward, tip );
		tip[2] += 13.0f;
		memset( &re, 0, sizeof( re ) );
		re.reType = RT_LINE;
		re.customShader = cgs.media.whiteShader;
		VectorCopy( hand, re.origin );
		VectorCopy( tip, re.oldorigin );
		re.radius = 0.25f;
		re.shaderRGBA[0] = re.shaderRGBA[1] = re.shaderRGBA[2] = 70;
		re.shaderRGBA[3] = 255;
		trap->R_AddRefEntityToScene( &re );

		fw.sparkOwed[i] = Q_min( fw.sparkOwed[i] + SPARK_RATE * cg.frametime * 0.001f, 12.0f );
		if ( fw.sparkOwed[i] >= 1.0f && CG_GpuSparksReady() ) {
			sparkBurst_t b;

			Fw_Burst( &b, tip, forward, (int)fw.sparkOwed[i], 140.0f, 2.0f, 0.45f, 0.22f, 250.0f, 1.2f, 1.6f, hot );
			fw.sparkOwed[i] -= (int)fw.sparkOwed[i];
		}
		trap->R_AddLightToScene( tip, 150.0f + flrand( -25.0f, 25.0f ), 1.0f, 0.72f, 0.38f );
		trap->S_AddLoopingSound( i, tip, zero, fw.sparkLoop );
	}
}

/*
=================
Commands and what the others do
=================
*/

// v_firework [kind 1 to 6]
void CG_Firework_f( void ) {
	const char	*arg = CG_Argv( 1 );
	vec3_t		forward, from;
	trace_t		tr;
	int			kind, color, seed;

	if ( !Fw_OwnReady() ) {
		return;
	}
	kind = arg[0] ? Com_Clampi( 1, TOY_FIREWORK_KINDS, atoi( arg ) ) - 1 : Q_irand( 0, TOY_FIREWORK_KINDS - 1 );
	color = Q_irand( 0, TOY_FIREWORK_COLORS - 1 );
	seed = Q_irand( 0, 999 );
	// from the ground a little in front of the player
	VectorSet( forward, cosf( DEG2RAD( cg.predictedPlayerState.viewangles[YAW] ) ), sinf( DEG2RAD( cg.predictedPlayerState.viewangles[YAW] ) ), 0.0f );
	VectorMA( cg.predictedPlayerState.origin, 40.0f, forward, from );
	CG_Trace( &tr, cg.predictedPlayerState.origin, NULL, NULL, from, cg.clientNum, MASK_SOLID );
	VectorCopy( tr.endpos, from );
	from[2] += 8.0f;
	Fw_Launch( cg.clientNum, from, kind, color, seed );
	Fw_Send( TOY_FIREWORK, from, kind, color, seed );
}

void CG_Confetti_f( void ) {
	vec3_t hand, dir, velocity;

	if ( !Fw_OwnReady() ) {
		return;
	}
	Fw_OwnHand( hand );
	// (where the player aims; in third person the view is the camera's)
	AngleVectors( cg.predictedPlayerState.viewangles, dir, NULL, NULL );
	dir[2] += 0.2f;
	VectorNormalize( dir );
	VectorScale( dir, 800.0f, velocity );
	Fw_Confetti( hand, velocity );
	Fw_Send( TOY_CONFETTI, hand, (int)velocity[0], (int)velocity[1], (int)velocity[2] );
}

// v_balloon [colour 1 to 8]
void CG_Balloon_f( void ) {
	const char	*arg = CG_Argv( 1 );
	vec3_t		hand;
	int			color;

	if ( !Fw_OwnReady() ) {
		return;
	}
	color = arg[0] ? Com_Clampi( 1, TOY_FIREWORK_COLORS, atoi( arg ) ) - 1 : Q_irand( 0, TOY_FIREWORK_COLORS - 1 );
	Fw_OwnHand( hand );
	Fw_LetGo( hand, color );
	Fw_Send( TOY_BALLOON, hand, color, 0, 0 );
}

void CG_Sparkler_f( void ) {
	if ( !CG_ToyCanUse() ) {
		return;
	}
	Fw_Register();
	fw.sparkOn[cg.clientNum] = (qboolean)!fw.sparkOn[cg.clientNum];
	fw.sparkStart = cg.time;
	Spark_Send( fw.sparkOn[cg.clientNum] );
}

void CG_FireworksHeard( int client, int kind, const vec3_t origin, const vec3_t velocity ) {
	Fw_Register();
	switch ( kind ) {
	case TOY_FIREWORK:
		Fw_Launch( client, origin, (int)velocity[0], (int)velocity[1], (int)velocity[2] );
		break;
	case TOY_CONFETTI:
		Fw_Confetti( origin, velocity );
		break;
	case TOY_BALLOON:
		Fw_LetGo( origin, (int)velocity[0] );
		break;
	case TOY_SPARKLER:
		fw.sparkOn[client] = (qboolean)( velocity[0] > 0.5f );
		fw.sparkHeard[client] = cg.time ? cg.time : 1;
		break;
	default:
		break;
	}
}

void CG_FireworksScene( void ) {
	if ( !fw.registered || !cg.snap ) {
		return;
	}
	Fw_Rockets();
	Fw_Flakes();
	Fw_Streamers();
	Fw_Balloons();
	Fw_Sparklers();
}
