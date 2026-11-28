/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, VisionJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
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

// cg_consolecmds.c -- text commands typed in at the local console, or
// executed by a key binding

#include "cg_local.h"
#include "game/bg/bg_saga.h"
#include "ui/ui_shared.h"
#include "cgame/saber/cg_saberscar.h"

/*
=================
CG_TargetCommand_f

=================
*/
void CG_TargetCommand_f( void ) {
	int		targetNum;
	char	test[4];

	targetNum = CG_CrosshairPlayer();
	if ( targetNum == -1 ) {
		return;
	}

	trap->Cmd_Argv( 1, test, 4 );
	trap->SendClientCommand( va( "gc %i %i", targetNum, atoi( test ) ) );
}

/*
=================
CG_SizeUp_f

Keybinding command
=================
*/
static void CG_SizeUp_f (void) {
	trap->Cvar_Set( "cg_viewsize", va( "%i", Q_min( cg_viewsize.integer + 10, 100 ) ) );
}

/*
=================
CG_SizeDown_f

Keybinding command
=================
*/
static void CG_SizeDown_f (void) {
	trap->Cvar_Set( "cg_viewsize", va( "%i", Q_max( cg_viewsize.integer - 10, 30 ) ) );
}

/*
=============
CG_Viewpos_f

Debugging command to print the current position
=============
*/
static void CG_Viewpos_f (void) {
	trap->Print ("%s (%i %i %i) : %i\n", cgs.mapname, (int)cg.refdef.vieworg[0],
		(int)cg.refdef.vieworg[1], (int)cg.refdef.vieworg[2],
		(int)cg.refdef.viewangles[YAW]);
}

/*
=================
CG_LevelDump_f

For tools that test the game (the jka MCP server): "v_levelDump [radius]" prints the time of the game, the own
player, the view and every entity of the snapshot within radius of the view (2048 without one). One line each,
"leveldump <kind> key=value ...", the last one "leveldump end". Rectangles are in pixels of the window.
=================
*/
static const char *CG_EntityTypeName( int type ) {
	static const char *names[] = { "general", "player", "item", "missile", "special", "holocron", "mover", "beam", "portal",
		"speaker", "push_trigger", "teleport_trigger", "invisible", "npc", "team", "body", "terrain", "fx" };

	return ( type >= 0 && type < (int)ARRAY_LEN( names ) ) ? names[type] : "event";
}

static void CG_LevelDump_f( void ) {
	const float			radius = trap->Cmd_Argc() > 1 ? atof( CG_Argv( 1 ) ) : 2048.0f;
	const playerState_t	*ps = &cg.predictedPlayerState;
	const refdef_t		*rd = &cg.refdef;
	int					i;

	trap->Print( "leveldump time cg=%d server=%d frame=%d map=%s\n", cg.time, cg.snap ? cg.snap->serverTime : 0, cg.frametime,
		cgs.mapname );
	trap->Print( "leveldump player client=%d team=%d origin=%.1f,%.1f,%.1f velocity=%.1f,%.1f,%.1f angles=%.1f,%.1f,%.1f health=%d "
		"weapon=%d holstered=%d pmtype=%d third=%d spectating=%d\n", ps->clientNum, ps->persistant[PERS_TEAM],
		ps->origin[0], ps->origin[1], ps->origin[2], ps->velocity[0], ps->velocity[1], ps->velocity[2],
		ps->viewangles[0], ps->viewangles[1], ps->viewangles[2], ps->stats[STAT_HEALTH], ps->weapon, ps->saberHolstered,
		ps->pm_type, cg.renderingThirdPerson, ( ps->pm_flags & PMF_FOLLOW ) ? 2 : ( ps->persistant[PERS_TEAM] == TEAM_SPECTATOR ) );
	trap->Print( "leveldump view origin=%.1f,%.1f,%.1f angles=%.1f,%.1f,%.1f fov=%.1f,%.1f rect=%d,%d,%d,%d\n",
		rd->vieworg[0], rd->vieworg[1], rd->vieworg[2], rd->viewangles[0], rd->viewangles[1], rd->viewangles[2],
		rd->fov_x, rd->fov_y, rd->x, rd->y, rd->width, rd->height );
	for ( i = 0; cg.snap && i < cg.snap->numEntities; i++ ) {
		const entityState_t	*es = &cg.snap->entities[i];
		const centity_t		*cent = &cg_entities[es->number];
		const char			*model = "";
		float				dist;

		dist = Distance( cent->lerpOrigin, rd->vieworg );
		if ( dist > radius ) {
			continue;
		}
		if ( es->eType == ET_PLAYER && es->clientNum >= 0 && es->clientNum < MAX_CLIENTS ) {
			model = cgs.clientinfo[es->clientNum].modelName;
		} else if ( es->modelindex > 0 && es->modelindex < MAX_MODELS ) {
			model = CG_ConfigString( CS_MODELS + es->modelindex );
		}
		trap->Print( "leveldump entity num=%d type=%s origin=%.1f,%.1f,%.1f dist=%.0f weapon=%d model=%s\n", es->number,
			CG_EntityTypeName( es->eType ), cent->lerpOrigin[0], cent->lerpOrigin[1], cent->lerpOrigin[2], dist, es->weapon,
			model && model[0] ? model : "-" );
	}
	trap->Print( "leveldump end\n" );
}

