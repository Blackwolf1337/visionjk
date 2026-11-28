/*
===========================================================================
Copyright (C) 2026, OpenJK contributors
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

// vk_shade.cpp: a batch of geometry with a .shader script becomes draws
//
// This is the place of tr_shade.cpp of rd-vanilla. There the stages of a shader are computed per vertex on the
// CPU (colors and texture coordinates into tess.svars) and handed to OpenGL stage by stage. Here a stage becomes
// one vkDraw_t: what is the same for all vertices of the batch (the wave of an rgbGen, the matrix of the tcMods,
// which textures) is worked out once, what differs per vertex is left to shaders/generic.vert.

#include "vk_local.h"

shaderCommands_t	tess;
color4ub_t			styleColors[MAX_LIGHT_STYLES];

bool g_bRenderGlowingObjects = false;
bool g_bDynamicGlowSupported = true;
bool tr_stencilled = false;

// what a surface with the shader internal_distortion does to the stencil buffer: one more wherever it is seen
static const vkStencil_t vk_distortionStencil = { qtrue, GL_ALWAYS, 1,
	{ { GL_KEEP, GL_KEEP, GL_INCR }, { GL_KEEP, GL_KEEP, GL_INCR } } };

extern int skyboxportal;

void myGlMultMatrix( const float *a, const float *b, float *out );

/*
===============================================================================

TRANSFORM

The matrices of the entity being drawn. Added to the frame the first time a draw needs them.

===============================================================================
*/

static float	vk_projection[16];
static int		vk_transform = -1;

// the entity or the view changed
void VK_InvalidateTransform( void ) {
	vk_transform = -1;
	VK_GL_ResetMatrix();
}

// the same entity, but the matrices are not the ones that were added
void VK_TransformChanged( void ) {
	vk_transform = -1;
}

void VK_SetProjection( const float *projection ) {
	memcpy( vk_projection, projection, sizeof( vk_projection ) );
	VK_InvalidateTransform();
}

uint32_t VK_CurrentTransform( void ) {
	if ( vk_transform < 0 ) {
		vkTransform_t t;
		const trRefEntity_t *ent = backEnd.currentEntity;

		memset( &t, 0, sizeof( t ) );
		myGlMultMatrix( VK_GL_ModelView(), vk_projection, t.mvp );
		for ( int i = 0; i < 3; i++ ) {
			t.model[i * 4 + 0] = backEnd.ori.axis[i][0];
			t.model[i * 4 + 1] = backEnd.ori.axis[i][1];
			t.model[i * 4 + 2] = backEnd.ori.axis[i][2];
			t.model[12 + i] = backEnd.ori.origin[i];
		}
		t.model[15] = 1.0f;
		VectorCopy( backEnd.ori.viewOrigin, t.viewOrigin );
		// (the copy of a body moved through a portal of the portal gun, cgame/portal/cg_portal_draw.c, is cut a little
		// behind the face of the partner, PORTAL_FACE_RELIEF: in the view through that portal it keeps that, as it is
		// what the opening shows where it lies over the body that walks into it; the level is cut at the face)
		const qboolean portalCopy = (qboolean)( ent && ent->cut && backEnd.viewParms.portalView
			&& DotProduct( ent->cutPlane, backEnd.viewParms.portalPlane.normal ) > 0.999f
			&& ent->cutPlane[3] < backEnd.viewParms.portalPlane.dist );

		if ( backEnd.viewParms.isPortal && !backEnd.projection2D && !portalCopy ) {
			// glClipPlane of rd-vanilla: clip anything behind the portal surface
			VectorCopy( backEnd.viewParms.portalPlane.normal, t.clipPlane );
			t.clipPlane[3] = backEnd.viewParms.portalPlane.dist;
		} else if ( ent && ent->cut && !backEnd.projection2D ) {
			// VisionJK: a body a saber cut through keeps the side the plane points to (ext.AddCutEntityToScene); one
			// clip distance, so in a mirror or portal its plane wins and the body is whole there
			VectorCopy4( ent->cutPlane, t.clipPlane );
		}
		if ( ent ) {
			VectorCopy( ent->lightDir, t.lightDir );
			// alphaGen lightingSpecular: only a model has a light direction of its own
			t.lightDir[3] = ( ent->e.hModel || ent->e.ghoul2 ) ? 1.0f : 0.0f;
			VectorScale( ent->ambientLight, 1.0f / 255.0f, t.ambientLight );
			VectorScale( ent->directedLight, 1.0f / 255.0f, t.directedLight );
			VectorCopy( ent->lightDir2, t.lightDir2 );
			VectorScale( ent->directedLight2, 1.0f / 255.0f, t.directedLight2 );
		}
		vk_transform = VK_AddTransform( &t );
	}
	return (uint32_t)vk_transform;
}

/*
===============================================================================

TEXTURES OF A STAGE

===============================================================================
*/

// the image R_BindAnimatedImage() of rd-vanilla would bind
uint32_t VK_BundleTexture( const textureBundle_t *bundle ) {
	int index;

	if ( bundle->isVideoMap ) {
		ri.CIN_RunCinematic( bundle->videoMapHandle );
		ri.CIN_UploadCinematic( bundle->videoMapHandle );
		return tr.scratchImage[bundle->videoMapHandle]->texnum;
	}
	if ( r_fullbright->value && bundle->isLightmap ) {
		return tr.whiteImage->texnum;
	}
	if ( !bundle->image ) {
		return tr.defaultImage->texnum;
	}
	if ( bundle->numImageAnimations <= 1 ) {
		return bundle->image->texnum;
	}

	if ( backEnd.currentEntity->e.renderfx & RF_SETANIMINDEX ) {
		index = backEnd.currentEntity->e.skinNum;
	} else {
		// it is necessary to do this messy calc to make sure animations line up
		// exactly with waveforms of the same frequency
		index = Q_ftol( tess.shaderTime * bundle->imageAnimationSpeed * FUNCTABLE_SIZE );
		index >>= FUNCTABLE_SIZE2;
		if ( index < 0 ) {
			index = 0;	// may happen with shader time offsets
		}
	}
	if ( bundle->oneShotAnimMap ) {
		if ( index >= bundle->numImageAnimations ) {
			index = bundle->numImageAnimations - 1;
		}
	} else {
		index %= bundle->numImageAnimations;
	}
	return ( *( (image_t **)bundle->image + index ) )->texnum;
}

/*
===============
R_BindAnimatedImage

For the shared files that draw on their own (tr_quicksprite.cpp): the texture of the bundle for what they
draw next
===============
*/
void R_BindAnimatedImage( textureBundle_t *bundle ) {
	GL_Bind( vk.images[VK_BundleTexture( bundle )].owner );
}

/*
===============
VK_BundleTexCoords

The tcMods of a bundle as one matrix. All of them but the turbulence move every point the same way, so the
functions of tr_shade_calc.cpp are run on three points and the matrix is read off the result. The turbulence
depends on the position of the vertex and stays in the vertex shader. It gets the linear part of the tcMods
that come after it.
===============
*/
void VK_BundleTexCoords( const textureBundle_t *bundle, float *mat, float *turb ) {
	float points[3][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.0f, 1.0f } };
	float after[3][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.0f, 1.0f } };
	float amplitude = 0.0f, now = 0.0f;
	qboolean turbulent = qfalse;
	const int numVertexes = tess.numVertexes;

	tess.numVertexes = 3;
	for ( int tm = 0; tm < bundle->numTexMods; tm++ ) {
		const texModInfo_t *mod = &bundle->texMods[tm];

		if ( mod->type == TMOD_NONE ) {
			break;
		}
		if ( mod->type == TMOD_TURBULENT ) {
			turbulent = qtrue;
			amplitude = mod->wave.amplitude;
			now = mod->wave.phase + tess.shaderTime * mod->wave.frequency;
			VectorSet2( after[0], 0.0f, 0.0f );
			VectorSet2( after[1], 1.0f, 0.0f );
			VectorSet2( after[2], 0.0f, 1.0f );
			continue;
		}
		for ( int pass = 0; pass < ( turbulent ? 2 : 1 ); pass++ ) {
			float *st = pass ? after[0] : points[0];

			switch ( mod->type ) {
			case TMOD_ENTITY_TRANSLATE:
				RB_CalcScrollTexCoords( backEnd.currentEntity->e.shaderTexCoord, st );
				break;
			case TMOD_SCROLL:
				RB_CalcScrollTexCoords( mod->translate, st );	// scroll unioned
				break;
			case TMOD_SCALE:
				RB_CalcScaleTexCoords( mod->translate, st );
				break;
			case TMOD_STRETCH:
				RB_CalcStretchTexCoords( &mod->wave, st );
				break;
			case TMOD_TRANSFORM:
				RB_CalcTransformTexCoords( mod, st );
				break;
			case TMOD_ROTATE:
				RB_CalcRotateTexCoords( mod->translate[0], st );
				break;
			default:
				tess.numVertexes = numVertexes;
				Com_Error( ERR_DROP, "ERROR: unknown texmod '%d' in shader '%s'\n", mod->type, tess.shader->name );
				break;
			}
		}
	}
	tess.numVertexes = numVertexes;

	mat[0] = points[1][0] - points[0][0];
	mat[1] = points[2][0] - points[0][0];
	mat[2] = points[0][0];
	mat[3] = now;
	mat[4] = points[1][1] - points[0][1];
	mat[5] = points[2][1] - points[0][1];
	mat[6] = points[0][1];
	mat[7] = 0.0f;
	VectorSet4( turb, 0.0f, 0.0f, 0.0f, 0.0f );
	if ( turbulent ) {
		turb[0] = ( after[1][0] - after[0][0] ) * amplitude;
		turb[1] = ( after[2][0] - after[0][0] ) * amplitude;
		turb[2] = ( after[1][1] - after[0][1] ) * amplitude;
		turb[3] = ( after[2][1] - after[0][1] ) * amplitude;
	}
}

static uint32_t VK_BundleTcGen( const textureBundle_t *bundle, float *vectors ) {
	memset( vectors, 0, sizeof( float ) * 8 );
	switch ( bundle->tcGen ) {
	case TCGEN_ENVIRONMENT_MAPPED:
		return r_environmentMapping->integer ? TCGEN_ENVIRONMENT_MAPPED : TCGEN_IDENTITY;
	case TCGEN_VECTOR:
		VectorCopy( bundle->tcGenVectors[0], vectors );
		VectorCopy( bundle->tcGenVectors[1], vectors + 4 );
		return TCGEN_VECTOR;
	case TCGEN_FOG:		// only the fog pass has it, and that is drawn in another way
	case TCGEN_BAD:
		return TCGEN_IDENTITY;
	default:
		return (uint32_t)bundle->tcGen;
	}
}

/*
===============================================================================

COLOR OF A STAGE

color = baseColor + vertColor * vertex color covers every rgbGen and alphaGen that is the same for the whole
batch or a multiple of the vertex color. The generators that need more per vertex (diffuse light, specular,
portal distance, the fade in a fog volume) are flags for stage.glsl. Only the colors of an entity that
disintegrates and the alphas of terrain (alphaGen blend) are still computed on the CPU and go in as vertex
colors.

===============================================================================
*/

// the value RB_CalcWaveColor() and RB_CalcWaveAlpha() give every vertex
static float VK_WaveValue( const waveForm_t *wf, qboolean alpha ) {
	byte color[4] = { 0, 0, 0, 0 };
	const int numVertexes = tess.numVertexes;

	tess.numVertexes = 1;
	if ( alpha ) {
		RB_CalcWaveAlpha( wf, color );
	} else {
		RB_CalcWaveColor( wf, color );
	}
	tess.numVertexes = numVertexes;
	return ( alpha ? color[3] : color[0] ) / 255.0f;
}

