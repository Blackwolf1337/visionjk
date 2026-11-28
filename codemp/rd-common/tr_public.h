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

#ifndef TR_PUBLIC_H
#define TR_PUBLIC_H

#include "../rd-common/tr_types.h"
#include "../qcommon/MiniHeap.h"
#include "../qcommon/qcommon.h"
#include "../ghoul2/ghoul2_shared.h"

#define	REF_API_VERSION 9

//
// these are the functions exported by the refresh module
//

typedef struct refexport_s {
	// called before the library is unloaded
	// if the system is just reconfiguring, pass destroyWindow = qfalse,
	// which will keep the screen from flashing to the desktop.
	void				(*Shutdown)								( qboolean destroyWindow, qboolean restarting );

	// All data that will be used in a level should be
	// registered before rendering any frames to prevent disk hits,
	// but they can still be registered at a later time
	// if necessary.
	//
	// BeginRegistration makes any existing media pointers invalid
	// and returns the current gl configuration, including screen width
	// and height, which can be used by the client to intelligently
	// size display elements
	void				(*BeginRegistration)					( glconfig_t *config );
	qhandle_t			(*RegisterModel)						( const char *name );
	qhandle_t			(*RegisterServerModel)					( const char *name );
	qhandle_t			(*RegisterSkin)							( const char *name );
	qhandle_t			(*RegisterServerSkin)					( const char *name );
	qhandle_t			(*RegisterShader)						( const char *name );
	qhandle_t			(*RegisterShaderNoMip)					( const char *name );
	const char *		(*ShaderNameFromIndex)					( int index );
	void				(*LoadWorld)							( const char *name );

	// the vis data is a large enough block of data that we go to the trouble
	// of sharing it with the clipmodel subsystem
	void				(*SetWorldVisData)						( const byte *vis );

	// EndRegistration will draw a tiny polygon with each texture, forcing
	// them to be loaded into card memory
	void				(*EndRegistration)						( void );

	// a scene is built up by calls to R_ClearScene and the various R_Add functions.
	// Nothing is drawn until R_RenderScene is called.
	void				(*ClearScene)							( void );
	void				(*ClearDecals)							( void );
	void				(*AddRefEntityToScene)					( const refEntity_t *re );
	void				(*AddMiniRefEntityToScene)				( const miniRefEntity_t *re );
	void				(*AddPolyToScene)						( qhandle_t hShader , int numVerts, const polyVert_t *verts, int num );
	void				(*AddDecalToScene)						( qhandle_t shader, const vec3_t origin, const vec3_t dir, float orientation, float r, float g, float b, float a, qboolean alphaFade, float radius, qboolean temporary );
	int					(*LightForPoint)						( vec3_t point, vec3_t ambientLight, vec3_t directedLight, vec3_t lightDir );
	void				(*AddLightToScene)						( const vec3_t org, float intensity, float r, float g, float b );
	void				(*AddAdditiveLightToScene)				( const vec3_t org, float intensity, float r, float g, float b );

	void				(*RenderScene)							( const refdef_t *fd );

	void				(*SetColor)								( const float *rgba );	// NULL = 1,1,1,1
	void				(*DrawStretchPic)						( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader );	// 0 = white
	void				(*DrawRotatePic)						( float x, float y, float w, float h, float s1, float t1, float s2, float t2, float a1, qhandle_t hShader );	// 0 = white
	void				(*DrawRotatePic2)						( float x, float y, float w, float h, float s1, float t1, float s2, float t2, float a1, qhandle_t hShader );	// 0 = white

	// Draw images for cinematic rendering, pass as 32 bit rgba
	void				(*DrawStretchRaw)						( int x, int y, int w, int h, int cols, int rows, const byte *data, int client, qboolean dirty );
	void				(*UploadCinematic)						( int cols, int rows, const byte *data, int client, qboolean dirty );

	void				(*BeginFrame)							( stereoFrame_t stereoFrame );

	// if the pointers are not NULL, timing info will be returned
	void				(*EndFrame)								( int *frontEndMsec, int *backEndMsec );


	int					(*MarkFragments)						( int numPoints, const vec3_t *points, const vec3_t projection, int maxPoints, vec3_t pointBuffer, int maxFragments, markFragment_t *fragmentBuffer );

	int					(*LerpTag)								( orientation_t *tag,  qhandle_t model, int startFrame, int endFrame, float frac, const char *tagName );
	void				(*ModelBounds)							( qhandle_t model, vec3_t mins, vec3_t maxs );
	void				(*ModelBoundsRef)						( refEntity_t *model, vec3_t mins, vec3_t maxs );

	qhandle_t			(*RegisterFont)							( const char *fontName );
	int					(*Font_StrLenPixels)					( const char *text, const int iFontIndex, const float scale );
	int					(*Font_StrLenChars)						( const char *text );
	int					(*Font_HeightPixels)					( const int iFontIndex, const float scale );
	void				(*Font_DrawString)						( int ox, int oy, const char *text, const float *rgba, const int setIndex, int iCharLimit, const float scale );
	qboolean			(*Language_IsAsian)						( void );
	qboolean			(*Language_UsesSpaces)					( void );
	unsigned int		(*AnyLanguage_ReadCharFromString)		( const char *psText, int *piAdvanceCount, qboolean *pbIsTrailingPunctuation/* = NULL*/ );

	void				(*RemapShader)							( const char *oldShader, const char *newShader, const char *offsetTime );
	qboolean			(*GetEntityToken)						( char *buffer, int size );
	qboolean			(*inPVS)								( const vec3_t p1, const vec3_t p2, byte *mask );

	void				(*GetLightStyle)						( int style, color4ub_t color );
	void				(*SetLightStyle)						( int style, int color );

	void				(*GetBModelVerts)						( int bmodelIndex, vec3_t *vec, vec3_t normal );

	// These were missing in 1.01, had direct access to renderer backend
	void				(*SetRangedFog)							( float range );
	void				(*SetRefractionProperties)				( float distortionAlpha, float distortionStretch, qboolean distortionPrePost, qboolean distortionNegate );
	float				(*GetDistanceCull)						( void );
	void				(*GetRealRes)							( int *w, int *h );
	void				(*AutomapElevationAdjustment)			( float newHeight );
	qboolean			(*InitializeWireframeAutomap)			( void );
	void				(*AddWeatherZone)						( vec3_t mins, vec3_t maxs );
	void				(*WorldEffectCommand)					( const char *command );
	void				(*RegisterMedia_LevelLoadBegin)			( const char *psMapName, ForceReload_e eForceReload );
	void				(*RegisterMedia_LevelLoadEnd)			( void );
	int					(*RegisterMedia_GetLevel)				( void );
	qboolean			(*RegisterImages_LevelLoadEnd)			( void );
	qboolean			(*RegisterModels_LevelLoadEnd)			( qboolean bDeleteEverythingNotUsedThisLevel );

	// AVI recording
	void				(*TakeVideoFrame)						( int h, int w, byte* captureBuffer, byte *encodeBuffer, qboolean motionJpeg );

	// G2 stuff
	void				(*InitSkins)							( void );
	void				(*InitShaders)							( qboolean server );
	void				(*SVModelInit)							( void );
	void				(*HunkClearCrap)						( void );

	// G2API
	int					(*G2API_AddBolt)						( CGhoul2Info_v &ghoul2, const int modelIndex, const char *boneName );
	int					(*G2API_AddBoltSurfNum)					( CGhoul2Info *ghlInfo, const int surfIndex );
	int					(*G2API_AddSurface)						( CGhoul2Info *ghlInfo, int surfaceNumber, int polyNumber, float BarycentricI, float BarycentricJ, int lod );
	void				(*G2API_AnimateG2ModelsRag)				( CGhoul2Info_v &ghoul2, int AcurrentTime, CRagDollUpdateParams *params );
	qboolean			(*G2API_AttachEnt)						( int *boltInfo, CGhoul2Info_v& ghoul2, int modelIndex, int toBoltIndex, int entNum, int toModelNum );
	qboolean			(*G2API_AttachG2Model)					( CGhoul2Info_v &ghoul2From, int modelFrom, CGhoul2Info_v &ghoul2To, int toBoltIndex, int toModel );
	void				(*G2API_AttachInstanceToEntNum)			( CGhoul2Info_v &ghoul2, int entityNum, qboolean server );
	void				(*G2API_AbsurdSmoothing)				( CGhoul2Info_v &ghoul2, qboolean status );
	void				(*G2API_BoltMatrixReconstruction)		( qboolean reconstruct );
	void				(*G2API_BoltMatrixSPMethod)				( qboolean spMethod );
	void				(*G2API_CleanEntAttachments)			( void );
	void				(*G2API_CleanGhoul2Models)				( CGhoul2Info_v **ghoul2Ptr );
	void				(*G2API_ClearAttachedInstance)			( int entityNum );
	void				(*G2API_CollisionDetect)				( CollisionRecord_t *collRecMap, CGhoul2Info_v &ghoul2, const vec3_t angles, const vec3_t position, int frameNumber, int entNum, vec3_t rayStart, vec3_t rayEnd, vec3_t scale, IHeapAllocator *G2VertSpace, int traceFlags, int useLod, float fRadius );
	void				(*G2API_CollisionDetectCache)			( CollisionRecord_t *collRecMap, CGhoul2Info_v &ghoul2, const vec3_t angles, const vec3_t position, int frameNumber, int entNum, vec3_t rayStart, vec3_t rayEnd, vec3_t scale, IHeapAllocator *G2VertSpace, int traceFlags, int useLod, float fRadius );
	int					(*G2API_CopyGhoul2Instance)				( CGhoul2Info_v &g2From, CGhoul2Info_v &g2To, int modelIndex );
	void				(*G2API_CopySpecificG2Model)			( CGhoul2Info_v &ghoul2From, int modelFrom, CGhoul2Info_v &ghoul2To, int modelTo );
	qboolean			(*G2API_DetachG2Model)					( CGhoul2Info *ghlInfo );
	qboolean			(*G2API_DoesBoneExist)					( CGhoul2Info_v& ghoul2, int modelIndex, const char *boneName );
	void				(*G2API_DuplicateGhoul2Instance)		( CGhoul2Info_v &g2From, CGhoul2Info_v **g2To );
	void				(*G2API_FreeSaveBuffer)					( char *buffer );
	qboolean			(*G2API_GetAnimFileName)				( CGhoul2Info *ghlInfo, char **filename );
	char *				(*G2API_GetAnimFileNameIndex)			( qhandle_t modelIndex );
	qboolean			(*G2API_GetAnimRange)					( CGhoul2Info *ghlInfo, const char *boneName, int *startFrame, int *endFrame );
	qboolean			(*G2API_GetBoltMatrix)					( CGhoul2Info_v &ghoul2, const int modelIndex, const int boltIndex, mdxaBone_t *matrix, const vec3_t angles, const vec3_t position, const int frameNum, qhandle_t *modelList, vec3_t scale );
	qboolean			(*G2API_GetBoneAnim)					( CGhoul2Info_v& ghoul2, int modelIndex, const char *boneName, const int currentTime, float *currentFrame, int *startFrame, int *endFrame, int *flags, float *animSpeed, qhandle_t *modelList );
	int					(*G2API_GetBoneIndex)					( CGhoul2Info *ghlInfo, const char *boneName );
	int					(*G2API_GetGhoul2ModelFlags)			( CGhoul2Info *ghlInfo );
	char *				(*G2API_GetGLAName)						( CGhoul2Info_v &ghoul2, int modelIndex );
	const char *		(*G2API_GetModelName)					( CGhoul2Info_v& ghoul2, int modelIndex );
	int					(*G2API_GetParentSurface)				( CGhoul2Info *ghlInfo, const int index );
	qboolean			(*G2API_GetRagBonePos)					( CGhoul2Info_v &ghoul2, const char *boneName, vec3_t pos, vec3_t entAngles, vec3_t entPos, vec3_t entScale );
	int					(*G2API_GetSurfaceIndex)				( CGhoul2Info *ghlInfo, const char *surfaceName );
	char *				(*G2API_GetSurfaceName)					( CGhoul2Info_v& ghlInfo, int modelIndex, int surfNumber );
	int					(*G2API_GetSurfaceOnOff)				( CGhoul2Info *ghlInfo, const char *surfaceName );
	int					(*G2API_GetSurfaceRenderStatus)			( CGhoul2Info_v& ghoul2, int modelIndex, const char *surfaceName );
	int					(*G2API_GetTime)						( int argTime );
	int					(*G2API_Ghoul2Size)						( CGhoul2Info_v &ghoul2 );
	void				(*G2API_GiveMeVectorFromMatrix)			( mdxaBone_t *boltMatrix, Eorientations flags, vec3_t vec );
	qboolean			(*G2API_HasGhoul2ModelOnIndex)			( CGhoul2Info_v **ghlRemove, const int modelIndex );
	qboolean			(*G2API_HaveWeGhoul2Models)				( CGhoul2Info_v &ghoul2 );
	qboolean			(*G2API_IKMove)							( CGhoul2Info_v &ghoul2, int time, sharedIKMoveParams_t *params );
	int					(*G2API_InitGhoul2Model)				( CGhoul2Info_v **ghoul2Ptr, const char *fileName, int modelIndex, qhandle_t customSkin, qhandle_t customShader, int modelFlags, int lodBias );
	qboolean			(*G2API_IsGhoul2InfovValid)				( CGhoul2Info_v& ghoul2 );
	qboolean			(*G2API_IsPaused)						( CGhoul2Info *ghlInfo, const char *boneName );
	void				(*G2API_ListBones)						( CGhoul2Info *ghlInfo, int frame );
	void				(*G2API_ListSurfaces)					( CGhoul2Info *ghlInfo );
	void				(*G2API_LoadGhoul2Models)				( CGhoul2Info_v &ghoul2, char *buffer );
	void				(*G2API_LoadSaveCodeDestructGhoul2Info)	( CGhoul2Info_v &ghoul2 );
	qboolean			(*G2API_OverrideServerWithClientData)	( CGhoul2Info_v& serverInstance, int modelIndex );
	qboolean			(*G2API_PauseBoneAnim)					( CGhoul2Info *ghlInfo, const char *boneName, const int currentTime );
	qhandle_t			(*G2API_PrecacheGhoul2Model)			( const char *fileName );
	qboolean			(*G2API_RagEffectorGoal)				( CGhoul2Info_v &ghoul2, const char *boneName, vec3_t pos );
	qboolean			(*G2API_RagEffectorKick)				( CGhoul2Info_v &ghoul2, const char *boneName, vec3_t velocity );
	qboolean			(*G2API_RagForceSolve)					( CGhoul2Info_v &ghoul2, qboolean force );
	qboolean			(*G2API_RagPCJConstraint)				( CGhoul2Info_v &ghoul2, const char *boneName, vec3_t min, vec3_t max );
	qboolean			(*G2API_RagPCJGradientSpeed)			( CGhoul2Info_v &ghoul2, const char *boneName, const float speed );
	qboolean			(*G2API_RemoveBolt)						( CGhoul2Info *ghlInfo, const int index );
	qboolean			(*G2API_RemoveBone)						( CGhoul2Info_v& ghoul2, int modelIndex, const char *boneName );
	qboolean			(*G2API_RemoveGhoul2Model)				( CGhoul2Info_v **ghlRemove, const int modelIndex );
	qboolean			(*G2API_RemoveGhoul2Models)				( CGhoul2Info_v **ghlRemove );
	qboolean			(*G2API_RemoveSurface)					( CGhoul2Info *ghlInfo, const int index );
	void				(*G2API_ResetRagDoll)					( CGhoul2Info_v &ghoul2 );
	qboolean			(*G2API_SaveGhoul2Models)				( CGhoul2Info_v &ghoul2, char **buffer, int *size );
	void				(*G2API_SetBoltInfo)					( CGhoul2Info_v &ghoul2, int modelIndex, int boltInfo );
	qboolean			(*G2API_SetBoneAngles)					( CGhoul2Info_v &ghoul2, const int modelIndex, const char *boneName, const vec3_t angles, const int flags, const Eorientations up, const Eorientations left, const Eorientations forward, qhandle_t *modelList, int blendTime, int currentTime  );
	qboolean			(*G2API_SetBoneAnglesIndex)				( CGhoul2Info *ghlInfo, const int index, const vec3_t angles, const int flags, const Eorientations yaw, const Eorientations pitch, const Eorientations roll, qhandle_t *modelList, int blendTime, int currentTime );
	qboolean			(*G2API_SetBoneAnglesMatrix)			( CGhoul2Info *ghlInfo, const char *boneName, const mdxaBone_t &matrix, const int flags, qhandle_t *modelList, int blendTime, int currentTime );
	qboolean			(*G2API_SetBoneAnglesMatrixIndex)		( CGhoul2Info *ghlInfo, const int index, const mdxaBone_t &matrix, const int flags, qhandle_t *modelList, int blendTime, int currentTime );
	qboolean			(*G2API_SetBoneAnim)					( CGhoul2Info_v &ghoul2, const int modelIndex, const char *boneName, const int startFrame, const int endFrame, const int flags, const float animSpeed, const int currentTime, const float setFrame /*= -1*/, const int blendTime /*= -1*/ );
	qboolean			(*G2API_SetBoneAnimIndex)				( CGhoul2Info *ghlInfo, const int index, const int startFrame, const int endFrame, const int flags, const float animSpeed, const int currentTime, const float setFrame, const int blendTime );
	qboolean			(*G2API_SetBoneIKState)					( CGhoul2Info_v &ghoul2, int time, const char *boneName, int ikState, sharedSetBoneIKStateParams_t *params );
	qboolean			(*G2API_SetGhoul2ModelFlags)			( CGhoul2Info *ghlInfo, const int flags );
	void				(*G2API_SetGhoul2ModelIndexes)			( CGhoul2Info_v &ghoul2, qhandle_t *modelList, qhandle_t *skinList );
	qboolean			(*G2API_SetLodBias)						( CGhoul2Info *ghlInfo, int lodBias );
	qboolean			(*G2API_SetNewOrigin)					( CGhoul2Info_v &ghoul2, const int boltIndex );
	void				(*G2API_SetRagDoll)						( CGhoul2Info_v &ghoul2, CRagDollParams *parms );
	qboolean			(*G2API_SetRootSurface)					( CGhoul2Info_v &ghoul2, const int modelIndex, const char *surfaceName );
	qboolean			(*G2API_SetShader)						( CGhoul2Info *ghlInfo, qhandle_t customShader );
	qboolean			(*G2API_SetSkin)						( CGhoul2Info_v& ghoul2, int modelIndex, qhandle_t customSkin, qhandle_t renderSkin );
	qboolean			(*G2API_SetSurfaceOnOff)				( CGhoul2Info_v &ghoul2, const char *surfaceName, const int flags );
	void				(*G2API_SetTime)						( int currentTime, int clock );
	qboolean			(*G2API_SkinlessModel)					( CGhoul2Info_v& ghoul2, int modelIndex );
	qboolean			(*G2API_StopBoneAngles)					( CGhoul2Info *ghlInfo, const char *boneName );
	qboolean			(*G2API_StopBoneAnglesIndex)			( CGhoul2Info *ghlInfo, const int index );
	qboolean			(*G2API_StopBoneAnim)					( CGhoul2Info *ghlInfo, const char *boneName );
	qboolean			(*G2API_StopBoneAnimIndex)				( CGhoul2Info *ghlInfo, const int index );

	#ifdef _G2_GORE
	int					(*G2API_GetNumGoreMarks)				( CGhoul2Info_v& ghoul2, int modelIndex );
	void				(*G2API_AddSkinGore)					( CGhoul2Info_v &ghoul2, SSkinGoreData &gore );
	void				(*G2API_ClearSkinGore)					( CGhoul2Info_v &ghoul2 );
	#endif // _G2_GORE

	struct {
		float				(*Font_StrLenPixels)					( const char *text, const int iFontIndex, const float scale );
		// A character of the font with a fixed width, in a cell of the console: place and size of the cell are
		// pixels of the window. qfalse: there is no such font or it does not have the character, nothing is drawn.
		qboolean			(*Font_DrawMonoChar)					( int x, int y, int cellWidth, int cellHeight, unsigned int codePoint );
		// Text in the scene, from the TrueType font: polygons that are hidden by what is in front of them. The
		// first letter stands at origin on the line of the text, which runs along right; up and the height of a
		// letter are units of the level. A ^ with a digit colours what follows. Called between ClearScene and
		// RenderScene. qfalse and a width of 0: there is no such font.
		float				(*Font_Text3DWidth)						( const char *text, float height );
		qboolean			(*Font_Text3D)							( const vec3_t origin, const vec3_t right, const vec3_t up, float height, const char *text, const float *rgba );
		// A shader for a picture a module made itself, for polygons in the scene (see RE_RegisterSceneShader):
		// width and height are powers of two. flags: RGBA_SHADER_GLOW, it is added and glows. RGBA_SHADER_OVER,
		// nothing of the scene hides it. RGBA_SHADER_BEHIND, drawn before the others. Its files need no pk3, so it
		// is there on a pure server too.
		qhandle_t			(*RegisterShaderRGBA)					( const char *name, const byte *rgba, int width, int height, int flags );
		// The 2D that follows is drawn on a plane in the level, not flat on the screen: matrix takes a place of
		// the 2D grid to clip space (16 values, column by column). NULL: flat again.
		void				(*Set2DPlane)							( const float *matrix );
		// The scene of this frame is blurred where it is nearer or farther than focus (units of the level),
		// amount 0 to 1.
		void				(*SetDepthOfField)						( float focus, float amount );
		// The window has that size now, in pixels (the desktop resized it): the renderer draws in that size from
		// the next frame on and glconfig has it. Called between two frames. qfalse: the renderer can not, the
		// engine restarts it with a vid_restart.
		qboolean			(*WindowResized)						( int width, int height );
		// The view of the level of this frame is seen through the scope of a weapon (scopeEffect_t), until the next
		// frame. NULL only asks. qfalse: this renderer does not have it, the cgame draws the scope itself.
		qboolean			(*SetScopeEffect)						( const scopeEffect_t *fx );
		// The view of the level of this frame bends, flashes and is coloured as screenEffect_t says, until the next
		// frame. NULL only asks. qfalse: this renderer does not have it.
		qboolean			(*SetScreenEffect)						( const screenEffect_t *fx );
		// What was looked for under prefix (a path ending with /) and not found is looked for again: models,
		// skins, shaders whose image was missing. The file system has a pak more (client/cl_models.cpp).
		void				(*ForgetMissing)						( const char *prefix );
		// A picture file of the game (tga, png, jpg) for a module, in width x height RGBA, its sides kept and centred:
		// where it does not reach the alpha is 0. qfalse: there is no such picture.
		qboolean			(*LoadImageFit)							( const char *name, byte *rgba, int width, int height );
		// Pieces of water for the scene of this frame (liquidSegment_t), between ClearScene and RenderScene. NULL
		// only asks. qfalse: this renderer does not draw them, the cgame draws its water itself.
		qboolean			(*AddLiquid)							( const liquidSegment_t *segments, int count );
		// Wet places for the scene of this frame (wetSpot_t), between ClearScene and RenderScene. NULL only asks.
		// qfalse: this renderer does not draw them, the cgame draws its puddles as marks.
		qboolean			(*AddWet)								( const wetSpot_t *spots, int count );
		// The picture of a slot of the sprays (paintDecal_t, PAINT_SLOTS): a sheet of size x size RGBA, a power of two
		// up to PAINT_SHEET, copied. Returns the shader for marks with it (a decal, colour and alpha from the
		// vertices), 0 when it could not be made.
		qhandle_t			(*PaintImage)							( int slot, const byte *rgba, int size );
		// Sprayed pictures for the scene of this frame (paintDecal_t), between ClearScene and RenderScene. NULL only
		// asks. qfalse: this renderer does not draw them, the cgame draws marks.
		qboolean			(*AddPaint)								( const paintDecal_t *decals, int count );
		// Font_DrawString at a place in units that need not be whole (the letters of a TrueType font go on the
		// nearest pixel, a font of the game is cut to whole units)
		void				(*Font_DrawStringF)						( float ox, float oy, const char *text, const float *rgba, const int setIndex, int iCharLimit, const float scale );
		// The pixels the letters of a text cover when it is drawn at 0,0: box is left, top, right, bottom in units.
		// qfalse for a font of the game, which does not know them.
		qboolean			(*Font_InkBox)							( const char *text, const int setIndex, const float scale, float *box );
		// The material debug menu (materialParms_t of tr_types.h). A material is the one of a stage of a shader
		// text, named by the number of the stage in the text (materialStage_t sourceStage); all loaded shaders of
		// that name share it, and a change shows from the next frame on. NULL in a renderer without them.
		// The surface of the level a ray hits: start NULL is the middle of the last view of the level.
		qboolean			(*MaterialPick)							( const vec3_t start, const vec3_t end, materialPick_t *out );
		// The shaders as one handle per name, those the level uses (largest area first) or all loaded ones: handles
		// from first on, up to max of them, into out; answers how many there are.
		int					(*MaterialList)							( qboolean all, int first, qhandle_t *out, int max );
		// A loaded shader by name (any of its lightmap variants), 0 for none. It is never loaded by this.
		qhandle_t			(*MaterialFind)							( const char *name );
		qboolean			(*MaterialInfo)							( qhandle_t shader, materialInfo_t *out );
		// The material of a stage; a stage without one gives the empty material. qfalse: there is no such stage.
		qboolean			(*MaterialGet)							( qhandle_t shader, int sourceStage, materialParms_t *out );
		// Writes the fields of in that fields says (MATP_*); a stage without a material gets one.
		qboolean			(*MaterialSet)							( qhandle_t shader, int sourceStage, const materialParms_t *in, int fields );
		// The text of the shader with the materials it has now, and the shader file it came from ("" for a shader
		// without text). qfalse when it does not fit.
		qboolean			(*MaterialText)							( qhandle_t shader, char *buf, int size, char *file, int fileSize );
		// That text into shaders/zz_mat_<file>.oshader of the profile, read after the shader files from the next
		// level on; path is the file. qfalse and err when the text would not give the materials shown now.
		qboolean			(*MaterialSave)							( qhandle_t shader, char *path, int pathSize, char *err, int errSize );
		// Whether the shader is a lamp of the level, a face the renderer takes for a light (the shadows of the players
		// indoors, their lamp light, the dust in its light): mode 0 as the renderer finds it (glow stages,
		// q3map_surfacelight), 1 it gives light, as much as light says (units of q3map_surfacelight), 2 it gives none.
		// The shader keyword emissive; MaterialText and MaterialSave write it. The lamps of the level are made anew.
		qboolean			(*MaterialLight)						( qhandle_t shader, int mode, float light );
		// Light to judge materials by (lightOverride_t of tr_types.h), until it is called again; NULL: the light of
		// the level as it is. Kept over a change of level.
		void				(*SetLightOverride)						( const lightOverride_t *light );
		// Where the last view of the level was seen from and where it looked. qfalse before the first one.
		qboolean			(*LevelView)							( vec3_t origin, vec3_t forward );
		// The ray of that view through a point of the window, x and y from 0 (left, top) to 1: where it starts and its
		// direction, for a pick with the mouse (MaterialPick). qfalse before the first view.
		qboolean			(*LevelViewRay)							( float x, float y, vec3_t origin, vec3_t dir );
		// A picture of the debug menu of the client (its font atlas): slot 0 to UI_TEXTURES - 1, width x height
		// RGBA, sides powers of two; the same slot again takes the new pixels. Answers a shader for DrawTriangles2D
		// (colours of the vertices, alpha blended), 0 when it could not be made.
		qhandle_t			(*UiTexture)							( int slot, const byte *rgba, int width, int height );
		// Triangles in pixels of the window, x right and y down (xyz[2] is not used), with the picture of shader
		// and the colours of the vertices, cut to clip (left, top, right, bottom pixels, NULL none); drawn in the 2D
		// of this frame where the call comes, flat on the window also while the 2D is on a plane.
		void				(*DrawTriangles2D)						( const polyVert_t *verts, int numVerts, const int *indexes, int numIndexes, qhandle_t shader, const int *clip );
		// A tube of light from start to end for the scene of this frame (a saber blade), reaching range units from
		// the tube, colour 0 to 1, between ClearScene and RenderScene; it takes one of the dynamic lights.
		void				(*AddLineLightToScene)					( const vec3_t start, const vec3_t end, float range, float r, float g, float b );
		// A saber blade as the renderer draws it in 3D (a white core in a coloured glow, and the place it swept since a
		// moment ago) for the scene of this frame, between ClearScene and RenderScene; NULL: the cgame draws the flat
		// blade as before.
		void				(*AddSaberBladeToScene)					( const saberBlade3D_t *blade );
		// An entity drawn cut by plane (in the world: normal, distance; what lies on the side the normal points to is
		// kept), for the scene of this frame; otherwise as AddRefEntityToScene. NULL: the renderer cuts nothing.
		void				(*AddCutEntityToScene)					( const refEntity_t *ent, const float *plane );
		// The number of a bone in the skeleton of model modelIndex of a ghoul2 instance (-1: none), parent gets the
		// number of its parent (-1 for the root). NULL: the renderer has none.
		int					(*G2_BoneNumber)						( void *ghoul2, int modelIndex, const char *boneName, int *parent );
		// Bones of model modelIndex placed whole in the world (count 3x4 matrices in world, in the frame
		// G2API_GetBoltMatrix gives for the same angles, origin and scale); bones not listed follow their parent.
		// count 0 hands them all back to the animation. cut (or NULL): on the first call the cut of a part of a cut body
		// in the world (keeps the side the normal points to) and hidden[count] the bones of another part: each vertex
		// keeps the side it had in this first pose. NULL: the renderer has none.
		qboolean			(*G2_SetBonesWorld)						( void *ghoul2, int modelIndex, const vec3_t angles, const vec3_t origin, const vec3_t scale, int count, const int *bones, const float *world, const float *cut, const int *hidden );
		// What the device took for the parts of the last frames (gpuProfile_t of tr_types.h, the GPU profiler of the
		// client). qfalse: the device has no timestamps.
		qboolean			(*GpuProfile)							( gpuProfile_t *out );
		// Frosted glass: what the frame holds now inside the rect (coordinates of DrawStretchPic, radius of the
		// rounded corners in the same units) is drawn back blurred, as the backdrop of a panel drawn next. qtrue: it
		// will be (v_backdropBlur above 0 and a device that can), the caller may make its panel more transparent.
		qboolean			(*DrawBackdrop)							( float x, float y, float w, float h, float radius );
		// A burst of sparks simulated on the device (sparkBurst_t, v_gpuSparks) for the next frame. qfalse: not taken,
		// the caller plays its effect as before; NULL: the renderer has none.
		qboolean			(*EmitSparks)							( const sparkBurst_t *burst );
		// A point light at origin reaching radius that leaves only round the plane across axis, width the sine of
		// the angle out of it where most of it is gone (the ring of a thermal detonator); NULL: the renderer has none.
		void				(*AddBandLightToScene)					( const vec3_t origin, const vec3_t axis, float width, float radius, float r, float g, float b );
		// A point light for the scene of this frame with a say in whose shadows it has where the renderer traces the
		// shadows of the moving lights: shadows 0 the players and the level, 1 none, 2 the players alone, 3 the level
		// alone. The lights of effects of the level (client/cl_fxlight.cpp). owner: the Ghoul2 model (refEntity_t ghoul2)
		// whose body casts no shadow in it, NULL: none (a light in a body, the aura of a Force power). NULL: the
		// renderer has none.
		void				(*AddShadowLightToScene)				( const vec3_t origin, float radius, float r, float g, float b, int shadows, const void *owner );
		// Somebody stands in the grass of the level at origin, or a push of air goes over it: the surface sprites within
		// radius lean away from the spot and lie down, by force (0 to 1). Eight a scene; NULL: the renderer has none.
		void				(*AddGrassPushToScene)					( const vec3_t origin, float radius, float force );
		// The lamps of the level within radius of origin, the strongest for that place first, at most max. Returns how
		// many. NULL: the renderer has none.
		int					(*LampsNear)							( const vec3_t origin, float radius, levelLamp_t *out, int max );
		// The smoke of the scene of this frame as a volume (smokeVolume_t), between R_ClearScene and R_RenderScene;
		// NULL or no blobs: none. NULL as a function: the renderer has none.
		void				(*SetSmoke)								( const smokeVolume_t *smoke );
		// A portal of the portal gun (portalView_t) for the scene of this frame, between ClearScene and RenderScene:
		// drawn with the view through it from its partner while it is open, else with its rim and a swirl. NULL: the
		// renderer has none.
		void				(*AddPortalToScene)						( const portalView_t *portal );
		// A cone of light from origin along dir, angle degrees wide in all, reaching radius, with the shadows of the
		// players and the level; owner: the Ghoul2 model that holds it, which casts none in it (a flashlight). NULL:
		// the renderer has none.
		void				(*AddSpotLightToScene)					( const vec3_t origin, const vec3_t dir, float angle, float radius, float r, float g, float b, const void *owner );
	} ext;

} refexport_t;