/*
=================
CG_Project_f

"v_project x y z": where a point of the level is drawn, in pixels of the window (the jka MCP server crops
screenshots around it). "project x y" or "project behind".
=================
*/
static void CG_Project_f( void ) {
	const refdef_t	*rd = &cg.refdef;
	vec3_t			point, d;
	float			z;
	int				i;

	for ( i = 0; i < 3; i++ ) {
		point[i] = atof( CG_Argv( i + 1 ) );
	}
	VectorSubtract( point, rd->vieworg, d );
	z = DotProduct( d, rd->viewaxis[0] );
	if ( z <= 0.001f || rd->fov_x <= 0.0f || rd->fov_y <= 0.0f ) {
		trap->Print( "project behind\n" );
		return;
	}
	trap->Print( "project %.1f %.1f\n",
		rd->x + rd->width * 0.5f * ( 1.0f - DotProduct( d, rd->viewaxis[1] ) / ( z * tanf( DEG2RAD( rd->fov_x * 0.5f ) ) ) ),
		rd->y + rd->height * 0.5f * ( 1.0f - DotProduct( d, rd->viewaxis[2] ) / ( z * tanf( DEG2RAD( rd->fov_y * 0.5f ) ) ) ) );
}

/*
=================
CG_ScoresDown_f

=================
*/
static void CG_ScoresDown_f( void ) {

	// twice quickly keeps the scoreboard open, with the mouse free for its rows (hud/cg_scores.c)
	if ( !CG_ScoresPress() ) {
		return;
	}
	CG_BuildSpectatorString();
	if ( cg.scoresRequestTime + 2000 < cg.time ) {
		// the scores are more than two seconds out of data,
		// so request new ones
		cg.scoresRequestTime = cg.time;
		trap->SendClientCommand( "score" );

		// leave the current scores up if they were already
		// displayed, but if this is the first hit, clear them out
		if ( !cg.showScores ) {
			cg.showScores = qtrue;
			cg.numScores = 0;
		}
	} else {
		// show the cached contents even if they just pressed if it
		// is within two seconds
		cg.showScores = qtrue;
	}
}

/*
=================
CG_ScoresUp_f

=================
*/
static void CG_ScoresUp_f( void ) {
	CG_ScoresRelease();
	if ( CG_ScoresKept() ) {
		return;
	}
	if ( cg.showScores ) {
		cg.showScores = qfalse;
		cg.scoreFadeTime = cg.time;
	}
}