/*
===============
VK_FogVectors

What the vertex shader needs to know where a vertex of the batch is in its fog volume: the two vectors
RB_CalcFogTexCoords() of rd-vanilla sets up before it walks the vertices, and where the eye is
===============
*/
static void VK_FogVectors( vkDraw_t *draw ) {
	const fog_t *fog = tr.world->fogs + tess.fogNum;
	float *distance = draw->fogVec, *depth = draw->fogVec + 4;
	vec3_t local;

	// all fogging distance is based on world Z units
	VectorSubtract( backEnd.ori.origin, backEnd.viewParms.ori.origin, local );
	distance[0] = -backEnd.ori.modelMatrix[2] * fog->tcScale;
	distance[1] = -backEnd.ori.modelMatrix[6] * fog->tcScale;
	distance[2] = -backEnd.ori.modelMatrix[10] * fog->tcScale;
	distance[3] = DotProduct( local, backEnd.viewParms.ori.axis[0] ) * fog->tcScale + 1.0f / 512;

	// rotate the gradient vector for this orientation
	if ( fog->hasSurface ) {
		depth[0] = DotProduct( fog->surface, backEnd.ori.axis[0] );
		depth[1] = DotProduct( fog->surface, backEnd.ori.axis[1] );
		depth[2] = DotProduct( fog->surface, backEnd.ori.axis[2] );
		depth[3] = -fog->surface[3] + DotProduct( backEnd.ori.origin, fog->surface );
		draw->fogParm[2] = DotProduct( backEnd.ori.viewOrigin, depth ) + depth[3];
	} else {
		// non-surface fog always has eye inside
		VectorSet4( depth, 0.0f, 0.0f, 0.0f, 1.0f );
		draw->fogParm[2] = 1.0f;
	}
}

static void VK_ByteColor( const byte *in, float *out ) {
	for ( int i = 0; i < 4; i++ ) {
		out[i] = in[i] / 255.0f;
	}
}

// qtrue: the colors are in tess.svars.colors and the draw takes them as they are
qboolean VK_StageColors( const shaderStage_t *pStage, int forceRGBGen, vkDraw_t *draw ) {
	const trRefEntity_t *ent = backEnd.currentEntity;
	const int rgbGen = forceRGBGen ? forceRGBGen : pStage->rgbGen;
	alphaGen_t alphaGen = pStage->alphaGen;
	float *base = draw->baseColor, *vert = draw->vertColor;
	const float il = tr.identityLight;
	qboolean perVertexRGB = qfalse, perVertexAlpha = qfalse, perVertexFog;
	uint32_t shaderAlpha = 0;		// an alpha stage.glsl works out per vertex
	const qboolean killGen = (qboolean)( ( ent->e.renderfx & ( RF_DISINTEGRATE1 | RF_DISINTEGRATE2 | RF_VOLUMETRIC ) ) != 0 );

	VectorSet4( base, 0.0f, 0.0f, 0.0f, 0.0f );
	VectorSet4( vert, 0.0f, 0.0f, 0.0f, 0.0f );

	switch ( rgbGen ) {
	case CGEN_IDENTITY:
		VectorSet4( base, 1.0f, 1.0f, 1.0f, 1.0f );
		break;
	default:
	case CGEN_IDENTITY_LIGHTING:
		VectorSet4( base, il, il, il, il );
		break;
	case CGEN_LIGHTING_DIFFUSE:
		// the light of the entity on the normal, times baseColor (generic.vert)
		perVertexRGB = qtrue;
		VectorSet4( base, 1.0f, 1.0f, 1.0f, 1.0f );
		// RB_CalcDiffuseColor() also leaves an alpha: the one of the packed ambient color, which is 255 for an
		// entity that got its light and 0 for the world. Level surfaces with rgbGen lightingDiffuse and a blend
		// on alpha are not seen in rd-vanilla for that reason (the lamp pillars of mp/ffa4).
		base[3] = ( (const byte *)&ent->ambientLightInt )[3] / 255.0f;
		break;
	case CGEN_LIGHTING_DIFFUSE_ENTITY:
		perVertexRGB = qtrue;
		VK_ByteColor( ent->e.shaderRGBA, base );
		if ( alphaGen == AGEN_IDENTITY && ent->e.shaderRGBA[3] == 0xff ) {
			alphaGen = AGEN_SKIP;	// already got it in this set since it does all 4 components
		}
		break;
	case CGEN_EXACT_VERTEX:
		VectorSet4( vert, 1.0f, 1.0f, 1.0f, 1.0f );
		break;
	case CGEN_CONST:
		VK_ByteColor( pStage->constantColor, base );
		break;
	case CGEN_VERTEX:
		VectorSet4( vert, il, il, il, 1.0f );
		break;
	case CGEN_ONE_MINUS_VERTEX:
		VectorSet4( base, il, il, il, 1.0f );
		VectorSet4( vert, -il, -il, -il, 0.0f );
		break;
	case CGEN_FOG:
		if ( tr.world ) {
			VK_ByteColor( (const byte *)&( tr.world->fogs + tess.fogNum )->colorInt, base );
		}
		break;
	case CGEN_WAVEFORM:
		base[0] = base[1] = base[2] = VK_WaveValue( &pStage->rgbWave, qfalse );
		base[3] = 1.0f;
		break;
	case CGEN_ENTITY:
		VK_ByteColor( ent->e.shaderRGBA, base );
		if ( alphaGen == AGEN_IDENTITY && ent->e.shaderRGBA[3] == 0xff ) {
			alphaGen = AGEN_SKIP;
		}
		break;
	case CGEN_ONE_MINUS_ENTITY:
		VK_ByteColor( ent->e.shaderRGBA, base );
		for ( int i = 0; i < 4; i++ ) {
			base[i] = 1.0f - base[i];
		}
		break;
	case CGEN_LIGHTMAPSTYLE:
		VK_ByteColor( styleColors[pStage->lightmapStyle], base );
		break;
	}

	switch ( alphaGen ) {
	case AGEN_SKIP:
		break;
	case AGEN_IDENTITY:
		if ( rgbGen != CGEN_IDENTITY && ( rgbGen != CGEN_VERTEX || il != 1.0f ) ) {
			base[3] = 1.0f;
			vert[3] = 0.0f;
		}
		break;
	case AGEN_CONST:
		if ( rgbGen != CGEN_CONST ) {
			base[3] = pStage->constantColor[3] / 255.0f;
			vert[3] = 0.0f;
		}
		break;
	case AGEN_WAVEFORM:
		base[3] = VK_WaveValue( &pStage->alphaWave, qtrue );
		vert[3] = 0.0f;
		break;
	case AGEN_ENTITY:
		base[3] = ent->e.shaderRGBA[3] / 255.0f;
		vert[3] = 0.0f;
		break;
	case AGEN_ONE_MINUS_ENTITY:
		base[3] = 1.0f - ent->e.shaderRGBA[3] / 255.0f;
		vert[3] = 0.0f;
		break;
	case AGEN_VERTEX:
		if ( rgbGen != CGEN_VERTEX ) {
			base[3] = 0.0f;
			vert[3] = 1.0f;
		}
		break;
	case AGEN_ONE_MINUS_VERTEX:
		base[3] = 1.0f;
		vert[3] = -1.0f;
		break;
	case AGEN_LIGHTING_SPECULAR:
		shaderAlpha = 1;
		break;
	case AGEN_PORTAL:
		shaderAlpha = 2;			// with the portal range in parm
		break;
	case AGEN_BLEND:
		if ( rgbGen != CGEN_VERTEX ) {
			perVertexAlpha = qtrue;
		}
		break;
	default:
		break;
	}

	perVertexFog = (qboolean)( tess.fogNum && tr.world && pStage->adjustColorsForFog != ACFF_NONE );
	if ( ( !killGen && !perVertexAlpha ) || VK_BatchIsStatic() ) {
		if ( perVertexFog ) {
			// the stage fades with the way through its fog volume, worked out in stage.glsl
			draw->flags |= (uint32_t)pStage->adjustColorsForFog << VKD_ACFF_SHIFT;
			VK_FogVectors( draw );
		}
		if ( perVertexRGB ) {
			draw->flags |= ( rgbGen == CGEN_LIGHTING_DIFFUSE_ENTITY ? 2u : 1u ) << VKD_RGBGEN_SHIFT;
		}
		draw->flags |= shaderAlpha << VKD_AGEN_SHIFT;
		return qfalse;
	}

	// the slow way: every vertex on the CPU, in the order tr_shade.cpp ComputeColors() has
	color4ub_t *colors = tess.svars.colors;

	for ( int i = 0; i < tess.numVertexes; i++ ) {
		for ( int j = 0; j < 4; j++ ) {
			colors[i][j] = (byte)Com_Clampi( 0, 255, (int)( ( base[j] + vert[j] * tess.vertexColors[i][j] / 255.0f ) * 255.0f + 0.5f ) );
		}
	}
	if ( killGen ) {
		if ( ent->e.renderfx & ( RF_DISINTEGRATE1 | RF_DISINTEGRATE2 ) ) {
			RB_CalcDisintegrateColors( (unsigned char *)colors );
		}
		if ( ent->e.renderfx & RF_VOLUMETRIC ) {
			// does not work for rotated models
			for ( int i = 0; i < tess.numVertexes; i++ ) {
				float d = DotProduct( tess.normal[i], backEnd.refdef.viewaxis[0] );

				d *= d * d * d;
				if ( d < 0.2f ) {
					d = 0.0f;
				}
				colors[i][0] = colors[i][1] = colors[i][2] = colors[i][3] = (byte)Q_ftol( ent->e.shaderRGBA[0] * ( 1.0f - d ) );
			}
		}
	} else {
		if ( rgbGen == CGEN_LIGHTING_DIFFUSE ) {
			RB_CalcDiffuseColor( (unsigned char *)colors );
		} else if ( rgbGen == CGEN_LIGHTING_DIFFUSE_ENTITY ) {
			RB_CalcDiffuseEntityColor( (unsigned char *)colors );
		}
		// what is left for this way is alphaGen blend, the alphas of terrain
		for ( int i = 0; i < tess.numVertexes; i++ ) {
			colors[i][3] = tess.vertexAlphas[i][pStage->index];
		}
	}
	if ( perVertexFog ) {
		switch ( pStage->adjustColorsForFog ) {
		case ACFF_MODULATE_RGB:		RB_CalcModulateColorsByFog( (unsigned char *)colors );	break;
		case ACFF_MODULATE_ALPHA:	RB_CalcModulateAlphasByFog( (unsigned char *)colors );	break;
		case ACFF_MODULATE_RGBA:	RB_CalcModulateRGBAsByFog( (unsigned char *)colors );	break;
		default:					break;
		}
	}
	VectorSet4( base, 0.0f, 0.0f, 0.0f, 0.0f );
	VectorSet4( vert, 1.0f, 1.0f, 1.0f, 1.0f );
	return qtrue;
}

/*
===============================================================================

THE BATCH

===============================================================================
*/

/*
===============================================================================

REFRACTION

An entity with RF_DISTORTION (the wave of force push, the orb of the repeater) is drawn with a square of the
screen behind it as its texture, in the place of the texture of its stage. The model has texture coordinates
that bend that square.

===============================================================================
*/

static qboolean	vk_refraction;
static float	vk_refractionScale[2], vk_refractionOffset[2];

// x, y: the lower left corner of the square in the frame as OpenGL counts, size: its edge in pixels of the window
void VK_SetRefraction( qboolean on, int x, int y, int size ) {
	vk_refraction = on;
	if ( on ) {
		// the copy of the frame has its first row at the top, vk.screen has the size of the window
		vk_refractionScale[0] = (float)size / vk.screen.width;
		vk_refractionOffset[0] = (float)x / vk.screen.width;
		vk_refractionScale[1] = -(float)size / vk.screen.height;
		vk_refractionOffset[1] = (float)( vk.height - y ) / vk.screen.height;
	}
}

// which side OpenGL culls for the shader: Quake has clockwise front faces
static int VK_CullMode( cullType_t type ) {
	qboolean front = (qboolean)( type == CT_FRONT_SIDED );

	if ( type == CT_TWO_SIDED || backEnd.projection2D ) {
		return VKC_NONE;
	}
	if ( backEnd.viewParms.isMirror ) {
		front = (qboolean)!front;
	}
	return front ? VKC_FRONT : VKC_BACK;
}

static uint32_t VK_TexEnv( int env ) {
	switch ( env ) {
	case GL_MODULATE:	return 1;
	case GL_ADD:		return 2;
	case GL_DECAL:		return 3;
	case GL_REPLACE:	return 4;
	default:			return 1;
	}
}

