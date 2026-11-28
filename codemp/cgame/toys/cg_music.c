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

// cg_music.c -- the instruments, a toy of issue #21. v_instrument takes one out (piano, harp, bells, recorder, in turn)
// and puts it away after the last; while one is out the keys of the weapons (the command weapon, 1 to 0) play the
// notes of a pentatonic scale over two octaves instead of changing the weapon, so any tune of those notes sounds
// right. Every note goes to the others as TOY_NOTE and sounds from the player there; above his head a small note
// rises in the colour of the instrument. The sounds are recordings of real instruments (tools/toys/instruments.py).

#include "cgame/cg_local.h"
#include "cgame/toys/cg_toys.h"

#define MUSIC_NOTE_MSEC		1600		// a note above the head rises and fades so long
#define MUSIC_SHOWN			24			// notes above heads at once

static const char *musicNames[TOY_INSTRUMENTS] = { "piano", "harp", "bells", "recorder" };
// the colour of the note that rises for each
static const float musicColors[TOY_INSTRUMENTS][3] = {
	{ 1.0f, 1.0f, 1.0f }, { 1.0f, 0.62f, 0.25f }, { 0.55f, 0.85f, 1.0f }, { 0.6f, 1.0f, 0.55f },
};

typedef struct {
	int			start;				// 0: none
	int			client, instrument, note;
	float		drift;
} musicShown_t;

static struct {
	qboolean		registered;
	int				held;				// the own instrument + 1, 0: none
	sfxHandle_t		notes[TOY_INSTRUMENTS][TOY_NOTES];
	qhandle_t		noteShader;
	musicShown_t	shown[MUSIC_SHOWN];
	int				nextShown;
} music;

static void Music_Register( void ) {
	int i, k;

	if ( music.registered ) {
		return;
	}
	music.registered = qtrue;
	for ( i = 0; i < TOY_INSTRUMENTS; i++ ) {
		for ( k = 0; k < TOY_NOTES; k++ ) {
			music.notes[i][k] = trap->S_RegisterSound( va( "sound/vision/toys/note_%s_%i.wav", musicNames[i], k + 1 ) );
		}
	}
	music.noteShader = trap->R_RegisterShaderNoMip( "gfx/vision/toys/note" );
}

void CG_MusicInit( void ) {
	memset( &music, 0, sizeof( music ) );
}

static void Music_Show( int client, int instrument, int note ) {
	musicShown_t *m = &music.shown[music.nextShown];

	music.nextShown = ( music.nextShown + 1 ) % MUSIC_SHOWN;
	m->start = cg.time ? cg.time : 1;
	m->client = client;
	m->instrument = instrument;
	m->note = note;
	m->drift = flrand( -1.0f, 1.0f );
}

static void Music_Play( int client, int instrument, int note ) {
	Music_Register();
	if ( client == cg.clientNum ) {
		trap->S_StartLocalSound( music.notes[instrument][note], CHAN_LOCAL_SOUND );
	} else {
		trap->S_StartSound( NULL, client, CHAN_AUTO, music.notes[instrument][note] );
	}
	Music_Show( client, instrument, note );
}

// v_instrument: the next instrument, after the last none
void CG_Instrument_f( void ) {
	const char *arg = CG_Argv( 1 );

	if ( !CG_ToyCanUse() ) {
		return;
	}
	Music_Register();
	if ( arg[0] ) {
		const int want = atoi( arg );

		music.held = ( want >= 1 && want <= TOY_INSTRUMENTS ) ? want : 0;
	} else {
		music.held = ( music.held + 1 ) % ( TOY_INSTRUMENTS + 1 );
	}
	if ( music.held ) {
		Com_Printf( "%s: the keys 1 to 0 play it, v_instrument again for the next.\n", musicNames[music.held - 1] );
	} else {
		Com_Printf( "The instrument is put away.\n" );
	}
}