/*
=================
CG_Key_f

v_cgKey <key> [up|char]: a key or a button of the mouse for the cgame, or with char a letter by its code, as the engine hands one over while the cgame
has the keys (the chat box, the card of a player, the scoreboard that is kept). For a script in place of a
hand, as v_uiKey is for the menus. By name (esc, tab, enter, mouse1, mouse2, wheelup, wheeldown, pgup, pgdn) or
by its number.
=================
*/
static void CG_Key_f( void ) {
	static const struct {
		const char	*name;
		int			key;
	} names[] = {
		{ "esc", A_ESCAPE }, { "tab", A_TAB }, { "enter", A_ENTER }, { "mouse1", A_MOUSE1 }, { "mouse2", A_MOUSE2 },
		{ "wheelup", A_MWHEELUP }, { "wheeldown", A_MWHEELDOWN }, { "pgup", A_PAGE_UP }, { "pgdn", A_PAGE_DOWN },
	};
	const char	*arg = CG_Argv( 1 );
	int			key = atoi( arg );
	size_t		i;

	for ( i = 0; i < ARRAY_LEN( names ); i++ ) {
		if ( !Q_stricmp( arg, names[i].name ) ) {
			key = names[i].key;
		}
	}
	if ( key <= 0 || key >= MAX_KEYS || !( trap->Key_GetCatcher() & KEYCATCH_CGAME ) ) {
		return;
	}
	if ( !Q_stricmp( CG_Argv( 2 ), "char" ) ) {
		CG_KeyEvent( key | K_CHAR_FLAG, qtrue );		// a letter that was typed, by its code
		return;
	}
	CG_KeyEvent( key, (qboolean)( Q_stricmp( CG_Argv( 2 ), "up" ) != 0 ) );
}

/*
=================
CG_Mouse_f

v_cgMouse <x> <y>: the pointer of the cgame to that place of the 640 x 480 of the HUD, while the cgame has the
keys. For a script, with v_cgKey mouse1 for the click, as v_uiMouse is for the menus.
=================
*/
static void CG_Mouse_f( void ) {
	if ( trap->Cmd_Argc() < 3 || !( trap->Key_GetCatcher() & KEYCATCH_CGAME ) ) {
		return;
	}
	cgs.cursorX = atoi( CG_Argv( 1 ) );
	cgs.cursorY = atoi( CG_Argv( 2 ) );
}

void CG_ClientList_f( void )
{
	clientInfo_t *ci;
	int i;
	int count = 0;

	for( i = 0; i < MAX_CLIENTS; i++ )
	{
		ci = &cgs.clientinfo[ i ];
		if( !ci->infoValid )
			continue;

		switch( ci->team )
		{
		case TEAM_FREE:
			Com_Printf( "%2d " S_COLOR_YELLOW "F   " S_COLOR_WHITE "%s" S_COLOR_WHITE "%s\n", i, ci->name, (ci->botSkill != -1) ? " (bot)" : "" );
			break;

		case TEAM_RED:
			Com_Printf( "%2d " S_COLOR_RED "R   " S_COLOR_WHITE "%s" S_COLOR_WHITE "%s\n", i,
				ci->name, (ci->botSkill != -1) ? " (bot)" : "" );
			break;

		case TEAM_BLUE:
			Com_Printf( "%2d " S_COLOR_BLUE "B   " S_COLOR_WHITE "%s" S_COLOR_WHITE "%s\n", i,
				ci->name, (ci->botSkill != -1) ? " (bot)" : "" );
			break;

		default:
		case TEAM_SPECTATOR:
			Com_Printf( "%2d " S_COLOR_YELLOW "S   " S_COLOR_WHITE "%s" S_COLOR_WHITE "%s\n", i, ci->name, (ci->botSkill != -1) ? " (bot)" : "" );
			break;
		}

		count++;
	}

	Com_Printf( "Listed %2d clients\n", count );
}


static void CG_TellTarget_f( void ) {
	int		clientNum;
	char	command[MAX_SAY_TEXT+10];
	char	message[MAX_SAY_TEXT];

	clientNum = CG_CrosshairPlayer();
	if ( clientNum == -1 ) {
		return;
	}

	trap->Cmd_Args( message, sizeof(message) );
	Com_sprintf( command, sizeof(command), "tell %i %s", clientNum, message );
	trap->SendClientCommand( command );
}

static void CG_TellAttacker_f( void ) {
	int		clientNum;
	char	command[MAX_SAY_TEXT + 10];
	char	message[MAX_SAY_TEXT];

	clientNum = CG_LastAttacker();
	if ( clientNum == -1 ) {
		return;
	}

	trap->Cmd_Args( message, sizeof(message) );
	Com_sprintf( command, sizeof(command), "tell %i %s", clientNum, message );
	trap->SendClientCommand( command );
}