static uint32_t VK_AlphaTest( uint32_t stateBits ) {
	switch ( stateBits & GLS_ATEST_BITS ) {
	case GLS_ATEST_GT_0:	return 1;
	case GLS_ATEST_LT_80:	return 2;
	case GLS_ATEST_GE_80:	return 3;
	case GLS_ATEST_GE_C0:	return 4;
	default:				return 0;
	}
}

/*
===============================================================================

DEFORMVERTEXES

A shader may move the vertices of its surfaces: deformVertexes. rd-vanilla does that in the tess arrays before
the stages (RB_DeformTessGeometry). For a batch whose vertices are on the device stage.glsl does the three kinds
that are a formula per vertex, if the shader has just one of them: wave, bulge and move. The shells around a
player (shield, lightning, ysalamiri) are such shaders on a whole Ghoul2 model. Everything else (autosprite,
text, normals, several deforms at once) keeps the tess arrays.

===============================================================================
*/

static struct {
	uint32_t	flags;				// VKD_DEFORM_SHIFT
	float		wave[4];
	float		vec[4];
} vk_deform;						// of the batch that is drawn

qboolean VK_DeformOnDevice( const shader_t *shader, qboolean world ) {
	const deformStage_t *ds = shader->deforms[0];

	if ( !shader->numDeforms ) {
		return qtrue;
	}
	if ( shader->numDeforms > 1 ) {
		return qfalse;
	}
	switch ( ds->deformation ) {
	case DEFORM_BULGE:
	case DEFORM_MOVE:
		return qtrue;
	case DEFORM_AUTOSPRITE:
	case DEFORM_AUTOSPRITE2:
		// only the surfaces of the level have what the shader needs in their vertices
		return world;
	case DEFORM_WAVE:
		// a wave that runs over the surface has to be one of the table functions
		return (qboolean)( ds->deformationWave.frequency == 0
			|| ( ds->deformationWave.func >= GF_SIN && ds->deformationWave.func <= GF_INVERSE_SAWTOOTH ) );
	default:
		return qfalse;
	}
}

/*
===============
VK_BatchDeform

The numbers of the deform for the draws of this batch
===============
*/
static void VK_BatchDeform( void ) {
	const shader_t *shader = tess.shader;
	const deformStage_t *ds = shader->deforms[0];

	memset( &vk_deform, 0, sizeof( vk_deform ) );
	if ( !shader->numDeforms || !VK_BatchIsStatic() ) {
		return;		// none, or RB_DeformTessGeometry() moved the vertices in the tess arrays
	}
	if ( ds->deformation == DEFORM_AUTOSPRITE || ds->deformation == DEFORM_AUTOSPRITE2 ) {
		// the axes of the view in the space of the model (GlobalVectorToLocal of tr_shade_calc.cpp)
		vec3_t dirs[3];

		for ( int i = 0; i < 3; i++ ) {
			const float *v = backEnd.viewParms.ori.axis[i];

			if ( backEnd.currentEntity == &tr.worldEntity ) {
				VectorCopy( v, dirs[i] );
			} else {
				VectorSet( dirs[i], DotProduct( v, backEnd.ori.axis[0] ), DotProduct( v, backEnd.ori.axis[1] ),
					DotProduct( v, backEnd.ori.axis[2] ) );
			}
		}
		if ( ds->deformation == DEFORM_AUTOSPRITE2 ) {
			vk_deform.flags = 4u << VKD_DEFORM_SHIFT;
			VectorCopy( dirs[0], vk_deform.vec );
			return;
		}
		// compensate for scale in the axes if necessary
		float scale = 1.0f;

		if ( backEnd.currentEntity->e.nonNormalizedAxes ) {
			const float axisLength = VectorLength( backEnd.currentEntity->e.axis[0] );

			scale = axisLength ? 1.0f / axisLength : 0.0f;
		}
		vk_deform.flags = 3u << VKD_DEFORM_SHIFT;
		VectorCopy( dirs[1], vk_deform.wave );
		vk_deform.wave[3] = backEnd.viewParms.isMirror ? -scale : scale;
		VectorCopy( dirs[2], vk_deform.vec );
		vk_deform.vec[3] = scale;
		return;
	}
	if ( ds->deformation == DEFORM_WAVE && ds->deformationWave.frequency != 0 ) {
		// a wave that runs over the surface
		const double phase = (double)ds->deformationWave.phase + (double)tess.shaderTime * ds->deformationWave.frequency;

		vk_deform.flags = 1u << VKD_DEFORM_SHIFT;
		vk_deform.wave[0] = ds->deformationWave.base;
		vk_deform.wave[1] = ds->deformationWave.amplitude;
		vk_deform.wave[2] = (float)( phase - floor( phase ) );
		vk_deform.wave[3] = (float)ds->deformationWave.func;
		vk_deform.vec[0] = vk_deform.vec[1] = vk_deform.vec[2] = ds->deformationSpread;
	} else if ( ds->deformation == DEFORM_BULGE && ( ds->bulgeSpeed != 0.0f || ds->bulgeWidth != 0.0f ) ) {
		// a sine along the s of the texture
		const double phase = backEnd.refdef.time * (double)ds->bulgeSpeed * 0.001 / ( 2.0 * M_PI );

		vk_deform.flags = 1u << VKD_DEFORM_SHIFT;
		vk_deform.wave[1] = ds->bulgeHeight;
		vk_deform.wave[2] = (float)( phase - floor( phase ) );
		vk_deform.wave[3] = (float)GF_SIN;
		vk_deform.vec[3] = ds->bulgeWidth / ( 2.0f * M_PI );
	} else {
		// Every vertex alike: one vertex at the origin with its normal along x goes through the function of
		// rd-vanilla, and what that does to it is what the shader has to do to all of them.
		const int numVertexes = tess.numVertexes;
		vec4_t xyz, normal;

		VectorCopy4( tess.xyz[0], xyz );
		VectorCopy4( tess.normal[0], normal );
		VectorSet4( tess.xyz[0], 0.0f, 0.0f, 0.0f, 0.0f );
		VectorSet4( tess.normal[0], 1.0f, 0.0f, 0.0f, 0.0f );
		tess.numVertexes = 1;
		RB_DeformTessGeometry();
		if ( ds->deformation == DEFORM_MOVE ) {
			vk_deform.flags = 2u << VKD_DEFORM_SHIFT;
			VectorCopy( tess.xyz[0], vk_deform.vec );
		} else {
			vk_deform.flags = 1u << VKD_DEFORM_SHIFT;
			vk_deform.wave[0] = tess.xyz[0][0];
		}
		tess.numVertexes = numVertexes;
		VectorCopy4( xyz, tess.xyz[0] );
		VectorCopy4( normal, tess.normal[0] );
	}
}

// every draw of a batch starts like this
void VK_InitDraw( vkDraw_t *draw, uint32_t transform, uint32_t bones ) {
	memset( draw, 0, sizeof( *draw ) );
	draw->transform = transform;
	draw->bones = bones;
	draw->cutBones = VK_CutBones( bones );
	draw->flags = vk_deform.flags;
	VectorCopy4( vk_deform.wave, draw->deformWave );
	VectorCopy4( vk_deform.vec, draw->deformVec );
}

cvar_t	*v_pbr;		// 0: the stages with a material are drawn as they were without it
cvar_t	*v_pbrProbes;	// 0: they mirror the light of their lightmap, not the reflection probes
cvar_t	*v_parallax;	// 0: no parallax on surfaces with a height in their normal map (generic.frag Parallax)
cvar_t	*v_dlightScale;	// the brightness of the moving lights (generic.frag DynamicLight)
cvar_t	*v_pbrEnergy;	// 0: their diffuse light is not lessened by what the shine takes
cvar_t	*v_tessellation;	// 0: materials with tessellation keep their parallax

/*
===============
VK_PbrDraw

VisionJK: the draw of a stage with a material (shaderStage_t::pbr, or a normal map on a stage of the level): which
light it is lit by and its maps (VKP_* of vk_local.h). qfalse for a stage that is drawn as it always was: one of a
model whose light is not the one of its entity, a second texture that is not the lightmap, a stage that adds its
colour, the glow pass, r_lightmap.
===============
*/
// the reflection probes of the level for a draw with a material (tex5, tex6), where there are any
static void VK_PbrProbes( vkDraw_t *draw ) {
	if ( tr.probesReady && tr.pbrProbes && VK_ProbesSupported() && tr.world ) {
		draw->pbrFlags |= VKP_PROBES;
		draw->tex5 = tr.pbrProbes->texnum;
		draw->tex6 = tr.probeImage->texnum;
		draw->probeSize = PROBE_SIZE;
		draw->probeCount = (uint32_t)tr.numProbes;
	} else {
		draw->tex5 = draw->tex6 = draw->tex0;
	}
}

/*
===============
VK_GridDraw

The light grid of the level for a draw (generic.frag PbrGrid): its picture in tex4, its place and size in grid0 to
grid2. qfalse: the level has none.
===============
*/
qboolean VK_GridDraw( vkDraw_t *draw ) {
	if ( !tr.pbrGrid || !tr.world ) {
		return qfalse;
	}
	draw->tex4 = tr.pbrGrid->texnum;
	VectorCopy( tr.world->lightGridOrigin, draw->grid0 );
	draw->grid0[3] = (float)tr.pbrGridTiles;
	VectorCopy( tr.world->lightGridInverseSize, draw->grid1 );
	draw->grid1[3] = (float)tr.pbrGrid->height;
	for ( int i = 0; i < 3; i++ ) {
		draw->grid2[i] = (float)tr.world->lightGridBounds[i];
	}
	draw->grid2[3] = (float)tr.pbrGrid->width;
	return qtrue;
}

static qboolean VK_PbrDraw( const shaderStage_t *pStage, const shader_t *shader, qboolean refract, vkDraw_t *draw ) {
	const uint32_t rgbGen = ( draw->flags >> VKD_RGBGEN_SHIFT ) & VKD_RGBGEN_MASK;
	const textureBundle_t *second = &pStage->bundle[1];

	if ( !v_pbr->integer || g_bRenderGlowingObjects || refract || r_lightmap->integer ) {
		return qfalse;
	}
	const stageMaterial_t *mat = pStage->mat;

	if ( !mat || ( !mat->pbr && !( mat->normalMap && second->image && second->isLightmap ) ) ) {
		return qfalse;
	}
	// a stage that adds its colour to what is under it is light itself (a sign, a glowing decal), not a surface lit
	const uint32_t dst = pStage->stateBits & GLS_DSTBLEND_BITS;
	if ( dst == GLS_DSTBLEND_ONE || dst == GLS_DSTBLEND_ONE_MINUS_SRC_COLOR ) {
		return qfalse;
	}
	if ( rgbGen ) {
		draw->pbrFlags = VKP_ENTITY;
	} else if ( second->image ) {
		if ( !second->isLightmap || shader->multitextureEnv != GL_MODULATE ) {
			return qfalse;
		}
		draw->pbrFlags = VKP_LIGHTMAP;
	}
	draw->flags |= VKD_PBR;
	if ( shader->alphaShine ) {
		draw->pbrFlags |= VKP_ALPHA_SHINE;
	}
	draw->tex2 = draw->tex3 = draw->tex4 = draw->tex5 = draw->tex6 = draw->tex0;
	if ( mat->normalMap ) {
		draw->tex2 = mat->normalMap->texnum;
		draw->pbrFlags |= VKP_NORMAL | ( mat->normalHeight ? VKP_HEIGHT : 0u );
	}
	if ( mat->rmoMap ) {
		draw->tex3 = mat->rmoMap->texnum;
		draw->pbrFlags |= VKP_RMO | ( mat->ormOrder ? VKP_ORM : 0u ) | ( mat->rmoRelative ? VKP_RMO_RELATIVE : 0u );
	} else if ( mat->specGlossMap ) {
		draw->tex3 = mat->specGlossMap->texnum;
		draw->pbrFlags |= VKP_SPECGLOSS;
	}
	draw->pbrFlags |= ( mat->sheenAlbedo ? VKP_SHEEN_ALBEDO : 0u ) | ( v_pbrEnergy->integer ? VKP_ENERGY : 0u );
	draw->pbr2[1] = mat->clearcoat;
	draw->pbr2[2] = mat->clearcoatRoughness;
	draw->pbr2[3] = mat->anisotropy;
	// (the glow of a lamp panel made at load follows v_panelGlow at once)
	VectorScale( mat->emission, mat->autoLamp ? Com_Clamp( 0.0f, 16.0f, v_panelGlow->value ) : mat->emissionStrength, draw->pbr3 );
	draw->pbr3[3] = mat->emissionThreshold;
	VectorCopy( mat->sheen, draw->material );
	draw->material[3] = mat->sheenRoughness;
	draw->material2[0] = DEG2RAD( mat->anisotropyRotation );
	draw->material2[1] = mat->normalScale;
	draw->material2[2] = mat->specularReflectance;
	draw->material2[3] = 0.0f;
	draw->pbr[0] = mat->pbr ? mat->roughness : 0.8f;
	draw->pbr[1] = mat->metalness;
	draw->pbr[2] = v_parallax->integer ? mat->parallaxDepth : 0.0f;
	draw->pbr2[0] = mat->parallaxPlane;
	// a face of a reflection probe is always drawn with the materials as they look, never in a debug view of v_pbr,
	// or the surfaces mirror that view until the level is loaded again
	draw->pbr[3] = backEnd.viewParms.probeFace ? 1.0f : (float)v_pbr->integer;
	if ( !( draw->pbrFlags & VKP_ENTITY ) && VK_GridDraw( draw ) ) {
		draw->pbrFlags |= VKP_GRID;
	}
	if ( draw->pbrFlags & VKP_GRID ) {
		VK_PbrProbes( draw );
	} else {
		draw->tex5 = draw->tex6 = draw->tex0;
	}
	return qtrue;
}