//
// these are the functions imported by the refresh module
//
typedef struct refimport_s {
	void			(QDECL *Printf)						( int printLevel, const char *fmt, ...) __attribute__ ((format (printf, 2, 3)));
	void			(QDECL *Error)						( int errorLevel, const char *fmt, ...) NORETURN_PTR __attribute__ ((format (printf, 2, 3)));
	void			(QDECL *OPrintf)					( const char *fmt, ...) __attribute__ ((format (printf, 1, 2)));

	// milliseconds should only be used for profiling, never for anything game related. Get time from the refdef
	int				(*Milliseconds)						( void );

	// memory management (can use tr_subs)
	void *			(*Hunk_AllocateTempMemory)			( int size );
	void			(*Hunk_FreeTempMemory)				( void *buf );
	void *			(*Hunk_Alloc)						( int size, ha_pref preference );
	int				(*Hunk_MemoryRemaining)				( void );
	void *			(*Z_Malloc)							( int iSize, memtag_t eTag, qboolean bZeroit /*= qfalse*/, int iAlign /*= 4*/); // return memory NOT zero-filled by default
	void			(*Z_Free)							( void *ptr );
	int				(*Z_MemSize)						( memtag_t eTag );
	void			(*Z_MorphMallocTag)					( void *pvBuffer, memtag_t eDesiredTag );

	void			(*Cmd_ExecuteString)				( const char *text );
	int				(*Cmd_Argc)							( void );
	char *			(*Cmd_Argv)							( int arg );
	void			(*Cmd_ArgsBuffer)					( char *buffer, int bufferLength );
	void			(*Cmd_AddCommand)					( const char *cmd_name, xcommand_t function, const char *cmd_desc );
	void			(*Cmd_AddCommandList)				( const cmdList_t *cmdList );
	void			(*Cmd_RemoveCommand)				( const char *cmd_name );
	void			(*Cmd_RemoveCommandList)			( const cmdList_t *cmdList );
	cvar_t *		(*Cvar_Set)							( const char *var_name, const char *value );
	cvar_t *		(*Cvar_Get)							( const char *var_name, const char *value, uint32_t flags, const char *var_desc );
	cvar_t *		(*Cvar_SetValue)					( const char *name, float value );
	void			(*Cvar_CheckRange)					( cvar_t *cv, float minVal, float maxVal, qboolean shouldBeIntegral );
	void			(*Cvar_VariableStringBuffer)		( const char *var_name, char *buffer, int bufsize );
	char *			(*Cvar_VariableString)				( const char *var_name );
	float			(*Cvar_VariableValue)				( const char *var_name );
	int				(*Cvar_VariableIntegerValue)		( const char *var_name );
	qboolean		(*Sys_LowPhysicalMemory)			( void );
	const char *	(*SE_GetString)						( const char * psPackageAndStringReference );
	void			(*FS_FreeFile)						( void *buffer );
	void			(*FS_FreeFileList)					( char **fileList );
	int				(*FS_Read)							( void *buffer, int len, fileHandle_t f );
	long			(*FS_ReadFile)						( const char *qpath, void **buffer );
	void			(*FS_FCloseFile)					( fileHandle_t f );
	long			(*FS_FOpenFileRead)					( const char *qpath, fileHandle_t *file, qboolean uniqueFILE );
	fileHandle_t	(*FS_FOpenFileWrite)				( const char *qpath, qboolean safe );
	int				(*FS_FOpenFileByMode)				( const char *qpath, fileHandle_t *f, fsMode_t mode );
	qboolean		(*FS_FileExists)					( const char *file );
	int				(*FS_FileIsInPAK)					( const char *filename, int *pChecksum );
	char **			(*FS_ListFiles)						( const char *directory, const char *extension, int *numfiles );
	int				(*FS_Write)							( const void *buffer, int len, fileHandle_t f );
	void			(*FS_WriteFile)						( const char *qpath, const void *buffer, int size );
	void			(*CM_BoxTrace)						( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask, int capsule );
	void			(*CM_DrawDebugSurface)				( void (*drawPoly)(int color, int numPoints, float *points) );
	bool			(*CM_CullWorldBox)					( const cplane_t *frustum, const vec3pair_t bounds );
	byte *			(*CM_ClusterPVS)					( int cluster );
	int				(*CM_LeafArea)						( int leafnum );
	int				(*CM_LeafCluster)					( int leafnum );
	int				(*CM_PointLeafnum)					( const vec3_t p );
	int				(*CM_PointContents)					( const vec3_t p, clipHandle_t model );
	qboolean		(*Com_TheHunkMarkHasBeenMade)		( void );
	void			(*S_RestartMusic)					( void );
	qboolean		(*SND_RegisterAudio_LevelLoadEnd)	( qboolean bDeleteEverythingNotUsedThisLevel );
	e_status		(*CIN_RunCinematic)					( int handle );
	int				(*CIN_PlayCinematic)				( const char *arg0, int xpos, int ypos, int width, int height, int bits );
	void			(*CIN_UploadCinematic)				( int handle );
	void			(*CL_WriteAVIVideoFrame)			( const byte *imageBuffer, int size );

	// g2 data access
	char *			(*GetSharedMemory)					( void ); // cl.mSharedMemory

	// (c)g vm callbacks
	vm_t *			(*GetCurrentVM)						( void );
	qboolean		(*CGVMLoaded)						( void );
	int				(*CGVM_RagCallback)					( int callType );

	// window handling
	window_t		(*WIN_Init)                         ( const windowDesc_t *desc, glconfig_t *glConfig );
	void			(*WIN_Present)						( window_t *window );
	void            (*WIN_Shutdown)                     ( void );

	// gpvCachedMapDiskImage
	void *			(*CM_GetCachedMapDiskImage)			( void );
	void			(*CM_SetCachedMapDiskImage)			( void *ptr );
	// gbUsingCachedMapDataRightNow
	void			(*CM_SetUsingCache)					( qboolean usingCache );

	// even the server will have this, which is a singleton
	// so before assigning to this in R_Init, check if it's NULL!
	IHeapAllocator *(*GetG2VertSpaceServer)				( void );

	// Persistent data store
	bool			(*PD_Store)							( const char *name, const void *data, size_t size );
	const void *	(*PD_Load)							( const char *name, size_t *size );

	// rd-vulkan-vision: the window belongs to the engine, the renderer asks it for what Vulkan needs from it.
	// At the end of the table, the other renderers do not know them.
	int				(*WIN_VK_InstanceExtensions)		( const char **names, int maxNames );
	qboolean		(*WIN_VK_CreateSurface)				( void *instance, void *surface );
	void *			(*WIN_VK_GetInstanceProcAddr)		( void );

	// What the load of a level and a long frame were spent on (qcommon/com_load.cpp): around something that is
	// loaded, on the main thread. At the end of the table.
	void			(*LoadPush)							( const char *kind, const char *name );
	void			(*LoadPop)							( void );

	// Where a read of a file would get it from: 0 nowhere, 1 a pak (with the length of the file and the CRC-32 of
	// its contents), 2 a directory. FS_FileSource() of the engine, for the textures rd-vulkan-vision keeps.
	int				(*FS_FileSource)					( const char *qpath, int *length, int *fileCrc );

	// A TrueType font of this tree, read and checked by the engine (client/cl_font.cpp): 0 the one for the
	// characters the fonts of the game do not have, 1 the one with a fixed width. NULL when there is none. The
	// bytes stay where they are until the program ends.
	const byte *	(*FontFile)							( int font, int *length );

	// The folder cache of the profile (client/cl_cache.cpp), for what rd-vulkan-vision keeps: name is
	// "<kind>/<file>". Cache_Read: the file in a buffer for FS_FreeFile and its length, -1 when it is not there.
	// At the end of the table.
	long			(*Cache_Read)						( const char *name, void **buffer );
	qboolean		(*Cache_Write)						( const char *name, const void *data, int size );
	qboolean		(*Cache_Exists)						( const char *name );

	// The worker threads of the engine (qcommon/com_jobs.cpp). A job must not call anything of this table but
	// these. At the end of the table.
	int				(*JobThreads)						( void );
	jobGroup_t *	(*JobGroupNew)						( void );
	void			(*JobAdd)							( jobGroup_t *group, jobFunc_t func, void *data );
	qboolean		(*JobGroupDone)						( jobGroup_t *group );
	void			(*JobGroupWait)						( jobGroup_t *group );
	void			(*JobGroupFree)						( jobGroup_t *group );
	void			(*JobFor)							( int count, void ( *func )( void *data, int index ), void *data );
} refimport_t;

// this is the only function actually exported at the linker level
// If the module can't init to a valid rendering state, NULL will be
// returned.
#ifdef DEDICATED // dedicated server will statically compile rd-dedicated
	refexport_t *GetRefAPI( int apiVersion, refimport_t *rimp );
#else
	typedef	refexport_t* (QDECL *GetRefAPI_t) (int apiVersion, refimport_t *rimp);
#endif

#endif