/*
==================
CG_StartOrbit_f
==================
*/

static void CG_StartOrbit_f( void ) {
	char var[MAX_TOKEN_CHARS];

	trap->Cvar_VariableStringBuffer( "developer", var, sizeof( var ) );
	if ( !atoi(var) ) {
		return;
	}
	if (cg_cameraOrbit.value != 0) {
		trap->Cvar_Set ("cg_cameraOrbit", "0");
		trap->Cvar_Set("cg_thirdPerson", "0");
	} else {
		trap->Cvar_Set("cg_cameraOrbit", "5");
		trap->Cvar_Set("cg_thirdPerson", "1");
		trap->Cvar_Set("cg_thirdPersonAngle", "0");
		trap->Cvar_Set("cg_thirdPersonRange", "100");
	}
}

void CG_SiegeBriefingDisplay(int team, int dontshow);
static void CG_SiegeBriefing_f(void)
{
	int team;

	if (cgs.gametype != GT_SIEGE)
	{ //Cannot be displayed unless in this gametype
		return;
	}

	team = cg.predictedPlayerState.persistant[PERS_TEAM];

	if (team != SIEGETEAM_TEAM1 &&
		team != SIEGETEAM_TEAM2)
	{ //cannot be displayed if not on a valid team
		return;
	}

	CG_SiegeBriefingDisplay(team, 0);
}

static void CG_SiegeCvarUpdate_f(void)
{
	int team;

	if (cgs.gametype != GT_SIEGE)
	{ //Cannot be displayed unless in this gametype
		return;
	}

	team = cg.predictedPlayerState.persistant[PERS_TEAM];

	if (team != SIEGETEAM_TEAM1 &&
		team != SIEGETEAM_TEAM2)
	{ //cannot be displayed if not on a valid team
		return;
	}

	CG_SiegeBriefingDisplay(team, 1);
}

static void CG_SiegeCompleteCvarUpdate_f(void)
{
	if (cgs.gametype != GT_SIEGE)
	{ //Cannot be displayed unless in this gametype
		return;
	}

	// Set up cvars for both teams
	CG_SiegeBriefingDisplay(SIEGETEAM_TEAM1, 1);
	CG_SiegeBriefingDisplay(SIEGETEAM_TEAM2, 1);
}

static void CG_LoadHud_f( void ) {
	const char *hudSet = cg_hudFiles.string;
	if ( hudSet[0] == '\0' ) {
		hudSet = "ui/jahud.txt";
	}

	String_Init();
	Menu_Reset();
	CG_LoadMenus( hudSet );
}

typedef struct consoleCommand_s {
	const char	*cmd;
	void		(*func)(void);
} consoleCommand_t;

int cmdcmp( const void *a, const void *b ) {
	return Q_stricmp( (const char *)a, ((consoleCommand_t*)b)->cmd );
}