#ifndef RD_VISION_GLES
// VisionJK: glass may be drawn bent (VK_GlassDraw): the backend copied the frame for it in this view
qboolean vk_glassReady;
#endif

/*
===============
VK_GlassDraw

VisionJK: a stage whose material is glass (transmission > 0) is drawn as the copy of the frame behind it, bent by
its normal and ior, blurred by its roughness and tinted, with what it mirrors of the probes (generic.frag GlassStage),
in place of blending its texture over the scene. Only where the backend copied the frame for this view
(vk_glassReady); else, and on GLES, the stage is drawn as its text says.
===============
*/
static qboolean VK_GlassDraw( const shaderStage_t *pStage, qboolean refract, vkDraw_t *draw, uint32_t *stateBits ) {
#ifdef RD_VISION_GLES
	return qfalse;
#else
	const stageMaterial_t *mat = pStage->mat;

	if ( !mat || mat->transmission <= 0.0f || !vk_glassReady || !v_pbr->integer || g_bRenderGlowingObjects || refract
		|| !tr.screenImage ) {
		return qfalse;
	}
	draw->flags |= VKD_PBR;
	draw->pbrFlags = VKP_GLASS;
	draw->tex1 = tr.screenImage->texnum;
	draw->tex2 = draw->tex3 = draw->tex4 = draw->tex5 = draw->tex6 = draw->tex0;
	if ( mat->normalMap ) {
		draw->tex2 = mat->normalMap->texnum;
		draw->pbrFlags |= VKP_NORMAL;
	}
	draw->pbr[0] = mat->roughness;
	draw->pbr[1] = 0.0f;
	// the distance of the solid level where the view has it (VK_SoftDepth): the glass does not show what stands in
	// front of it as if it lay behind it (generic.frag GlassInFront)
	if ( ( vk.worldReady && tr.worldDepthImage ) || ( vk.frontReady && tr.softDepthImage ) ) {
		// (of the level alone where the view has that, VK_WorldDepth: its models move with what lies behind them)
		draw->tex3 = ( vk.worldReady && tr.worldDepthImage ) ? tr.worldDepthImage->texnum : tr.softDepthImage->texnum;
		draw->pbr[1] = 1.0f;
		// and the picture of the faces of the glass the eye sees (VK_GlassMask): a pane of the level stays inside its own
		if ( vk.glassReady && tr.glassDepthImage ) {
			draw->tex4 = tr.glassDepthImage->texnum;
			draw->pbr[1] = 2.0f;
		}
	}
	// The view of the level that has views of what lies behind its thick glass (R_GlassViews, globals.glass): the
	// distance of everything solid, its models too (vk.softDepth), beside that of the level alone (vk.worldDepth, so
	// only with the depth pre-pass). Where a model stands in front of the glass, the glass reads the view of what lies
	// behind its plane, not its copy of the frame (generic.frag GlassBehind; the entries of the two in the texture
	// table are in globals.glass, VK_GlassRows: the draw has no place left for them).
	draw->pbr3[0] = ( vk.frontReady && vk.worldReady && backEnd.viewParms.numGlassViews && !backEnd.viewParms.isPortal ) ? 1.0f : 0.0f;
	// which round of the thick glass this is (vk_backend.cpp RB_DrawGlassRounds), told apart by the faces the eye sees
	draw->pbr3[1] = draw->pbr[1] > 1.5f ? (float)rb_glassRound : 0.0f;
	draw->pbr[2] = mat->ior;
	draw->pbr[3] = (float)v_pbr->integer;
	draw->pbr2[0] = mat->transmission;
	draw->pbr2[1] = mat->thickness;
	draw->pbr2[2] = mat->absorptionDistance;
	// A stage that adds its colour (the shine of textures/common/env_glass and most glass of the levels): black in its
	// texture means nothing added, not black glass. Its texture does not colour what shows through then, it is added
	// as far as the pane is not glass (their picture 2026-11-25: such glass turned black as transmission went up).
	{
		const uint32_t dst = pStage->stateBits & GLS_DSTBLEND_BITS;

		draw->pbr2[3] = ( dst == GLS_DSTBLEND_ONE || dst == GLS_DSTBLEND_ONE_MINUS_SRC_COLOR ) ? 1.0f : 0.0f;
	}
	VectorCopy( mat->absorption, draw->material );
	draw->material[3] = 0.0f;
	VK_PbrProbes( draw );
	// not blended: what it shows of the scene is in its colour. Its depth is written, so the glass drawn after it
	// that lies behind it is not drawn over it (R_SortGlass draws glass far to near; a thin pane after the other
	// transparent things, which it shows, thick glass before them)
	*stateBits = GLS_DEPTHMASK_TRUE;
	return qtrue;
#endif
}

static void VK_IdentityTexCoords( vkDraw_t *draw ) {
	draw->flags |= (uint32_t)TCGEN_TEXTURE << VKD_TCGEN0_SHIFT;
	draw->texMat0[0] = draw->texMat0[5] = 1.0f;
}

/*
===============
VK_GlobalFog

Fog that lies over the whole level (and the special fog of a level) is not a pass of its own: every stage of a
surface in it fades to the fog color with the distance, the way glFog did it for rd-vanilla. Fills the fog
part of the draw, qfalse: this batch has no such fog.
===============
*/
static qboolean VK_GlobalFog( vkDraw_t *draw ) {
	// exp( -( density * depth ) ^ 2 ) is 1 / 255 at depthForOpaque
	static const float logtestExp2 = sqrtf( -logf( 1.0f / 255.0f ) );
	const fog_t *fog;

	if ( !tr.world || !tess.fogNum || !tess.shader->fogPass || r_drawfog->value != 2
		|| ( tess.fogNum != tr.world->globalFog && tess.fogNum != tr.world->numfogs ) ) {
		return qfalse;
	}
	fog = tr.world->fogs + tess.fogNum;
	if ( tr.rangedFog ) {
		// ranged fog, used for sniper scope
		float start = fog->parms.depthForOpaque;

		if ( tr.rangedFog < 0.0f ) {
			// special designer override
			start = -tr.rangedFog;
		} else if ( ( tr.distanceCull - start ) < tr.rangedFog ) {
			// assure a minimum range between fog beginning and cutoff distance
			start = Q_max( tr.distanceCull - tr.rangedFog, 16.0f );
		}
		draw->flags |= 2u << VKD_FOG_SHIFT;
		draw->fogParm[0] = start;
		draw->fogParm[1] = tr.distanceCull;
	} else {
		draw->flags |= 1u << VKD_FOG_SHIFT;
		draw->fogParm[0] = logtestExp2 / fog->parms.depthForOpaque;
	}
	// in the glow pass the fog is black: what is far away glows less
	if ( !g_bRenderGlowingObjects ) {
		VectorCopy( fog->parms.color, draw->fogColor );
	}
	return qtrue;
}

/*
===============
VK_EntityRGBGen

The rgbGen a stage is drawn with on this entity, 0: its own. VisionJK: on an entity with RF_RGB_TINT a lit stage
stays lit, with the colour of the entity on it (a prop the toolgun coloured, game/props/g_tools.c); the stages of
effects have no light and take the colour as it is.
===============
*/
static int VK_EntityRGBGen( const shaderStage_t *pStage, const trRefEntity_t *ent ) {
	if ( ent->e.renderfx & RF_RGB_TINT ) {
		// (a stage lit in the colour of its entity already stays so: as CGEN_ENTITY the balloon of the toys was a
		// flat disc without light)
		return ( pStage->rgbGen == CGEN_LIGHTING_DIFFUSE || pStage->rgbGen == CGEN_LIGHTING_DIFFUSE_ENTITY ) ? CGEN_LIGHTING_DIFFUSE_ENTITY : CGEN_ENTITY;
	}
	return 0;
}

/*
===============
VK_DynamicLights

One more pass over the batch for every dynamic light that reaches it. The light is worked out per pixel in
generic.frag and added to what the stages left there, times the texture of the surface.
===============
*/
/*
===============
VK_TessPass

A pass after the stages (dynamic light, fog) on a batch whose material stage was tessellated: drawn through the same
tessellation with the same height, so its depth is the same and the depth test EQUAL holds on the bumps too. The
texture coordinates the height is read with go into the second texture of the pass (the passes need the first
for themselves), tess.w below 0 says so to generic.tese. The program for the pass.
===============
*/
vkProgram_t VK_TessPass( vkDraw_t *draw, const vkDraw_t *from, vkProgram_t program ) {
	if ( !from ) {
		return program;
	}
	draw->tex2 = from->tex2;
	draw->bones = from->bones;
	VectorCopy4( from->tess, draw->tess );
	draw->tess[3] = -fabsf( from->tess[3] );
	draw->flags = ( draw->flags & ~( 15u << VKD_TCGEN1_SHIFT ) ) | ( ( ( from->flags >> VKD_TCGEN0_SHIFT ) & 15u ) << VKD_TCGEN1_SHIFT );
	memcpy( draw->texMat1, from->texMat0, sizeof( draw->texMat1 ) );
	memcpy( draw->texTurb1, from->texTurb0, sizeof( draw->texTurb1 ) );
	memcpy( draw->tcGenVec1, from->tcGenVec0, sizeof( draw->tcGenVec1 ) );
	return VKP_TESS;
}

// the plain texture of a stage: no lightmap, nothing that moves its coordinates away from those of the surface
static const textureBundle_t *VK_LightBundle( const shaderStage_t *pStage ) {
	for ( int b = 0; b < NUM_TEXTURE_BUNDLES; b++ ) {
		const textureBundle_t *candidate = &pStage->bundle[b];

		if ( candidate->image && !candidate->isLightmap && !candidate->numTexMods
			&& candidate->tcGen != TCGEN_ENVIRONMENT_MAPPED && candidate->tcGen != TCGEN_FOG ) {
			return candidate;
		}
	}
	return NULL;
}