/*
=================
CG_MusicWeaponKey

The command weapon with this number while an instrument is out: plays the note of the key it is bound to by default
(the keys 1 to 0 of the row) and returns qtrue, so the weapon stays.
=================
*/
qboolean CG_MusicWeaponKey( int num ) {
	toyThrow_t	toy;
	int			note, i;

	if ( !music.held ) {
		return qfalse;
	}
	if ( !CG_ToyCanUse() ) {
		music.held = 0;
		return qfalse;
	}
	// (by the place of the key: the game binds the key 9 to weapon 13 and the key 0 to weapon 9)
	if ( num >= 1 && num <= 8 ) {
		note = num - 1;
	} else if ( num == 13 ) {
		note = 8;
	} else if ( num == 9 || num == 0 || num == 10 ) {
		note = 9;
	} else {
		return qtrue;
	}
	Music_Play( cg.clientNum, music.held - 1, note );
	memset( &toy, 0, sizeof( toy ) );
	toy.kind = TOY_NOTE;
	for ( i = 0; i < 3; i++ ) {
		toy.origin[i] = (int)cg.refdef.vieworg[i];
	}
	if ( cg.renderingThirdPerson ) {
		for ( i = 0; i < 3; i++ ) {
			toy.origin[i] = (int)cg.predictedPlayerState.origin[i];
		}
		toy.origin[2] += cg.predictedPlayerState.viewheight;
	}
	toy.velocity[0] = music.held - 1;
	toy.velocity[1] = note;
	CG_ToySend( &toy );
	return qtrue;
}

void CG_MusicHeard( int client, const vec3_t velocity ) {
	Music_Play( client, (int)velocity[0], (int)velocity[1] );
}

// the notes that rise above the heads of who plays: higher notes a little higher, each drifting aside as it fades
void CG_MusicScene( void ) {
	int i;

	if ( !music.registered || !cg.snap ) {
		return;
	}
	if ( music.held && !CG_ToyCanUse() ) {
		music.held = 0;
	}
	for ( i = 0; i < MUSIC_SHOWN; i++ ) {
		musicShown_t	*m = &music.shown[i];
		const int		age = cg.time - m->start;
		centity_t		*cent;
		refEntity_t		re;
		vec3_t			head;
		float			t, fade;
		int				c;

		if ( !m->start ) {
			continue;
		}
		if ( age < 0 || age >= MUSIC_NOTE_MSEC ) {
			m->start = 0;
			continue;
		}
		// (nobody sees the note above his own head in first person)
		if ( m->client == cg.snap->ps.clientNum && !cg.renderingThirdPerson ) {
			continue;
		}
		cent = &cg_entities[m->client];
		if ( m->client == cg.snap->ps.clientNum ) {
			VectorCopy( cg.predictedPlayerState.origin, head );
		} else if ( cent->currentValid ) {
			VectorCopy( cent->lerpOrigin, head );
		} else {
			continue;
		}
		t = age / (float)MUSIC_NOTE_MSEC;
		fade = t < 0.15f ? t / 0.15f : 1.0f - ( t - 0.15f ) / 0.85f;
		head[2] += 46.0f + 26.0f * t + m->note * 0.8f;
		head[0] += m->drift * 10.0f * t;
		head[1] += sinf( t * 6.0f + m->drift * 3.0f ) * 2.5f;
		memset( &re, 0, sizeof( re ) );
		re.reType = RT_SPRITE;
		re.customShader = music.noteShader;
		VectorCopy( head, re.origin );
		re.radius = 3.2f;
		re.rotation = sinf( t * 5.0f + m->drift ) * 12.0f;
		for ( c = 0; c < 3; c++ ) {
			re.shaderRGBA[c] = (byte)( 255.0f * musicColors[m->instrument][c] * fade );
		}
		re.shaderRGBA[3] = (byte)( 255.0f * fade );
		trap->R_AddRefEntityToScene( &re );
	}
}