static consoleCommand_t	commands[] = {
	{ "+v_cursor",					CG_SelectCursorDown_f },
	{ "+v_snowball",				CG_SnowballDown_f },
	{ "v_flashlight",				CG_Flashlight_f },
	{ "v_firework",					CG_Firework_f },
	{ "v_confetti",					CG_Confetti_f },
	{ "v_balloon",					CG_Balloon_f },
	{ "v_sparkler",					CG_Sparkler_f },
	{ "v_instrument",				CG_Instrument_f },
	{ "v_campfire",					CG_Campfire_f },
	{ "v_lantern",					CG_Lantern_f },
	{ "v_candle",					CG_Candle_f },
	{ "v_lights",					CG_Lights_f },
	{ "v_skylantern",				CG_Skylantern_f },
	{ "v_glowstick",				CG_Glowstick_f },
	{ "+v_water",					CG_WaterDown_f },
	{ "+v_radial",					CG_RadialDown_f },
	{ "+scores",					CG_ScoresDown_f },
	{ "+v_voice",						CG_VoiceDown_f },
	{ "+v_voiceclan",					CG_VoiceClanDown_f },
	{ "-v_cursor",					CG_SelectCursorUp_f },
	{ "-v_snowball",				CG_SnowballUp_f },
	{ "-v_water",					CG_WaterUp_f },
	{ "-v_radial",					CG_RadialUp_f },
	{ "-scores",					CG_ScoresUp_f },
	{ "-v_voice",						CG_VoiceUp_f },
	{ "-v_voiceclan",					CG_VoiceClanUp_f },
	{ "admCmdEXE",					CG_JPAdmCmdExe_f },
	{ "admCmdNext",					CG_JPAdmCycleCmd_f },
	{ "admCmdPrev",					CG_JPAdmCycleCmd_f },
	{ "v_amkey",						CG_AuthCommand_f },
	{ "v_boombox",					CG_Boombox_f },
	{ "briefing",					CG_SiegeBriefing_f },
	{ "v_chatDrag",				CG_ChatDrag_f },
	{ "tay_emoji",				CG_ChatEmoji_f },
	{ "tay_cosmetics",			CG_Cosmetics_f },
	{ "v_chatOpen",				CG_ChatOpen_f },
	{ "v_commandmenu",				CG_CmdMenu_f },
	{ "v_tools",						CG_ToolWindow_f },
	{ "v_remaps_window",			CG_RemapsWindow_f },
	{ "v_cgKey",						CG_Key_f },
	{ "v_cgMouse",					CG_Mouse_f },
	{ "clientlist",					CG_ClientList_f },
	{ "cursor",						CG_SelectCursor_f },
	{ "forcenext",					CG_NextForcePower_f },
	{ "forceprev",					CG_PrevForcePower_f },
	{ "invnext",					CG_NextInventory_f },
	{ "invprev",					CG_PrevInventory_f },
	{ "loaddeferred",				CG_LoadDeferredPlayers },
	{ "v_modelArrived",				CG_ModelArrived_f },
	{ "v_modelbrowser",			CG_ModelStore_f },
	{ "v_rccar",					CG_RcCar_f },
	{ "v_spray",					CG_Spray_f },
	{ "v_emote",					CG_Emote_f },
	{ "v_pingpong",					CG_PingPong_f },
	{ "v_tennis",					CG_Tennis_f },
	{ "v_board",					CG_Board_f },
	{ "v_boardPicture",				CG_BoardPicture_f },
	{ "v_sprayPicture",				CG_SprayPicture_f },
	{ "v_sprayArrived",				CG_SprayArrived_f },
	{ "v_boardPasted",				CG_BoardPasted_f },
	{ "loadhud",					CG_LoadHud_f },
	{ "nextframe",					CG_TestModelNextFrame_f },
	{ "nextskin",					CG_TestModelNextSkin_f },
	{ "v_peers",						CG_PeerList_f },
	{ "v_notify_show",				CG_Notify_f },
	{ "playerNext",					CG_JPAdmCyclePlayer_f },
	{ "playerPrev",					CG_JPAdmCyclePlayer_f },
	{ "pluginDisable",				CG_JPPluginDisable_f },
	{ "prevframe",					CG_TestModelPrevFrame_f },
	{ "prevskin",					CG_TestModelPrevSkin_f },
	{ "reloadReplier",				CG_JPReloadReplier_f },
	{ "v_scores_pick",				CG_ScoresPick_f },
	{ "v_scopezoom",				CG_ScopeZoom_f },
	{ "v_photo",					CG_Photo_f },
	{ "showPlayerID",				CG_JPShowPlayerID_f },
	{ "siegeCompleteCvarUpdate",	CG_SiegeCompleteCvarUpdate_f },
	{ "siegeCvarUpdate",			CG_SiegeCvarUpdate_f },
	{ "sizedown",					CG_SizeDown_f },
	{ "sizeup",						CG_SizeUp_f },
	{ "startOrbit",					CG_StartOrbit_f },
	{ "v_status_test",				CG_StatusTest_f },
	{ "v_statuses",					CG_StatusList_f },
	{ "tcmd",						CG_TargetCommand_f },
	{ "tell_attacker",				CG_TellAttacker_f },
	{ "tell_target",				CG_TellTarget_f },
	{ "testgun",					CG_TestGun_f },
	{ "testmodel",					CG_TestModel_f },
	{ "viewpos",					CG_Viewpos_f },
	{ "v_levelDump",				CG_LevelDump_f },
	{ "v_project",					CG_Project_f },
	{ "v_sliceTest",				CG_SliceTest_f },
	{ "v_saberScarTest",			CG_SaberScarTest_f },
	{ "v_fxTest",					CG_FxTest_f },
	{ "v_ragDump",				CG_RagDump_f },
	{ "v_voice_devices",				CG_VoiceDevices_f },
	{ "v_voice_mute",					CG_VoiceMute_f },
	{ "v_voice_status",				CG_VoiceStatus_f },
	{ "v_voice_test",					CG_VoiceTest_f },
	{ "v_voice_unmute",				CG_VoiceUnmute_f },
	{ "weapnext",					CG_NextWeapon_f },
	{ "weapon",						CG_Weapon_f },
	{ "weaponclean",				CG_WeaponClean_f },
	{ "weapprev",					CG_PrevWeapon_f },
};