// the numbers of a light in a draw (generic.frag Lamp): a point at reaching radius, or a tube between start and end
// reaching lineRange from it, or a band round bandAxis, or a cone along bandAxis (spotCos), or a rectangle with the half
// edges rectRight and rectUp
static void VK_LampDraw( vkDraw_t *draw, const vec3_t color, const vec3_t at, float radius, const float *start, const float *end,
	float lineRange, const float *bandAxis, float bandWidth, float spotCos, const float *rectRight, const float *rectUp ) {
	VectorCopy( color, draw->baseColor );
	VectorCopy( at, draw->parm );
	draw->parm[3] = radius;
	// a tube (generic.frag DynamicLight): its ends in grid0 and grid1, its reach in grid0.w, 0 for a point
	draw->grid0[3] = 0.0f;
	if ( lineRange > 0.0f ) {
		VectorCopy( start, draw->grid0 );
		draw->grid0[3] = lineRange;
		VectorCopy( end, draw->grid1 );
	} else if ( bandWidth > 0.0f ) {
		// a band: its axis in grid0, how wide negative in grid0.w
		VectorCopy( bandAxis, draw->grid0 );
		draw->grid0[3] = -bandWidth;
	} else if ( spotCos > 0.0f ) {
		// a cone: its axis in grid0, -3 - the cosine of half its angle in grid0.w
		VectorCopy( bandAxis, draw->grid0 );
		draw->grid0[3] = -3.0f - spotCos;
	} else if ( rectRight ) {
		// a rectangle that glows, a lamp panel: its half edges from at in grid0 and grid1, grid0.w -2
		VectorCopy( rectRight, draw->grid0 );
		draw->grid0[3] = -2.0f;
		VectorCopy( rectUp, draw->grid1 );
	}
}

// a ball in the level that holds all a moving light reaches (a tube: all within its reach of the line between its ends)
static float VK_LightBall( const dlight_t *dl, vec3_t middle ) {
	if ( dl->lineRange > 0.0f ) {
		VectorAdd( dl->lineStart, dl->lineEnd, middle );
		VectorScale( middle, 0.5f, middle );
		return dl->lineRange + 0.5f * Distance( dl->lineStart, dl->lineEnd );
	}
	VectorCopy( dl->origin, middle );
	return dl->radius;
}

#ifndef RD_VISION_GLES
// The moving lights of the view that is drawn, for the surfaces of the level: as draws nobody draws, which
// generic.frag DynamicLight reads by their place, so one pass lights a surface with all of them (VK_DynamicLights).
// Made once a view, while the level itself is drawn: its lights are in its own space then.
static struct {
	const vkFrame_t	*frame;
	int				view;				// rb_viewSerial it was made for
	qboolean		made;				// qfalse: there was no room, a pass for each light
	uint32_t		first;				// where they start in the draws of the frame
	uint32_t		shown;				// a bit for each that reaches into the picture
	float			bounds[MAX_DLIGHTS][4];	//	and the part of it (VK_BallBounds)
} vk_lightList;

static qboolean VK_LightList( qboolean levelView ) {
	vkDraw_t records[MAX_DLIGHTS];

	if ( vk_lightList.frame == vk.frame && vk_lightList.view == rb_viewSerial ) {
		return vk_lightList.made;
	}
	vk_lightList.frame = vk.frame;
	vk_lightList.view = rb_viewSerial;
	vk_lightList.shown = 0;
	for ( int l = 0; l < backEnd.refdef.num_dlights; l++ ) {
		const dlight_t	*dl = &backEnd.refdef.dlights[l];
		vkDraw_t		*draw = &records[l];
		vec3_t			color, middle;
		uint32_t		slot = 0;
		// (the shadows of the players from it only in the view of the level itself, the one the mask was made for)
		const int		channel = levelView ? VK_RT_LightChannel( dl, &slot ) : 0;
		const float		reach = VK_LightBall( dl, middle );

		memset( draw, 0, sizeof( *draw ) );
		VectorScale( dl->color, Com_Clamp( 0.0f, 8.0f, v_dlightScale->value ), color );
		VK_LampDraw( draw, color, dl->transformed, dl->radius, dl->lineStartTransformed, dl->lineEndTransformed, dl->lineRange,
			dl->bandAxisTransformed, dl->bandWidth, dl->spotCos, NULL, NULL );
		draw->tex1 = channel ? slot : tr.dlightImage->texnum;
		draw->grid1[3] = (float)channel;
		if ( VK_BallBounds( middle, reach, vk_lightList.bounds[l] ) ) {
			vk_lightList.shown |= 1u << l;
		}
	}
	vk_lightList.made = VK_AddDrawRecords( records, backEnd.refdef.num_dlights, &vk_lightList.first );
	return vk_lightList.made;
}
#endif

static void VK_DynamicLights( uint32_t transform, int cullMode, vkProgram_t program, uint32_t bones, const vkDraw_t *tessFrom ) {
	const shader_t *shader = tess.shader;
	const shaderStage_t *textured = NULL;
	const textureBundle_t *bundle = NULL;

	// (the lamps of the level that light a player, R_SetupEntityLighting: entity lamps)
	const trRefEntity_t *ent = backEnd.currentEntity;
	const int lamps = ( ent && ent != &tr.worldEntity ) ? ent->numLamps : 0;

	if ( !tr.dlightImage || ( !backEnd.refdef.num_dlights && !lamps ) ) {
		return;
	}
	// the first opaque stage with a plain texture is what the light shines on
	for ( int i = 0; i < shader->numUnfoggedPasses && !textured; i++ ) {
		const shaderStage_t *pStage = &shader->stages[i];

		if ( pStage->stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) {
			continue;
		}
		if ( ( bundle = VK_LightBundle( pStage ) ) != NULL ) {
			textured = pStage;
		}
	}
	// None, as in a reflection with the texture blended over it and the lightmap last (34 of the 58 maps of the game
	// have such surfaces): the texture laid on by a blend. Without one the pass multiplies the frame, which is texture
	// times lightmap, so in a dark room these surfaces hardly took the light. Not one that adds: that is light itself.
	for ( int i = 0; i < shader->numUnfoggedPasses && !textured; i++ ) {
		const shaderStage_t *pStage = &shader->stages[i];
		const uint32_t blend = pStage->stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS );

		if ( blend != ( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA )
			&& blend != ( GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO )
			&& blend != ( GLS_SRCBLEND_ZERO | GLS_DSTBLEND_SRC_COLOR ) ) {
			continue;
		}
		if ( ( bundle = VK_LightBundle( pStage ) ) != NULL ) {
			textured = pStage;
		}
	}

	// VisionJK: the stage with a material gives the light its bumps and its shine, and its texture is what the light
	// shines on, also where it is laid over the lightmap by a blend (the stages of the level). Not one that adds
	// its colour (a sign, a glowing decal): that is light itself.
	const shaderStage_t *matStage = NULL;
	if ( v_pbr->integer && !r_lightmap->integer ) {
		for ( int i = 0; i < shader->numUnfoggedPasses && !matStage; i++ ) {
			const shaderStage_t *pStage = &shader->stages[i];
			const uint32_t dst = pStage->stateBits & GLS_DSTBLEND_BITS;

			// (not a reflection under the texture: its streaks would be lit as if they were the wall)
			if ( pStage->mat && ( pStage->mat->pbr || pStage->mat->normalMap ) && pStage->bundle[0].image && !pStage->bundle[0].isLightmap
				&& pStage->bundle[0].tcGen != TCGEN_ENVIRONMENT_MAPPED
				&& dst != GLS_DSTBLEND_ONE && dst != GLS_DSTBLEND_ONE_MINUS_SRC_COLOR ) {
				matStage = pStage;
			}
		}
		if ( matStage ) {
			textured = matStage;
			bundle = &matStage->bundle[0];
		}
	}

	// What the stage the light shines on is coloured with: the colour of the entity, for rgbGen lightingDiffuseEntity
	// and entity (the skin and the clothes a player picked, a prop the toolgun coloured). The light falls on that
	// colour. Its texture alone is pale, made to take any colour, and a player beside a lamp or a blade lost his.
	vec4_t tint = { 1.0f, 1.0f, 1.0f, 1.0f };
	if ( textured && ent && ent != &tr.worldEntity ) {
		const int forced = VK_EntityRGBGen( textured, ent );
		const int rgbGen = forced ? forced : textured->rgbGen;

		if ( rgbGen == CGEN_LIGHTING_DIFFUSE_ENTITY || rgbGen == CGEN_ENTITY ) {
			VK_ByteColor( ent->e.shaderRGBA, tint );
			// The players of the game with a colour to pick (107 of the 122 such shaders of the game): the texture in
			// the colour first, then the same texture once more by its alpha in no colour, so only what its alpha
			// leaves open is coloured: a stripe, a sash. The light takes the colour there alone (tint[3] 2, generic.frag
			// DynamicLight); with it on all of the texture a body in a moving light was blue all over (their picture
			// 2026-11-25).
			for ( int i = 0; i < shader->numUnfoggedPasses && !forced; i++ ) {
				const shaderStage_t *over = &shader->stages[i];

				if ( over > textured && over->active && over->bundle[0].image == textured->bundle[0].image
					&& ( over->stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) == ( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA )
					&& over->rgbGen != CGEN_LIGHTING_DIFFUSE_ENTITY && over->rgbGen != CGEN_ENTITY ) {
					tint[3] = 2.0f;
				}
			}
		}
	}

	// A model (MD3, Ghoul2: R_AddModelDrawSurf) is lit by the angle alone (grid1.w -1, generic.frag DynamicLight), and it
	// takes no shadow mask: that is made for the points of the level, and on a player it would lay the shadow of his
	// own body onto him.
	const qboolean model = (qboolean)( bones || ( backEnd.currentEntity != &tr.worldEntity
		&& R_GetModelByHandle( backEnd.currentEntity->e.hModel )->type != MOD_BRUSH ) );
	const qboolean levelView = (qboolean)( !backEnd.viewParms.isPortal && !backEnd.viewParms.isPuddle && !backEnd.viewParms.probeFace
		&& !( backEnd.refdef.rdflags & ( RDF_NOWORLDMODEL | RDF_SKYBOXPORTAL ) ) );

	// A light pass draws all of the batch: every surface of the level with this shader that any light touches. The
	// light itself ends at its reach (generic.frag DynamicLight discards what is further), so its pass is cut to the
	// part of the picture that reach covers, and left out when that is none of it. The picture is the same, the
	// pixels the device starts on for nothing are not. Not for a model with a scale (its space is not that of the
	// level), nor in the views with a picture of their own shape. (Checked 2026-11-26: with the passes drawn only
	// outside of their parts the picture was the one without moving lights. The OpenGL ES device, which was not run
	// with it, draws its passes whole as before.)
#ifdef RD_VISION_GLES
	const qboolean cut = qfalse;
#else
	const qboolean cut = (qboolean)( !backEnd.viewParms.probeFace && !backEnd.viewParms.isPuddle
		&& !( ent && ent != &tr.worldEntity && ent->e.nonNormalizedAxes ) );
#endif
	qboolean wasCut = qfalse;
	const uint32_t blend = ( textured ? ( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE ) : ( GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ONE ) ) | GLS_DEPTHFUNC_EQUAL;

	// what a light pass has of the surface, the same for every light on it
	auto surface = [&]( vkDraw_t *draw ) {
		VK_InitDraw( draw, transform, bones );
		draw->flags |= VKD_DLIGHT;
		VK_IdentityTexCoords( draw );
		draw->tex0 = bundle ? VK_BundleTexture( bundle ) : tr.whiteImage->texnum;
		if ( matStage && VK_PbrDraw( matStage, shader, qfalse, draw ) ) {
			// its normal map, rmo map and numbers; the grid and the probes are no part of a lamp
			draw->pbrFlags &= ~VKP_GRID;
			// Tessellated: the bumps are real, no parallax on top of them, but the light does not see them as shapes
			// (they are not in the rays or the shadow maps), so they throw the shadows of the parallax from the same
			// height, in units.
			if ( tessFrom ) {
				draw->pbr[2] = tessFrom->tess[0];
				draw->pbrFlags |= VKP_RAISED;
			}
		}
		VectorCopy4( tint, draw->vertColor );	// (generic.frag DynamicLight: what the texture is coloured with, and where)
	};

#ifndef RD_VISION_GLES
	// The lights on a surface of the level in one pass: the device draws the surface once, looks up its texture, its
	// parallax and its material once, and works out each light that reaches a place as a pass of its own did
	// (generic.frag DynamicLight, the list of the view: VK_LightList). A pass for each light drew all of that again
	// for every light: 5 ms a frame in eight seconds of rocket fire at 2560x1440, where the lights of the blasts
	// reach most of the picture (measured 2026-11-26). Where the light is added, which is where the surface has a
	// texture of its own. A model stays with a pass a light: its lights are in its own space.
	if ( ent == &tr.worldEntity && !bones && textured && cut && tess.dlightBits && VK_LightList( levelView ) ) {
		const uint32_t	bits = (uint32_t)tess.dlightBits & vk_lightList.shown;
		float			bounds[4] = { 1.0f, 1.0f, -1.0f, -1.0f };
		vkDraw_t		draw;

		if ( !bits ) {
			return;		// none of its lights reaches into the picture
		}
		for ( int l = 0; l < backEnd.refdef.num_dlights; l++ ) {
			if ( bits & ( 1u << l ) ) {
				bounds[0] = Q_min( bounds[0], vk_lightList.bounds[l][0] );
				bounds[1] = Q_min( bounds[1], vk_lightList.bounds[l][1] );
				bounds[2] = Q_max( bounds[2], vk_lightList.bounds[l][2] );
				bounds[3] = Q_max( bounds[3], vk_lightList.bounds[l][3] );
			}
		}
		surface( &draw );
		draw.tex1 = tr.dlightImage->texnum;
		draw.decals = vk_lightList.first;
		draw.numDecals = bits;
		VK_ScissorBounds( bounds );
		VK_DrawTess( &draw, VK_TessPass( &draw, tessFrom, program ), blend, cullMode, (qboolean)shader->polygonOffset );
		VK_ScissorBounds( NULL );
		return;
	}
#endif

	// one light pass: a point at in the space of the model reaching radius, or the tube or band of dl; channel: the
	// shadow mask. middle, reach: a ball in the level that holds all the light reaches.
	auto pass = [&]( const vec3_t color, const vec3_t at, float radius, const dlight_t *tube, int channel, uint32_t slot,
		const vec3_t middle, float reach, const float *rectRight = NULL, const float *rectUp = NULL ) {
		vkDraw_t draw;

		if ( cut ) {
			float bounds[4];

			if ( !VK_BallBounds( middle, reach, bounds ) ) {
				return;
			}
			VK_ScissorBounds( bounds );
			wasCut = qtrue;
		}

		surface( &draw );
		draw.tex1 = channel ? slot : tr.dlightImage->texnum;
		VK_LampDraw( &draw, color, at, radius, tube ? tube->lineStartTransformed : NULL, tube ? tube->lineEndTransformed : NULL,
			tube ? tube->lineRange : 0.0f, tube ? tube->bandAxisTransformed : NULL, tube ? tube->bandWidth : 0.0f, tube ? tube->spotCos : 0.0f,
			rectRight, rectUp );
		// the shadows of the players from it, traced a frame ago (vk_rt.cpp): which channel of which mask, in grid1.w
		// and tex1. A model has it negative, -1 - the channel (generic.frag DynamicLight): the mask is made at the
		// pixels of the scene, his own among them, so a leg behind his body is in its shadow.
		draw.grid1[3] = model ? -1.0f - (float)channel : (float)channel;
		VK_DrawTess( &draw, VK_TessPass( &draw, tessFrom, program ), blend, cullMode, (qboolean)shader->polygonOffset );
	};

	for ( int l = 0; l < backEnd.refdef.num_dlights; l++ ) {
		const dlight_t *dl = &backEnd.refdef.dlights[l];
		vec3_t color, middle;
		int channel = 0;
		uint32_t slot = 0;

		if ( !( tess.dlightBits & ( 1 << l ) ) ) {
			continue;	// this surface definately doesn't have any of this light
		}
		VectorScale( dl->color, Com_Clamp( 0.0f, 8.0f, v_dlightScale->value ), color );
#ifndef RD_VISION_GLES
		// (only in the view of the level itself, the one the mask was made for)
		if ( levelView ) {
			channel = VK_RT_LightChannel( dl, &slot );
		}
#endif
		const float reach = VK_LightBall( dl, middle );

		pass( color, dl->transformed, dl->radius, ( dl->lineRange > 0.0f || dl->bandWidth > 0.0f || dl->spotCos > 0.0f ) ? dl : NULL, channel, slot, middle, reach );
	}
	// the lamps of the level that light this player, moved into the space of the model as R_TransformDlights does
	for ( int k = 0; k < lamps; k++ ) {
		vec3_t to, at;

		vec3_t right, up;
		const qboolean rect = (qboolean)( DotProduct( ent->lampRight[k], ent->lampRight[k] ) > 1.0f );

		VectorSubtract( ent->lampOrigin[k], backEnd.ori.origin, to );
		for ( int i = 0; i < 3; i++ ) {
			at[i] = DotProduct( to, backEnd.ori.axis[i] );
			right[i] = DotProduct( ent->lampRight[k], backEnd.ori.axis[i] );
			up[i] = DotProduct( ent->lampUp[k], backEnd.ori.axis[i] );
		}
		// (a panel: all within its reach of its face)
		pass( ent->lampColor[k], at, ent->lampRange[k], NULL, 0, 0, ent->lampOrigin[k],
			ent->lampRange[k] + ( rect ? VectorLength( ent->lampRight[k] ) + VectorLength( ent->lampUp[k] ) : 0.0f ),
			rect ? right : NULL, rect ? up : NULL );
	}
	if ( wasCut ) {
		VK_ScissorBounds( NULL );
	}
}

/*
===============
VK_FogPass

A surface inside a fog volume gets the fog as one more pass: the fog color, with an alpha that grows with the
way through the fog. The alpha comes from the fog image, the coordinates into it from stage.glsl.
===============
*/
static void VK_FogPass( uint32_t transform, int cullMode, vkProgram_t program, uint32_t bones, const vkDraw_t *tessFrom ) {
	const fog_t *fog = tr.world->fogs + tess.fogNum;
	vkDraw_t draw;

	VK_InitDraw( &draw, transform, bones );
	draw.flags |= (uint32_t)TCGEN_FOG << VKD_TCGEN0_SHIFT;
	draw.texMat0[0] = draw.texMat0[5] = 1.0f;
	VK_FogVectors( &draw );
	draw.tex0 = draw.tex1 = tr.fogImage->texnum;
	VK_ByteColor( (const byte *)&fog->colorInt, draw.baseColor );
	VK_DrawTess( &draw, VK_TessPass( &draw, tessFrom, program ), GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA
		| ( tess.shader->fogPass == FP_EQUAL ? GLS_DEPTHFUNC_EQUAL : 0 ), cullMode, (qboolean)tess.shader->polygonOffset );
}

/*
===============
VK_GoreDraw

A saber mark from the device that grows or fades, as RB_SurfaceGhoul() of rd-vanilla does it to the vertices: its
texture coordinates scaled around 0.5 0.5 under the tcMods of the stage, and its alpha (and how bright it may be)
from how far its fade has come
===============
*/
static void VK_GoreDraw( const shaderStage_t *pStage, vkDraw_t *draw ) {
	float scale, fade;

	if ( !VK_BatchGore( &scale, &fade ) ) {
		return;
	}
	if ( scale != 1.0f ) {
		const float k = 0.5f * ( 1.0f - scale );

		for ( int b = 0; b < 2; b++ ) {
			float *mat = b ? draw->texMat1 : draw->texMat0;

			if ( pStage->bundle[b].tcGen != TCGEN_TEXTURE ) {
				continue;
			}
			for ( int row = 0; row < 2; row++ ) {
				float *r = mat + row * 4;

				r[2] += ( r[0] + r[1] ) * k;
				r[0] *= scale;
				r[1] *= scale;
			}
		}
	}
	if ( fade > 0.0f && fade < 1.0f ) {
		draw->fade = Q_ftol( 254.4f * fade ) / 255.0f;
		draw->fadeMode = 1;
	} else if ( fade > 2.0f && fade < 3.0f ) {
		draw->fade = Q_ftol( 254.4f * ( fade - 2.0f ) ) / 255.0f;
		draw->fadeMode = 2;
	}
}

/*
===============
VK_DrawGrass

The surface sprites of a batch of the level from the device: each stage that has them with its texture and blend,
the colors of the sprites as the vertex colors and the texture over each sprite, no culling, as CQuickSpriteSystem
of tr_quicksprite.cpp draws them. Then the fog volume over them.
===============
*/
static void VK_DrawGrass( uint32_t transform ) {
	const shader_t *shader = tess.shader;

	for ( int stage = 1; stage < shader->numUnfoggedPasses; stage++ ) {
		const shaderStage_t *pStage = &tess.xstages[stage];
		uint32_t bones;
		vkDraw_t draw;

		if ( !pStage->active || !pStage->ss || !pStage->ss->surfaceSpriteType || !VK_BindGrass( pStage, stage, &bones ) ) {
			continue;
		}
		memset( &draw, 0, sizeof( draw ) );
		draw.transform = transform;
		draw.bones = bones;
		VK_IdentityTexCoords( &draw );
		draw.tex0 = draw.tex1 = VK_BundleTexture( &pStage->bundle[0] );
		draw.vertColor[0] = draw.vertColor[1] = draw.vertColor[2] = draw.vertColor[3] = 1.0f;
		draw.flags |= VK_AlphaTest( pStage->stateBits );
		VK_GlobalFog( &draw );
		VK_DrawTess( &draw, VKP_GRASS, pStage->stateBits, VKC_NONE, qfalse );
		if ( tess.fogNum && shader->fogPass && r_drawfog->value
			&& ( r_drawfog->integer != 2 || tess.fogNum != tr.world->globalFog ) ) {
			VK_FogPass( transform, VKC_NONE, VKP_GRASS, bones, NULL );
		}
	}
}

/*
===============
VK_SurfaceTessellated

VisionJK: whether a surface with a tessellated stage (R_TessStage) is drawn with its bumps in this view, as the
stage loop of RB_StageIteratorGeneric decides it; then its marks are painted onto it (VK_PaintMarks) and not drawn
as polys of their own.
===============
*/
static qboolean VK_SurfaceTessellated( const shader_t *surface ) {
	const shaderStage_t *stage = R_TessStage( surface );
	vkDraw_t draw;

	if ( !stage || !vk.tessellation || !v_tessellation->integer || backEnd.viewParms.probeFace ) {
		return qfalse;
	}
	VK_InitDraw( &draw, 0, 0 );
	return (qboolean)( VK_PbrDraw( stage, surface->remappedShader ? surface->remappedShader : surface, qfalse, &draw )
		&& ( draw.pbrFlags & VKP_HEIGHT ) );
}

/*
===============
VK_SoftDraw

v_softParticles: a sprite of an effect drawn after the solid level of the view (vk_post.cpp VK_SoftDepth) fades where it
nears it, and right in front of the eye. How it fades follows its blend, so that it goes to what is behind it:
0 by its alpha, 1 its colour to black (added, or taken away), 2 both (added by premultiplied alpha), 3 its colour
to white (multiplied). Nothing that writes the depth or is not blended.
===============
*/
static void VK_SoftDraw( vkDraw_t *draw, uint32_t stateBits ) {
#ifndef RD_VISION_GLES
	const uint32_t src = stateBits & GLS_SRCBLEND_BITS, dst = stateBits & GLS_DSTBLEND_BITS;
	float mode;

	if ( !vk.softReady || ( stateBits & GLS_DEPTHMASK_TRUE ) || !( stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) )
		|| ( draw->flags & ( VKD_PBR | VKD_MATERIAL ) ) ) {
		return;
	}
	if ( dst == GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA ) {
		mode = ( src == GLS_SRCBLEND_ONE ) ? 2.0f : 0.0f;
	} else if ( dst == GLS_DSTBLEND_ONE ) {
		mode = ( src == GLS_SRCBLEND_SRC_ALPHA ) ? 0.0f : 1.0f;
	} else if ( dst == GLS_DSTBLEND_ONE_MINUS_SRC_COLOR ) {
		mode = 1.0f;
	} else if ( ( src == GLS_SRCBLEND_DST_COLOR && dst == GLS_DSTBLEND_ZERO ) || ( src == GLS_SRCBLEND_ZERO && dst == GLS_DSTBLEND_SRC_COLOR ) ) {
		mode = 3.0f;
	} else {
		return;
	}
	draw->flags |= VKD_SOFT;
	draw->tex5 = tr.softDepthImage->texnum;
	// the units in front of the level over which it fades in: 10, or as many as v_softParticles says above 1
	draw->pbr[0] = ( v_softParticles->value > 1.0f ) ? v_softParticles->value : 10.0f;
	draw->pbr[1] = mode;