static const size_t numCommands = ARRAY_LEN( commands );

/*
=================
CG_ConsoleCommand

The string has been tokenized and can be retrieved with
Cmd_Argc() / Cmd_Argv()
=================
*/
qboolean CG_ConsoleCommand( void ) {
	consoleCommand_t	*command = NULL;

	// JA+: admin gun
	if ( CG_JPGunCommand( CG_Argv( 0 ) ) )
		return qtrue;

	command = (consoleCommand_t *)Q_LinearSearch( CG_Argv( 0 ), commands, numCommands, sizeof( commands[0] ), cmdcmp );

	if ( !command || !command->func )
		return qfalse;

	command->func();
	return qtrue;
}

static const char *gcmds[] = {
	"addbot",
	"callteamvote",
	"callvote",
	"duelteam",
	"follow",
	"follownext",
	"followprev",
	"forcechanged",
	"give",
	"god",
	"kill",
	"levelshot",
	"loaddefered",
	"noclip",
	"notarget",
	"NPC",
	"say",
	"say_team",
	"setviewpos",
	"siegeclass",
	"stats",
	//"stopfollow",
	"team",
	"teamtask",
	"teamvote",
	"tell",
	"voice_cmd",
	"vote",
	"where",
	"zoom"
};
static const size_t numgcmds = ARRAY_LEN( gcmds );

// JA+: the commands of the server module, the client plugin adds them for tab completion
static const char *jpgcmds[] = {
	"amAltDim", "amban", "amcolor", "amdenyvote", "amDMGs", "amdropsaber", "amempower", "amForceAltDim", "amforceteam",
	"amghost", "aminfo", "amkick", "amkillvote", "amknockmedown", "amlockteam", "amlogin", "amlogout", "ammap", "ammerc",
	"ammindtrick", "ammotd", "ammove", "amorigin", "ampoll", "amprotect", "ampsay", "amrename", "amsay", "amseeGhost",
	"amShowMotd", "amsilence", "amslap", "amsleep", "amstatus", "amtele", "amtelemark", "amUnForceAltDim", "amunsilence",
	"amvstr", "amwake", "amwhois", "clanpass", "clansay", "clanwhois", "duelWhois",
	"engage_FullForceDuel", "ignore", "immortal", "jetpack", "refuseTele", "sabercolor", "say_team_mod", "toggleFlame",
	"ui_macroenable", "ui_macroscan",
};
static const size_t numjpgcmds = ARRAY_LEN( jpgcmds );

/*
=================
CG_InitConsoleCommands

Let the client system know about all of our commands
so it can perform tab completion
=================
*/
void CG_InitConsoleCommands( void ) {
	size_t i;

	for ( i = 0; i < numCommands; i++ )
		trap->AddCommand( commands[i].cmd );

	//
	// the game server will interpret these commands, which will be automatically
	// forwarded to the server after they are not recognized locally
	//
	for( i = 0; i < numgcmds; i++ )
		trap->AddCommand( gcmds[i] );

	for ( i = 0; i < numjpgcmds; i++ )
		trap->AddCommand( jpgcmds[i] );
}