#else
	(void)draw;
	(void)stateBits;
#endif
}

/*
===============
RB_StageIteratorGeneric

The stages of tess.shader on the geometry in tess
===============
*/
void RB_StageIteratorGeneric( void ) {
	const shader_t *shader = tess.shader;
	uint32_t transform;
	int cullMode;

	// VisionJK: marks on a tessellated surface are painted by it (VK_PaintMarks)
	if ( tess.markTess && VK_SurfaceTessellated( tess.markTess ) ) {
		return;
	}

	const qboolean isStatic = VK_BatchIsStatic();
	float colorScale[3] = { 1.0f, 1.0f, 1.0f };
	vkProgram_t program = VKP_GENERIC;
	uint32_t bones = 0;

	if ( isStatic ) {
		// surfaces of the level whose vertices are on the device, see vk_world.cpp
		if ( !VK_UploadStaticBatch( &bones ) ) {
			return;
		}
		if ( VK_BatchIsSprites() ) {
			program = VKP_SPRITE;
		} else if ( VK_BatchIsSkinned() ) {
			program = VKP_SKINNED;
		} else {
			VK_StaticColorScale( colorScale );
		}
	} else {
		RB_DeformTessGeometry();
		// A body that burns away swells along the line of the fire. rd-vanilla moves the vertices again before
		// every stage, so a second stage lies a little further out. Here all stages share what the first one has.
		if ( backEnd.currentEntity->e.renderfx & ( RF_DISINTEGRATE1 | RF_DISINTEGRATE2 ) ) {
			RB_CalcDisintegrateVertDeform();
		}
		if ( !VK_UploadTess() ) {
			return;
		}
	}
	transform = VK_CurrentTransform();
	cullMode = VK_CullMode( shader->cullType );
	VK_BatchDeform();
	// the depth pre-pass of the level (vk_backend.cpp RB_DepthPrepass): the depth of the batch alone
	if ( rb_depthPrepass ) {
		if ( program == VKP_GENERIC ) {
			vkDraw_t draw;

			VK_InitDraw( &draw, transform, bones );
			VK_DrawTess( &draw, VKP_DEPTH, GLS_DEPTHMASK_TRUE, cullMode, qfalse );
			// (not the glass: its depth is put back after its faces are taken, vk_post.cpp VK_KeepDepth)
			if ( !rb_glassPrepass ) {
				RB_MarkPrepassed( shader );
			}
		}
		return;
	}
	const qboolean prepassed = (qboolean)( !g_bRenderGlowingObjects && backEnd.currentEntity == &tr.worldEntity && RB_ShaderPrepassed( shader ) );
	const qboolean refract = (qboolean)( vk_refraction && tr.screenImage && ( backEnd.currentEntity->e.renderfx & RF_DISTORTION ) );
	// the tessellated stage of the batch, for the passes after the stages (VK_TessPass)
	vkDraw_t tessDraw;
	qboolean haveTessDraw = qfalse;
	// the stage with parallax of the batch, for the plain stages over it (a detail texture)
	vkDraw_t parallaxDraw;
	qboolean haveParallax = qfalse;

	for ( int stage = 0; stage < shader->numUnfoggedPasses; stage++ ) {
		const shaderStage_t *pStage = &tess.xstages[stage];
		const trRefEntity_t *ent = backEnd.currentEntity;
		uint32_t stateBits;
		int forceRGBGen = 0;
		qboolean cpuColors = qfalse;
		vkDraw_t draw;

		if ( !pStage->active ) {
			break;
		}
		// in the glow pass only the stages that glow, and the stages that are for it alone in no other pass
		if ( g_bRenderGlowingObjects ? !pStage->glow : pStage->glowOnly ) {
			continue;
		}
		if ( stage && r_lightmap->integer
			&& !( pStage->bundle[0].isLightmap || pStage->bundle[1].isLightmap || pStage->bundle[0].vertexLightmap ) ) {
			break;
		}
		// surface sprites are generated from the stage, they are not a stage that is drawn
		if ( pStage->ss && pStage->ss->surfaceSpriteType ) {
			continue;
		}

		stateBits = pStage->stateBits;
		if ( ent->e.renderfx & RF_DISINTEGRATE1 ) {
			// we want to be able to rip a hole in the thing being disintegrated, and by doing the depth-testing it avoids some kinds of artefacts, but will probably introduce others?
			stateBits = GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA | GLS_DEPTHMASK_TRUE | GLS_ATEST_GE_C0;
		}
		if ( stage == 0 && prepassed ) {
			// its depth is there already: only where it is the nearest, and nothing written
			stateBits = ( stateBits & ~GLS_DEPTHMASK_TRUE ) | GLS_DEPTHFUNC_EQUAL;
		}
		forceRGBGen = VK_EntityRGBGen( pStage, ent );

		VK_InitDraw( &draw, transform, bones );
		draw.parm[0] = shader->portalRange;
		draw.parm[1] = tess.shaderTime;
		if ( !tess.fading ) {
			cpuColors = VK_StageColors( pStage, forceRGBGen, &draw );
			for ( int i = 0; i < 3; i++ ) {
				draw.vertColor[i] *= colorScale[i];
			}
		} else {
			// a surface that fades out brings its colors in tess.svars.colors
			draw.vertColor[0] = draw.vertColor[1] = draw.vertColor[2] = draw.vertColor[3] = 1.0f;
			cpuColors = qtrue;
		}

		if ( pStage->bundle[0].vertexLightmap && r_vertexLight->integer && !r_uiFullScreen->integer && r_lightmap->integer ) {
			draw.tex0 = tr.whiteImage->texnum;
		} else {
			draw.tex0 = VK_BundleTexture( &pStage->bundle[0] );
		}
		VK_BundleTexCoords( &pStage->bundle[0], draw.texMat0, draw.texTurb0 );
		if ( refract && !pStage->bundle[1].image ) {
			// special distortion effect -rww: the screen behind the surface instead of its texture
			draw.tex0 = tr.screenImage->texnum;
			for ( int i = 0; i < 2; i++ ) {
				for ( int j = 0; j < 3; j++ ) {
					draw.texMat0[i * 4 + j] *= vk_refractionScale[i];
				}
				draw.texMat0[i * 4 + 2] += vk_refractionOffset[i];
			}
			VectorScale4( draw.texTurb0, 0.0f, draw.texTurb0 );
		}
		if ( refract && !pStage->bundle[1].image && ( ent->e.renderfx & RF_REFRACT_REST ) && ent->e.radius > 0.0f ) {
			// the screen behind where each vertex rests: the model need not face the view (RestTexCoord of stage.glsl)
			memset( draw.tcGenVec0, 0, sizeof( draw.tcGenVec0 ) );
			draw.tcGenVec0[0] = 0.5f * glConfig.vidWidth / ent->e.radius;
			draw.tcGenVec0[1] = 0.5f * glConfig.vidHeight / ent->e.radius;
			draw.tcGenVec0[2] = ent->e.shaderTexCoord[0];
			draw.tcGenVec0[3] = ( ent->e.shaderTexCoord[1] > 0.0f ) ? ent->e.shaderTexCoord[1] : 1.0f;
			draw.flags |= (uint32_t)VK_TCGEN_REST << VKD_TCGEN0_SHIFT;
		} else {
			draw.flags |= VK_BundleTcGen( &pStage->bundle[0], draw.tcGenVec0 ) << VKD_TCGEN0_SHIFT;
		}
		draw.tex1 = draw.tex0;
		if ( pStage->bundle[1].image ) {
			draw.tex1 = VK_BundleTexture( &pStage->bundle[1] );
			VK_BundleTexCoords( &pStage->bundle[1], draw.texMat1, draw.texTurb1 );
			draw.flags |= VK_BundleTcGen( &pStage->bundle[1], draw.tcGenVec1 ) << VKD_TCGEN1_SHIFT;
			draw.flags |= ( r_lightmap->integer ? 4u : VK_TexEnv( shader->multitextureEnv ) ) << VKD_TEXENV_SHIFT;
		} else if ( ent->e.renderfx & RF_FORCE_ENT_ALPHA ) {
			// the alpha of the entity over whatever the stage says
			draw.baseColor[3] = ent->e.shaderRGBA[3] / 255.0f;
			draw.vertColor[3] = 0.0f;
			stateBits = GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
			if ( ent->e.renderfx & RF_ALPHA_DEPTH ) {
				// depth write, so faces through the model will be stomped over by nearer ones
				stateBits |= GLS_DEPTHMASK_TRUE;
			}
		}
		// VisionJK: a stage with a material of the material tool (shader keywords rmoMap, roughness, metalness ...)
		// is lit per pixel with GGX by the light it gets anyway, see generic.frag PbrStage
		const stageMaterial_t *mat = pStage->mat;
		vkProgram_t stageProgram = program;
		if ( VK_GlassDraw( pStage, refract, &draw, &stateBits ) ) {
		} else if ( VK_PbrDraw( pStage, shader, refract, &draw ) ) {
			// Tessellation: the triangles of this stage cut on the device and moved by the height of the normal map,
			// which takes the place of the parallax. Only geometry in the layout of the tess arrays, not in a
			// mirror or probe view (their faces stay cheap), and only where the normal map has a height.
			// The borders of the batch go into the frame for generic.tese (VK_TessBorders), so only surfaces of
			// the level.
			uint32_t borders = 0;
			if ( mat->tessHeight > 0.0f && program == VKP_GENERIC && vk.tessellation && v_tessellation->integer
				&& ( draw.pbrFlags & VKP_HEIGHT ) && !backEnd.viewParms.probeFace && VK_TessBorders( &borders ) ) {
				stageProgram = VKP_TESS;
				draw.bones = borders;
				draw.pbr[2] = 0.0f;
				draw.tess[0] = mat->tessHeight;
				draw.tess[1] = mat->tessPlane;
				draw.tess[2] = mat->tessDensity;
				draw.tess[3] = 64.0f;
			}
		} else if ( mat && ( mat->normalMap || mat->specular[0] > 0.0f || mat->specular[2] > 0.0f || mat->wrapLight > 0.0f
			|| mat->sparkle > 0.0f ) && !pStage->bundle[1].image && ( ( draw.flags >> VKD_RGBGEN_SHIFT ) & VKD_RGBGEN_MASK ) ) {
			draw.flags |= VKD_MATERIAL;
			VectorCopy( mat->specular, draw.material );
			draw.material2[0] = mat->wrapLight;
			draw.material2[1] = mat->sparkle;
			if ( mat->normalMap ) {
				draw.tex1 = mat->normalMap->texnum;
				draw.material[3] = 1.0f;
			}
		}
		// VisionJK: a burn mark lit as a groove cut into the surface (groove <depth>), by the light grid of the level
#ifndef RD_VISION_GLES
		if ( mat && mat->groove > 0.0f && stageProgram == program && !refract && !g_bRenderGlowingObjects
			&& ( stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) == ( GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA )
			&& v_pbr->integer && VK_GridDraw( &draw ) ) {
			draw.flags |= VKD_GROOVE;
			draw.material[0] = mat->groove;
			if ( mat->grooveMap ) {
				draw.tex2 = mat->grooveMap->texnum;
				draw.material[1] = 1.0f;
			}
		}
#endif
		// VisionJK: a plain stage over the material stage (a detail texture, tcMod scale) lay flat on top of its parallax
		// and under its tessellated bumps. It follows them: the same shift of the texture, or the same raised triangles.
		// Not a stage with a second texture of its own or a groove (they use those slots), nor a reflection.
		const qboolean plainOver = (qboolean)( !( draw.flags & ( VKD_PBR | VKD_GROOVE ) ) && !pStage->bundle[1].image && !refract
			&& stageProgram == program && program == VKP_GENERIC && pStage->bundle[0].tcGen != TCGEN_ENVIRONMENT_MAPPED );
		qboolean followsTess = qfalse;
		if ( plainOver && haveTessDraw ) {
			stageProgram = VK_TessPass( &draw, &tessDraw, program );
			stateBits |= GLS_DEPTHFUNC_EQUAL;
			followsTess = qtrue;
		} else if ( plainOver && haveParallax ) {
			draw.tex2 = parallaxDraw.tex2;
			draw.flags = ( draw.flags & ~( 15u << VKD_TCGEN1_SHIFT ) ) | ( ( ( parallaxDraw.flags >> VKD_TCGEN0_SHIFT ) & 15u ) << VKD_TCGEN1_SHIFT );
			memcpy( draw.texMat1, parallaxDraw.texMat0, sizeof( draw.texMat1 ) );
			memcpy( draw.texTurb1, parallaxDraw.texTurb0, sizeof( draw.texTurb1 ) );
			memcpy( draw.tcGenVec1, parallaxDraw.tcGenVec0, sizeof( draw.tcGenVec1 ) );
			draw.pbr[2] = parallaxDraw.pbr[2];
			draw.pbr2[0] = parallaxDraw.pbr2[0];
			draw.pbrFlags |= VKP_FOLLOW;
		} else if ( ( draw.flags & VKD_PBR ) && stageProgram == program && ( draw.pbrFlags & VKP_HEIGHT ) && draw.pbr[2] > 0.0f
			&& !haveParallax ) {
			parallaxDraw = draw;
			haveParallax = qtrue;
		}
		draw.flags |= VK_AlphaTest( stateBits );
		// VisionJK: the glow map of a lamp panel (a stage added onto it) shines brighter than its texture (v_panelGlow)
		if ( shader->lampPanel && v_panelGlow->value > 0.0f ) {
			const uint32_t dst = stateBits & GLS_DSTBLEND_BITS;

			if ( dst == GLS_DSTBLEND_ONE || dst == GLS_DSTBLEND_ONE_MINUS_SRC_COLOR ) {
				draw.brighten = 1.0f + Com_Clamp( 0.0f, 16.0f, v_panelGlow->value );
			}
		}
		VK_GoreDraw( pStage, &draw );
		if ( isStatic ) {
			draw.styles = VK_StaticStyles();
		}
		if ( VK_GlobalFog( &draw ) && pStage->mGLFogColorOverride ) {
			// some stages want to fade to black or white, not to the fog color
			const float c = ( pStage->mGLFogColorOverride == GLFOGOVERRIDE_WHITE ) ? 1.0f : 0.0f;

			VectorSet( draw.fogColor, c, c, c );
		}

		// the run of the light passes draws no stage, it only keeps the tessellated one for VK_DynamicLights
		if ( rb_dlightsOnly ) {
			if ( stageProgram == VKP_TESS && !followsTess ) {
				tessDraw = draw;
				haveTessDraw = qtrue;
			}
			continue;
		}
		if ( shader == tr.distortionShader && !pStage->bundle[1].image ) {
			// The game asks for this shader by its number, 2: a cloaked player, the trail of cg_saberTrail 2. Such a
			// surface is not drawn. It marks its shape in the stencil buffer, both sides, where nothing is in front
			// of it, and RB_DistortionFill() puts a bent copy of the screen into that shape when the view is done.
			vk.stencil = &vk_distortionStencil;
			VK_DrawTess( &draw, program, GLS_SRCBLEND_ZERO | GLS_DSTBLEND_ONE, VKC_NONE, (qboolean)shader->polygonOffset );
			vk.stencil = NULL;
			tr_stencilled = true;
			continue;
		}
		if ( cpuColors ) {
			VK_TessColors( tess.svars.colors );
		}
		if ( stageProgram == VKP_SPRITE ) {
			VK_SoftDraw( &draw, stateBits );
		}
		VK_DrawTess( &draw, stageProgram, stateBits, ( refract && !pStage->bundle[1].image ) ? VKC_NONE : cullMode,
			(qboolean)shader->polygonOffset );
		if ( stageProgram == VKP_TESS && !followsTess && !g_bRenderGlowingObjects ) {
			tessDraw = draw;
			haveTessDraw = qtrue;
		}
		if ( cpuColors ) {
			VK_TessColors( NULL );
		}
	}

	// now do any dynamic lighting needed. Also in the glow pass, as rd-vanilla does: a surface whose shader has a
	// stage that glows gets the light on its texture added to the glow as well, so it shines more where a blade
	// lights it.
	// (the first run of the list leaves them to the run of the light passes after the shadows, rb_deferDlights)
	if ( ( tess.dlightBits || ( backEnd.currentEntity != &tr.worldEntity && backEnd.currentEntity->numLamps ) )
		&& shader->sort <= SS_OPAQUE && !( shader->surfaceFlags & ( SURF_NODLIGHT | SURF_SKY ) )
		&& ( rb_dlightsOnly || g_bRenderGlowingObjects || !rb_deferDlights ) ) {
		VK_DynamicLights( transform, cullMode, program, bones, haveTessDraw ? &tessDraw : NULL );
	}
	if ( rb_dlightsOnly ) {
		return;
	}
	// VisionJK: the marks on a tessellated surface, painted onto its bumps
	if ( haveTessDraw && !g_bRenderGlowingObjects && backEnd.refdef.numPolys ) {
		VK_PaintMarks( transform, cullMode, program, bones, &tessDraw );
	}
	// now do fog
	if ( tr.world && ( tess.fogNum != tr.world->globalFog || r_drawfog->value != 2 ) && r_drawfog->value && tess.fogNum
		&& shader->fogPass ) {
		VK_FogPass( transform, cullMode, program, bones, haveTessDraw ? &tessDraw : NULL );
	}
	// draw debugging stuff: the triangles of the batch as white lines over everything (DrawTris of rd-vanilla)
	if ( r_showtris->integer && vk.wireframe ) {
		vkDraw_t draw;

		VK_InitDraw( &draw, transform, bones );
		draw.tex0 = draw.tex1 = tr.whiteImage->texnum;
		VectorSet4( draw.baseColor, 1.0f, 1.0f, 1.0f, 1.0f );
		VK_SetDepthRange( 0.0f, 0.0f );
		VK_DrawTess( &draw, program, GLS_POLYMODE_LINE | GLS_DEPTHMASK_TRUE, cullMode, qfalse );
		VK_SetDepthRange( 0.0f, 1.0f );
	}
	// Now check for surfacesprites: grass and the like that tr_surfacesprites.cpp grows on the triangles of the
	// batch. It hands quads to tr_quicksprite.cpp, which draws them through vk_gl.cpp. Surfaces of the level have
	// theirs in a buffer on the device (vk_world.cpp, shaders/grass.vert).
	if ( r_surfaceSprites->integer && isStatic ) {
		VK_DrawGrass( transform );
	}
	if ( r_surfaceSprites->integer && !isStatic ) {
		for ( int stage = 1; stage < shader->numUnfoggedPasses; stage++ ) {
			if ( tess.xstages[stage].ss && tess.xstages[stage].ss->surfaceSpriteType ) {
				RB_DrawSurfaceSprites( &tess.xstages[stage], &tess );
			}
		}
	}
}

/*
===============
VK_DrawNormals

r_shownormals: the normal of every vertex of the batch as a white line of two units that nothing covers (DrawNormals
of rd-vanilla). The vertices are the ones of the tess arrays, VK_ShaderIsStatic() keeps every batch there while the
cvar is set.
===============
*/
static void VK_DrawNormals( void ) {
	static vec4_t xyz[SHADER_MAX_VERTEXES * 2];
	static vec2_t texCoords[SHADER_MAX_VERTEXES * 2][NUM_TEX_COORDS];	// stay zero, the texture is white
	static color4ub_t colors[SHADER_MAX_VERTEXES * 2];					// stay zero, the color is the one of the draw
	static glIndex_t indexes[SHADER_MAX_VERTEXES * 2];
	const int numVerts = tess.numVertexes * 2;
	vkDraw_t draw;

	for ( int i = 0; i < tess.numVertexes; i++ ) {
		VectorCopy( tess.xyz[i], xyz[i * 2] );
		VectorMA( tess.xyz[i], 2.0f, tess.normal[i], xyz[i * 2 + 1] );
		indexes[i * 2] = (glIndex_t)( i * 2 );
		indexes[i * 2 + 1] = (glIndex_t)( i * 2 + 1 );
	}
	if ( !VK_UploadGeometry( xyz, NULL, texCoords, colors, numVerts, indexes, numVerts ) ) {
		return;
	}
	memset( &draw, 0, sizeof( draw ) );
	draw.transform = VK_CurrentTransform();
	draw.tex0 = draw.tex1 = tr.whiteImage->texnum;
	VectorSet4( draw.baseColor, 1.0f, 1.0f, 1.0f, 1.0f );
	VK_SetDepthRange( 0.0f, 0.0f );
	VK_DrawTess( &draw, VKP_GENERIC, VK_GLS_LINES | GLS_DEPTHMASK_TRUE, VKC_NONE, qfalse );
	VK_SetDepthRange( 0.0f, 1.0f );
}

/*
===============
RB_BeginSurface

We must set some things up before beginning any tesselation, because a surface may be forced to perform a
RB_End due to overflow.
===============
*/
void RB_BeginSurface( shader_t *shader, int fogNum ) {
	shader_t *state = ( shader->remappedShader ) ? shader->remappedShader : shader;

	tess.numIndexes = 0;
	tess.numVertexes = 0;
	tess.shader = state;
	tess.fogNum = fogNum;
	tess.dlightBits = 0;		// will be OR'd in by surface functions
	tess.xstages = state->stages;
	tess.numPasses = state->numUnfoggedPasses;
	tess.currentStageIteratorFunc = shader->sky ? RB_StageIteratorSky : RB_StageIteratorGeneric;
	tess.shaderTime = backEnd.refdef.floatTime - tess.shader->timeOffset;
	if ( tess.shader->clampTime && tess.shaderTime >= tess.shader->clampTime ) {
		tess.shaderTime = tess.shader->clampTime;
	}
	tess.fading = false;
	tess.markTess = NULL;
	tess.registration++;
	VK_BatchBegin();
}

/*
===============
RB_EndSurface
===============
*/
void RB_EndSurface( void ) {
	if ( tess.numIndexes == 0 ) {
		return;
	}
	if ( tess.indexes[SHADER_MAX_INDEXES - 1] != 0 ) {
		Com_Error( ERR_DROP, "RB_EndSurface() - SHADER_MAX_INDEXES hit" );
	}
	if ( tess.xyz[SHADER_MAX_VERTEXES - 1][0] != 0 ) {
		Com_Error( ERR_DROP, "RB_EndSurface() - SHADER_MAX_VERTEXES hit" );
	}

	// A batch that is skipped is emptied all the same: the end of a view sets tess.shader to NULL (RB_DrawSurfs),
	// and the next flush of what was left behind read that NULL. rd-vanilla keeps the shader and never noticed.
	// Happened with a sky portal that the server adds to a level (JoF on t2_rancor, 2026-11-08).
	// for debugging of sort order issues, stop rendering after a given sort value
	if ( r_debugSort->integer && r_debugSort->integer < tess.shader->sort ) {
		tess.numIndexes = 0;
		return;
	}
	if ( skyboxportal ) {
		// world
		if ( !( backEnd.refdef.rdflags & RDF_SKYBOXPORTAL ) ) {
			if ( tess.currentStageIteratorFunc == RB_StageIteratorSky ) {
				// don't process these tris at all
				tess.numIndexes = 0;
				return;
			}
		}
		// portal sky (of the scene that is drawn: drawskyboxportal is of the last scene of the frame, a model in the HUD
		// took what stands in the portal sky away)
		else if ( !( backEnd.refdef.rdflags & RDF_DRAWSKYBOX ) ) {
			if ( tess.currentStageIteratorFunc != RB_StageIteratorSky ) {
				// /only/ process sky tris
				tess.numIndexes = 0;
				return;
			}
		}
	}

	backEnd.pc.c_shaders++;
	backEnd.pc.c_vertexes += tess.numVertexes;
	backEnd.pc.c_indexes += tess.numIndexes;
	backEnd.pc.c_totalIndexes += tess.numIndexes * tess.numPasses;

	tess.currentStageIteratorFunc();

	// draw debugging stuff
	if ( r_shownormals->integer ) {
		VK_DrawNormals();
	}

	// clear shader so we can tell we don't have any unclosed surfaces
	tess.numIndexes = 0;
}

