/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// ParticleSys.h //////////////////////////////////////////////////////////////////////////////////
// Particle System type definitions
// Author: Michael S. Booth, November 2001
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/AsciiString.h"
#include "Common/GameMemory.h"
#include "Common/GameType.h"
#include "Common/Snapshot.h"
#include "Common/SubsystemInterface.h"
#include "GameClient/ClientRandomValue.h"

#include "WWMath/matrix3d.h"		///< @todo Replace with our own matrix library
#include "Common/STLTypedefs.h"


/// @todo Once the client framerate is decoupled, the frame counters within will have to become time-based

class Particle;
class ParticleSystem;
class ParticleSystemManager;
class Drawable;
class Object;
struct FieldParse;
class INI;
class FXList;
class DebugWindowDialog;		// really ParticleEditorDialog
class RenderInfoClass;			// ick

enum ParticleSystemID CPP_11(: Int)
{
	INVALID_PARTICLE_SYSTEM_ID = 0
};

constexpr const UnsignedInt INVALID_VOLUME_PARTICLE_DEPTH = 0; //The volume depth is not initialized
constexpr const UnsignedInt DEFAULT_VOLUME_PARTICLE_DEPTH = 1; //The Default is not to do the volume thing!
constexpr const UnsignedInt MIN_VOLUME_PARTICLE_DEPTH = 2;
constexpr const UnsignedInt OPTIMUM_VOLUME_PARTICLE_DEPTH = 6;
constexpr const UnsignedInt MAX_VOLUME_PARTICLE_DEPTH = 16;

// TheSuperHackers @info The X and Y angles are not necessary for particles because there are only 2 placement modes:
// Billboard (always facing camera) and Ground Aligned, which overwrite any rotations on the X and Y axis by design.
// Therefore particles can only be rotated on the Z axis. Zero Hour never had X and Y angles, but Generals did.
#define PARTICLE_USE_XY_ROTATION (0)

//--------------------------------------------------------------------------------------------------------------

enum { MAX_KEYFRAMES=8 };

struct Keyframe
{
	Real value;
	UnsignedInt frame;
};

struct RGBColorKeyframe
{
	RGBColor color;
	UnsignedInt frame;
};

enum ParticlePriorityType CPP_11(: Int)
{
	INVALID_PRIORITY = 0,
	PARTICLE_PRIORITY_LOWEST = 1,
//	FLUFF = PARTICLE_PRIORITY_LOWEST,		///< total and absolute fluff
//	DEBRIS,		///< debris related particles
//	NATURE,	///< neato effects we just might see in the world
//	WEAPON,		///< Weapons firing and flying in the air
//	DAMAGE,		///< taking damage/dying explosions
//	SPECIAL,	///< super special top priority like a superweapon

	WEAPON_EXPLOSION = PARTICLE_PRIORITY_LOWEST,
	SCORCHMARK,
	DUST_TRAIL,
	BUILDUP,
	DEBRIS_TRAIL,
	UNIT_DAMAGE_FX,
	DEATH_EXPLOSION,
	SEMI_CONSTANT,
	CONSTANT,
	WEAPON_TRAIL,
	AREA_EFFECT,
	CRITICAL,				///< super special top priority like a superweapon
	ALWAYS_RENDER,	///< used for logically important display (not just fluff), so must never be culled, regardless of particle cap, lod, etc
	// !!! *Noting* goes here ... special is the top priority !!!
	NUM_PARTICLE_PRIORITIES,
	PARTICLE_PRIORITY_HIGHEST = NUM_PARTICLE_PRIORITIES - 1,
};

/**
 * This structure is filled out and passed to the constructor of a Particle to initialize it
 */
class ParticleInfo : public Snapshot
{

public:

	ParticleInfo();

	Coord3D m_vel;															///< initial velocity
	Coord3D m_pos;															///< initial position
	Coord3D m_emitterPos;												///< position of the emitter
	Real m_bornPhase;														///< Tiberium Project: how far along its emitter's move of that logic frame it was put (0 to 1; not saved)
	Real m_velDamping;													///< velocity damping coefficient

#if PARTICLE_USE_XY_ROTATION
	Real m_angleX;															///< initial angle around X axis
	Real m_angleY;															///< initial angle around Y axis
#endif
	Real m_angleZ;															///< initial angle around Z axis
#if PARTICLE_USE_XY_ROTATION
	Real m_angularRateX;												///< initial angle around X axis
	Real m_angularRateY;												///< initial angle around Y axis
#endif
	Real m_angularRateZ;												///< initial angle around Z axis
	Real m_angularDamping;											///< angular velocity damping coefficient

	UnsignedInt m_lifetime;											///< lifetime of this particle

	Real m_size;																///< size of the particle
	Real m_sizeRate;														///< rate of change of size
	Real m_sizeRateDamping;											///< damping of size change rate

	Keyframe m_alphaKey[ MAX_KEYFRAMES ];
	RGBColorKeyframe m_colorKey[ MAX_KEYFRAMES ];

	Real m_colorScale;													///< color "scaling" coefficient

	Real m_windRandomness;											///< multiplier for wind randomness per particle

	Bool m_particleUpTowardsEmitter;						///< if this is true, then the 0.0 Z rotation should actually
																							///< correspond to the direction of the emitter.

	// Tiberium Project @feature lightning (not saved): the bolt of the system this particle is a point of
	// (-1: none) and where along it (0 at the system, 1 at its target)
	Int m_lightningBolt;
	Real m_lightningT;

protected:

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

};


/**
 * An individual particle created by a ParticleSystem.
 * NOTE: Particles cannot exist without a parent particle system.
 */
class Particle : public MemoryPoolObject,
								 public ParticleInfo
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( Particle, "ParticlePool" )

public:

	Particle( ParticleSystem *system, const ParticleInfo *data );

	Bool update(); ///< update this particle's behavior - return false if dead

	void draw( Real timeScale ); ///< render update
	void doWindMotion( Real timeScale ); ///< do wind motion (if present) from particle system

	void applyForce( const Coord3D *force );		///< add the given acceleration

	const Coord3D *getPosition() { return &m_pos; }
	Real getSize() { return m_size; }
	Real getAngle() { return m_angleZ; }
	Real getAlpha() { return m_alpha; }
	const RGBColor *getColor() { return &m_color; }
	void setColor( RGBColor *color ) { m_color = *color; }

	Bool isInvisible();										///< return true if this particle is invisible
	Bool isCulled () {return m_isCulled;}				///< return true if the particle falls off the edge of the screen
	Bool isAheadOfDrawnEmitter( Real logicFramePhase ) const;	///< Tiberium Project: put where its moving emitter is not drawn yet (drawables drawn between logic frames)
	void setIsCulled (Bool enable) { m_isCulled = enable;}		///< set particle to not visible because it's outside view frustum

	void controlParticleSystem( ParticleSystem *sys ) { m_systemUnderControl = sys; }
	void detachControlledParticleSystem() { m_systemUnderControl = nullptr; }

	// get priority of this particle ... which is the priority of the system it belongs to
	ParticlePriorityType getPriority();

	UnsignedInt getPersonality() { return m_personality; };
	void setPersonality(UnsignedInt p) { m_personality = p; };

	UnsignedInt getElapsedFrames() const;

	/// Tiberium Project @feature particle trails: the points it left behind (see ParticleSystemTemplate::getTrailLength),
	/// 0 the newest
	Int getTrailPointCount() const { return m_trailCount; }
	const Coord3D &getTrailPoint( Int i ) const { return m_trail[ ( m_trailHead + m_trailCapacity - i ) % m_trailCapacity ]; }

protected:

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

	void computeAlphaRate();							///< compute alpha rate to get to next key
	void computeColorRate();							///< compute color change to get to next key
	Bool hasExactKeyFrames() const;				///< Tiberium Project: the system's template asks for ExactKeyFrames

public:
	Particle *				m_systemNext;
	Particle *				m_systemPrev;
	Particle *				m_overallNext;
	Particle *				m_overallPrev;

protected:
	ParticleSystem *	m_system;										///< the particle system this particle belongs to
	UnsignedInt				m_personality;							    ///< each new particle assigned a number one higher than the previous

	// most of the particle data is derived from ParticleInfo

	Coord3D						m_accel;														///< current acceleration
	UnsignedInt				m_lifetimeLeft;									///< lifetime remaining, if zero -> destroy
	UnsignedInt				m_createTimestamp;							///< frame this particle was created
	UnsignedInt				m_bornUpdate;										///< Tiberium Project: the manager's update it was made in (not saved)

	Real							m_alpha;																///< current alpha of this particle
	Real							m_alphaRate;														///< current rate of alpha change
	Int								m_alphaTargetKey;												///< next index into key array

	RGBColor					m_color;														///< current color of this particle
	RGBColor					m_colorRate;												///< current rate of color change
	Int								m_colorTargetKey;												///< next index into key array


	Bool							m_isCulled;														///< status of particle relative to screen bounds
	Bool							m_groundCollided;											///< Tiberium Project: it has come down to the ground (GroundCollisionFX; not saved)
	// Tiberium Project @feature particle trails (not saved: a trail is begun anew): where it was, a point every
	// m_trailStride updates, the newest at m_trailHead
	Coord3D *					m_trail;
	UnsignedByte			m_trailCapacity;
	UnsignedByte			m_trailCount;
	UnsignedByte			m_trailHead;
	UnsignedByte			m_trailStride;
	UnsignedByte			m_trailTick;
public:
	Bool							m_inSystemList;
	Bool							m_inOverallList;

	union
	{
		ParticleSystem *	m_systemUnderControl;			///< the particle system attached to this particle (not the system that created us)
		ParticleSystemID	m_systemUnderControlID;	///< id of system attached to this particle (not the system that created us);
	};

};

/**
 * All of the properties of a particle system, used by both ParticleSystemTemplates
 * and ParticleSystem classes.
 */
class ParticleSystemInfo : public Snapshot
{

public:

	ParticleSystemInfo();												///< to set defaults.

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

	void validate();

	Bool m_isOneShot;														///< if true, destroy system after one burst has occurred

	enum ParticleShaderType
	{
		INVALID_SHADER=0, ADDITIVE, ALPHA, ALPHA_TEST, MULTIPLY,
		PARTICLE_SHADER_TYPE_COUNT
	}
	m_shaderType;																///< how this particle is rendered

	enum ParticleType
	{
		INVALID_TYPE=0, PARTICLE, DRAWABLE, STREAK, VOLUME_PARTICLE, SMUDGE, ///< is a particle a 2D-screen-facing particle, or a Drawable, or a Segment in a streak?
		PARTICLE_TYPE_COUNT
	}
	m_particleType;

	AsciiString m_particleTypeName;							///< if PARTICLE, texture filename, if DRAWABLE, Drawable name

#if PARTICLE_USE_XY_ROTATION
	GameClientRandomVariable m_angleX;										///< initial angle around X axis
	GameClientRandomVariable m_angleY;										///< initial angle around Y axis
#endif
	GameClientRandomVariable m_angleZ;										///< initial angle around Z axis
#if PARTICLE_USE_XY_ROTATION
	GameClientRandomVariable m_angularRateX;							///< initial angle around X axis
	GameClientRandomVariable m_angularRateY;							///< initial angle around Y axis
#endif
	GameClientRandomVariable m_angularRateZ;							///< initial angle around Z axis
	GameClientRandomVariable m_angularDamping;						///< angular velocity damping coefficient

	GameClientRandomVariable m_velDamping;								///< velocity damping factor

	GameClientRandomVariable m_lifetime;									///< lifetime of emitted particles
	UnsignedInt m_systemLifetime;								///< lifetime of the particle system

	GameClientRandomVariable m_startSize;									///< initial size of emitted particles
	GameClientRandomVariable m_startSizeRate;							///< change in start size of emitted particles
	GameClientRandomVariable m_sizeRate;									///< rate of change of size
	GameClientRandomVariable m_sizeRateDamping;						///< damping of size change


	UnsignedInt m_volumeParticleDepth;								///< how many layers deep to draw the particle, if >1

	struct RandomKeyframe
	{
		GameClientRandomVariable var;												///< the range of values at this keyframe
		UnsignedInt frame;												///< the frame number
	};


	RandomKeyframe m_alphaKey[ MAX_KEYFRAMES ];	///< alpha of particle
	RGBColorKeyframe m_colorKey[ MAX_KEYFRAMES ];	///< color of particle

	typedef Int Color;

	void tintAllColors( Color tintColor );
	/// Tiberium Project @feature C&C4's house-coloured particles: every colour key times the house colour, its
	/// saturation scaled (0 grey, 1 as it is, above 1 more vivid)
	void applyHouseColor( Color houseColor, Real saturation );

	GameClientRandomVariable m_colorScale;								///< color coefficient

	GameClientRandomVariable m_burstDelay;								///< time between particle emissions
	GameClientRandomVariable m_burstCount;								///< number of particles emitted per burst

	GameClientRandomVariable m_initialDelay;							///< delay before particles begin emitting

	Coord3D m_driftVelocity;										///< additional velocity added to all particles
	Real m_gravity;															///< gravity acceleration (global Z) for particles in this system

	AsciiString m_slaveSystemName;							///< if non-empty, create a system whose particles track this system's
	Coord3D m_slavePosOffset;										///< positional offset of slave particles relative to master's

	AsciiString m_attachedSystemName;						///< if non-empty, create a system attached to each particle of this system

	//-------------------------------------------------------
	// The direction and speed at which particles are emitted
	enum EmissionVelocityType
	{
		INVALID_VELOCITY=0, ORTHO, SPHERICAL, HEMISPHERICAL, CYLINDRICAL, OUTWARD,
		EMISSION_VELOCITY_TYPE_COUNT
	}
	m_emissionVelocityType;

	ParticlePriorityType m_priority;

	union
	{
		struct
		{
			GameClientRandomVariable x;												///< initial speed of particle along X axis
			GameClientRandomVariable y;												///< initial speed of particle along Y axis
			GameClientRandomVariable z;												///< initial speed of particle along Z axis
		}
		ortho;

		struct
		{
			GameClientRandomVariable speed;										///< initial speed of particle along random radial direction
		}
		spherical, hemispherical;

		struct
		{
			GameClientRandomVariable radial;									///< initial speed of particle in the disk
			GameClientRandomVariable normal;									///< initial speed of particle perpendicular to disk
		}
		cylindrical;

		struct
		{
			GameClientRandomVariable speed;										///< speed outward from emission volume
			GameClientRandomVariable otherSpeed;							///< speed along "other" axis, such as cylinder length
		}
		outward;
	}
	m_emissionVelocity;

	//----------------------------------------------------------
	// The volume of space where particles are initially created
	// Note that the volume is relative to the system's position and orientation
	enum EmissionVolumeType
	{
		INVALID_VOLUME=0, POINT, LINE, BOX, SPHERE, CYLINDER,
		EMISSION_VOLUME_TYPE_COUNT
	}
	m_emissionVolumeType;												///< the type of volume where particles are created

	union emissionVolumeUnion
	{
		// point just uses system's position

		// line
		struct
		{
			Coord3D start, end;
		}
		line;

		// box
		struct
		{
			Coord3D halfSize;
		}
		box;

		// sphere
		struct
		{
			Real radius;
		}
		sphere;

		// cylinder
		struct
		{
			Real radius;
			Real length;
		}
		cylinder;
	}
	m_emissionVolume;														///< the dimensions of the emission volume

	Bool m_isEmissionVolumeHollow;							///< if true, only create particles at boundary of volume

	enum ParticleAlignmentType CPP_11(: Int)
	{
		PARTICLE_ALIGNMENT_BILLBOARD = 0,
		PARTICLE_ALIGNMENT_XYPLANAR,
		PARTICLE_ALIGNMENT_TYPE_COUNT
	};
	ParticleAlignmentType m_particleAlignment;		///< align particles toward the camera or with the XY plane.
	Bool m_isEmitAboveGroundOnly;								///< if true, only emit particles when the system is above ground.
	Bool m_isParticleUpTowardsEmitter;					///< if true, align the up direction to be towards the emitter.

	enum WindMotion
	{
		WIND_MOTION_INVALID = 0,
		WIND_MOTION_NOT_USED,
		WIND_MOTION_PING_PONG,
		WIND_MOTION_CIRCULAR,

		WIND_MOTION_COUNT
	};
	WindMotion m_windMotion;				///< motion of the wind angle updating
	Real m_windAngle;								///< angle of the "wind" associated with this system
	Real m_windAngleChange;					///< current how fast the angle changes (higher=faster change)
	Real m_windAngleChangeMin;			///< min for angle change
	Real m_windAngleChangeMax;			///< max for angle change
	Real m_windMotionStartAngle;						///< (for ping pong) angle 1 of the ping pong
	Real m_windMotionStartAngleMin;					///< (for ping pong) min angle for angle 1
	Real m_windMotionStartAngleMax;					///< (for ping pong) max angle for angle 1
	Real m_windMotionEndAngle;							///< (for ping pong) angle 2 of the ping pong
	Real m_windMotionEndAngleMin;						///< (for ping pong) min angle for angle 2
	Real m_windMotionEndAngleMax;						///< (for ping pong) max angel for angle 2
	Byte m_windMotionMovingToEndAngle;			///< (for ping pong) TRUE if we're moving "towards" the end angle

};

//--------------------------------------------------------------------------------------------------------------

#ifdef DEFINE_PARTICLE_SYSTEM_NAMES

/**** NOTE: These MUST be kept in sync with the enumerations above *****/

static const char *const ParticleShaderTypeNames[] =
{
	"NONE",
	"ADDITIVE",
	"ALPHA",
	"ALPHA_TEST",
	"MULTIPLY",
	nullptr
};
static_assert(ARRAY_SIZE(ParticleShaderTypeNames) == ParticleSystemInfo::PARTICLE_SHADER_TYPE_COUNT + 1, "Incorrect array size");

static const char *const ParticleTypeNames[] =
{
	"NONE",
	"PARTICLE",
	"DRAWABLE",
	"STREAK",
	"VOLUME_PARTICLE",
	"SMUDGE",
	nullptr
};
static_assert(ARRAY_SIZE(ParticleTypeNames) == ParticleSystemInfo::PARTICLE_TYPE_COUNT + 1, "Incorrect array size");

static const char *const EmissionVelocityTypeNames[] =
{
	"NONE",
	"ORTHO",
	"SPHERICAL",
	"HEMISPHERICAL",
	"CYLINDRICAL",
	"OUTWARD",
	nullptr
};
static_assert(ARRAY_SIZE(EmissionVelocityTypeNames) == ParticleSystemInfo::EMISSION_VELOCITY_TYPE_COUNT + 1, "Incorrect array size");

static const char *const EmissionVolumeTypeNames[] =
{
	"NONE",
	"POINT",
	"LINE",
	"BOX",
	"SPHERE",
	"CYLINDER",
	nullptr
};
static_assert(ARRAY_SIZE(EmissionVolumeTypeNames) == ParticleSystemInfo::EMISSION_VOLUME_TYPE_COUNT + 1, "Incorrect array size");

static const char *const ParticlePriorityNames[] =
{
	"NONE",
	"WEAPON_EXPLOSION",
	"SCORCHMARK",
	"DUST_TRAIL",
	"BUILDUP",
	"DEBRIS_TRAIL",
	"UNIT_DAMAGE_FX",
	"DEATH_EXPLOSION",
	"SEMI_CONSTANT",
	"CONSTANT",
	"WEAPON_TRAIL",
	"AREA_EFFECT",
	"CRITICAL",
	"ALWAYS_RENDER",
	nullptr
};
static_assert(ARRAY_SIZE(ParticlePriorityNames) == NUM_PARTICLE_PRIORITIES + 1, "Incorrect array size");

static const char *const GroundAlignmentTypeNames[] =
{
	"No",
	"Yes",
	nullptr
};
static_assert(ARRAY_SIZE(GroundAlignmentTypeNames) == ParticleSystemInfo::PARTICLE_ALIGNMENT_TYPE_COUNT + 1, "Incorrect array size");

static const char *const WindMotionNames[] =
{
	"NONE",
	"Unused",
	"PingPong",
	"Circular",
	nullptr
};
static_assert(ARRAY_SIZE(WindMotionNames) == ParticleSystemInfo::WIND_MOTION_COUNT + 1, "Incorrect array size");

#endif

/**
 * A ParticleSystemTemplate, used by the ParticleSystemManager to instantiate ParticleSystems.
 */
class ParticleSystemTemplate : public MemoryPoolObject, protected ParticleSystemInfo
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( ParticleSystemTemplate, "ParticleSystemTemplatePool" )

public:
	ParticleSystemTemplate( const AsciiString &name );

	void validate();

	const AsciiString& getName() const { return m_name; }

	// This function was made const because of update modules' module data being all const.
	ParticleSystem *createSlaveSystem( Bool createSlaves = TRUE ) const ;					///< if returns non-null, it is a slave system for use

	const FieldParse *getFieldParse() const { return m_fieldParseTable; }	///< Parsing from INI access
	static void parseRGBColorKeyframe( INI* ini, void *instance, void *store, const void* /*userData*/ );
	static void parseRandomKeyframe( INI* ini, void *instance, void *store, const void* /*userData*/ );
	static void parseRandomRGBColor( INI* ini, void *instance, void *store, const void* /*userData*/ );
	static void parseRandomRGBColorRate( INI* ini, void *instance, void *store, const void* /*userData*/ );

	/// Tiberium Project @feature sprite-sheet particles (C&C4's "video textures"): the texture is a
	/// square grid of frames, frame 0 top left, row by row. Drawing only.
	enum TextureFrameMode
	{
		TEXTURE_FRAMES_LOOP = 0,		///< through all the frames by the particle's age, again and again
		TEXTURE_FRAMES_RANDOM,			///< one frame per particle, picked at random, for its life
		TEXTURE_FRAMES_ROW,				///< along one row (TextureFrameRow) by age, holding the last
		TEXTURE_FRAMES_RANDOM_ROW		///< along a row picked at random by age, holding the last
	};
	UnsignedInt getTextureFrames() const { return m_textureFrames; }
	UnsignedInt getTextureGrid() const { return m_textureGrid; }
	UnsignedInt getTextureFramesPerRow() const { return m_textureFramesPerRow; }
	Int getTextureFrameMode() const { return m_textureFrameMode; }
	UnsignedInt getTextureFrameRow() const { return m_textureFrameRow; }
	Real getTextureFrameSpeed() const { return m_textureFrameSpeed; }

	/// Tiberium Project @feature whether the scene's light falls on the particles (lit smoke). Drawing
	/// only. C&C4 lights only the systems it draws with its lit particle shader, so its fireballs, which
	/// are alpha-blended sprite sheets, glow at night as they should.
	enum ParticleLighting
	{
		PARTICLE_LIGHTING_AUTO = 0,		///< alpha-blended and alpha-tested systems lit, additive ones not
		PARTICLE_LIGHTING_LIT,			///< lit whatever the shader
		PARTICLE_LIGHTING_UNLIT			///< never lit: fire, explosions and other things that give light
	};
	Int getLighting() const { return m_lighting; }

	/// Tiberium Project @feature the particles' alpha and colour keys timed exactly (TheSuperHackers'
	/// timing: the first key held until its frame has passed, each ramp ending on its key) even while
	/// the retail timing is kept for Zero Hour's own systems; the retail colour ramp runs a frame past
	/// the second key and keeps the offset, which C&C4's short ramps (yellow to grey in four frames)
	/// turned into a blue cast. Drawing only.
	Bool isExactKeyFrames() const { return m_exactKeyFrames; }

	/// Tiberium Project @feature the colours drawn twice as bright (the texture times twice the colour:
	/// C&C4 scales its particle colours past white, which brightens the dark frames of its fireball
	/// sheets; a colour stays within white otherwise). Drawing only.
	Bool isBrightColors() const { return m_brightColors; }

	/// Tiberium Project @feature C&C4's house-coloured particles (UseHouseColor, HouseColorSaturation): the colours times
	/// the colour of whoever made the system (its object's owner, or the firer of the effect it is part of). Drawing only.
	Bool isHouseColor() const { return m_houseColor; }
	Real getHouseColorSaturation() const { return m_houseColorSaturation; }

	/// Tiberium Project @feature each particle's colour keys times a brightness of its own (ColorBrightness = low high:
	/// C&C4's ColorScale, a random brightness a particle; Zero Hour's ColorScale is a colour added each frame). Drawing only.
	const GameClientRandomVariable &getColorBrightness() const { return m_colorBrightness; }

	/// Tiberium Project @feature geometry particles (C&C4 and Red Alert 3's perpendicular GPU particles:
	/// muzzle flashes, sparks, blade-like flames): each particle is two crossed quads, along its
	/// velocity (or turned in the world, or as they lie), its pivot at the bottom (the quads grow
	/// forward from it) or in the middle. The particle's size is the quads' width; their length runs
	/// its own course (GeometryLength, GeometryLengthRate, GeometryLengthDamping, per frame as the
	/// size's). The texture runs along the length, its right edge at the pivot. Drawing only.
	enum ParticleGeometry
	{
		PARTICLE_GEOMETRY_NONE = 0,		///< camera-facing or ground-aligned as usual
		PARTICLE_GEOMETRY_BOTTOM,		///< two crossed quads from the particle forward
		PARTICLE_GEOMETRY_CENTER		///< two crossed quads around the particle
	};
	enum ParticleGeometryRotation
	{
		PARTICLE_GEOMETRY_ROTATION_OFF = 0,	///< along the world's X
		PARTICLE_GEOMETRY_AROUND_VELOCITY,	///< along the velocity, turned about it by the particle's angle
		PARTICLE_GEOMETRY_IN_WORLD			///< turned about the world's Z by the particle's angle
	};
	Int getGeometry() const { return m_geometry; }
	Int getGeometryRotation() const { return m_geometryRotation; }
	/// the quads' length for a particle (its personality picks within the ranges) at an age in frames
	Real getGeometryLength(UnsignedInt personality, UnsignedInt ageFrames) const;

	/// Tiberium Project @feature particles that stay with their emitter (C&C4 and Kane's Wrath's ParticlesAttachToBone:
	/// a muzzle's glow, a jet's flame, a shell's trail): each particle keeps its place and its course in the system's own
	/// axes, carried as the system moves and turns (its drawable's bone), where Zero Hour leaves them where they were put.
	/// AttachParticles = Yes. Drawing only.
	Bool isAttachParticles() const { return m_attachParticles; }

	/// Tiberium Project @feature particle trails (C&C4 and Kane's Wrath's Trail draw: contrails, shell and missile
	/// trails, sparks): each particle is drawn as a ribbon through where it was over its last TrailLength frames, facing
	/// the camera, as wide as its size, fading out to its end, instead of a sprite. An attached particle's trail is its
	/// emitter's path. Drawing only.
	UnsignedInt getTrailLength() const { return m_trailLength; }
	enum { MAX_TRAIL_POINTS = 24 };	///< the points kept of a trail (a longer one keeps every few frames)

	/// Tiberium Project @feature C&C4's and Kane's Wrath's distortion particles (GPUParticleDistortion.fx: heat haze,
	/// shock waves, exhausts): drawn into C&C4's distortion pass instead of the scene, the texture a normal map whose
	/// bend, turned with the particle and times its colour (0.5 none, 1 the bend, 0 against it) and alpha, shifts
	/// what is behind it. Not drawn at all without the pass (heat effects off, no pixel shader 2.0), as at C&C4's
	/// lowest detail. Distortion = Yes. Drawing only.
	Bool isDistortion() const { return m_distortion; }
	/// Tiberium Project @feature soft particles: the particles fade where they meet the scene behind them (C&C4's
	/// EnableSoftParticles; it draws a few systems hard). SoftParticles = No. Drawing only.
	Bool isSoftParticles() const { return m_softParticles; }

	/// Tiberium Project @feature the emission volume moved off the system's origin (C&C4's volume
	/// Offset: smoke rising from a vehicle's back, sparks off to one side), in the system's own
	/// axes; outward velocities still point away from the volume's centre. Drawing only.
	const Coord3D& getVolumeOffset() const { return m_volumeOffset; }

	/// Tiberium Project @feature lightning (C&C4 and Kane's Wrath's Lightning volume: the threads of their
	/// lasers, railguns and particle beams, healing beams): each burst is a bolt from the system to its target
	/// (the other end of the effect that made it: a weapon's fire effect from the muzzle to the victim), its
	/// particles the points along it in order after one at the system (so a burst of one is a straight beam),
	/// pushed across it by up to three waves drawn for the bolt (LightningWave: amplitude, its change over the
	/// life, frequency (waves along the line), its change, phase and its change, each a min/max range); a STREAK
	/// system draws each bolt as a line (C&C4 puts three of a railgun's thread system about its core). Without a
	/// target it emits from its volume as usual. Drawing only.
	struct LightningWave
	{
		Real amplitude[2], amplitudeChange[2];
		Real frequency[2], frequencyChange[2];
		Real phase[2], phaseChange[2];
	};
	enum { MAX_LIGHTNING_WAVES = 3 };
	Bool isLightning() const { return m_lightning; }
	Int getLightningWaveCount() const { return m_lightningWaveCount; }
	const LightningWave& getLightningWave( Int i ) const { return m_lightningWaves[i]; }
	static void parseLightningWave( INI* ini, void *instance, void *store, const void* /*userData*/ );

	/// Tiberium Project @feature model particles (C&C4 and Kane's Wrath's RenderObject particles: shell casings,
	/// shock spheres, blast clouds, rays, Tiberium shards): each particle of a DRAWABLE system with a Model draws
	/// that W3D model where it is. Its size on each axis runs its own course (ModelSize, ModelSizeRate and
	/// ModelSizeDamping: x, y and z, each a min and max range, the rate added and damped each frame as a
	/// particle's size; ModelSizeUniform: one pick for the three axes, so the model keeps its shape). It is turned
	/// as ModelRotation says: about the world's axes by its angles (ModelAngleX and ModelAngleY with their rates,
	/// damped by the system's AngularDamping, then the particle's own AngleZ), along its velocity and about it by
	/// its X angle, or as its system is turned. Its alpha fades the model (an additive one dims) and, with
	/// ModelTint, its colour tints it. Drawing only.
	enum ModelRotation
	{
		MODEL_ROTATION_OFF = 0,				///< turned as its system is (the bone or effect it comes from: a muzzle flash)
		MODEL_ROTATION_IN_WORLD,			///< turned about the world's X, then Y, then Z by its angles
		MODEL_ROTATION_AROUND_VELOCITY		///< its X along the velocity, turned about it by its X angle
	};
	const AsciiString& getModelName() const { return m_modelName; }
	Int getModelRotation() const { return m_modelRotation; }
	Bool isModelTint() const { return m_modelTint; }
	/// a particle's model scale on each axis (its personality picks within the ranges) at an age in frames
	void getModelScale( UnsignedInt personality, Real ageFrames, Real scale[3] ) const;
	/// a particle's model angles about X and Y (radians) at an age in frames
	void getModelAngles( UnsignedInt personality, Real ageFrames, Real angles[2] ) const;
	static void parseModelRange3( INI* ini, void *instance, void *store, const void* /*userData*/ );

	/// Tiberium Project @feature ground collision (C&C4 and Kane's Wrath's particle Collision event: a shell casing
	/// kicking up dust where it lands, sparks spattering): a particle that comes down to the ground (to
	/// GroundCollisionHeight above it, a min max range) plays GroundCollisionFX there once, turned to the ground's
	/// slope with GroundCollisionOrientFX, and with GroundCollisionKill it ends there. Drawing only.
	Bool hasGroundCollision() const { return m_groundCollisionFXName.isNotEmpty() || m_groundCollisionKill; }
	const FXList *getGroundCollisionFX() const;
	Real getGroundCollisionHeight( UnsignedInt personality ) const;
	Bool isGroundCollisionKill() const { return m_groundCollisionKill; }
	Bool isGroundCollisionOrientFX() const { return m_groundCollisionOrientFX; }

protected:
	friend class ParticleSystemManager;					///< @todo remove this friendship
	friend class ParticleSystem;								///< @todo remove this friendship

	// These friendships are naughty but necessary for particle editing.
	friend class DebugWindowDialog;							///< @todo remove this friendship when no longer editing particles
	friend void _updateAsciiStringParmsToSystem(ParticleSystemTemplate *particleTemplate);
	friend void _updateAsciiStringParmsFromSystem(ParticleSystemTemplate *particleTemplate);
	friend void _writeSingleParticleSystem( File *out, ParticleSystemTemplate *templ );

	static const FieldParse m_fieldParseTable[];			///< the parse table for INI definition

protected:
	AsciiString								m_name;													///< the name of this template

	// This has to be mutable because of the delayed initialization thing in createSlaveSystem
	mutable const ParticleSystemTemplate *m_slaveTemplate;		///< if non-null, use this to create a slave system

	// Tiberium Project @feature sprite-sheet particles (TextureFrames etc.; on the template only, so
	// saved games are unchanged)
	UnsignedInt m_textureFrames;		///< frames in the texture; 0 or 1: the whole texture
	UnsignedInt m_textureGrid;			///< columns (and rows) of its grid: 2, 4, 8 or 16
	UnsignedInt m_textureFramesPerRow;	///< frames in a row of the animation (ROW, RANDOM_ROW), up to the grid's
	Int m_textureFrameMode;				///< TextureFrameMode
	UnsignedInt m_textureFrameRow;		///< the row ROW plays
	Real m_textureFrameSpeed;			///< frames per frame of the particle's age
	Int m_lighting;						///< ParticleLighting (Lighting; on the template only)
	Bool m_exactKeyFrames;				///< ExactKeyFrames (on the template only)
	Bool m_brightColors;				///< BrightColors (on the template only)
	Bool m_houseColor;					///< HouseColor (on the template only)
	Real m_houseColorSaturation;		///< HouseColorSaturation
	GameClientRandomVariable m_colorBrightness;	///< ColorBrightness (on the template only)
	Int m_geometry;						///< ParticleGeometry (GeometryType; on the template only)
	Int m_geometryRotation;				///< ParticleGeometryRotation (GeometryRotation)
	GameClientRandomVariable m_geometryLength;			///< GeometryLength: the quads' length at the start
	GameClientRandomVariable m_geometryLengthRate;		///< GeometryLengthRate: added to it each frame
	GameClientRandomVariable m_geometryLengthDamping;	///< GeometryLengthDamping: the rate's factor each frame
	Coord3D m_volumeOffset;				///< VolumeOffset (on the template only)
	Bool m_lightning;					///< Lightning (on the template only)
	Int m_lightningWaveCount;			///< LightningWave lines read
	LightningWave m_lightningWaves[MAX_LIGHTNING_WAVES];
	// Tiberium Project @feature model particles (on the template only)
	AsciiString m_modelName;			///< Model
	Real m_modelSize[3][2];				///< ModelSize: x, y and z, each a min and max
	Real m_modelSizeRate[3][2];			///< ModelSizeRate: added each frame
	Real m_modelSizeDamping[3][2];		///< ModelSizeDamping: the rate's factor each frame
	Bool m_modelSizeUniform;			///< ModelSizeUniform
	Int m_modelRotation;				///< ModelRotation
	GameClientRandomVariable m_modelAngleX;			///< ModelAngleX (radians)
	GameClientRandomVariable m_modelAngleY;			///< ModelAngleY
	GameClientRandomVariable m_modelAngularRateX;	///< ModelAngularRateX (radians a frame)
	GameClientRandomVariable m_modelAngularRateY;	///< ModelAngularRateY
	Bool m_modelTint;					///< ModelTint
	// Tiberium Project @feature ground collision (on the template only)
	AsciiString m_groundCollisionFXName;	///< GroundCollisionFX
	mutable const FXList *m_groundCollisionFX;	///< (looked up on first use)
	mutable Bool m_groundCollisionFXLookedUp;
	GameClientRandomVariable m_groundCollisionHeight;	///< GroundCollisionHeight
	Bool m_groundCollisionKill;			///< GroundCollisionKill
	Bool m_groundCollisionOrientFX;		///< GroundCollisionOrientFX
	// Tiberium Project @feature attached particles and particle trails (on the template only)
	Bool m_attachParticles;				///< AttachParticles
	UnsignedInt m_trailLength;			///< TrailLength (frames; 0: no trail)
	// Tiberium Project @feature distortion particles and hard-edged particles (on the template only)
	Bool m_distortion;					///< Distortion
	Bool m_softParticles;				///< SoftParticles (Yes by default)

	// template attribute data inherited from ParticleSystemInfo class
};

/**
 * A particle system, responsible for creating Particles.
 * If a particle system has finished, but still has particles "in the air", it must wait
 * before destroying itself in order to ensure everything can be cleaned up if the system
 * is reset.
 */
class ParticleSystem : public MemoryPoolObject,
											 public ParticleSystemInfo
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( ParticleSystem, "ParticleSystemPool" )

public:

	ParticleSystem( const ParticleSystemTemplate *sysTemplate,
									ParticleSystemID id,
									Bool createSlaves );			///< create a particle system from a template and assign it this ID

	ParticleSystemID getSystemID() const { return m_systemID; }	///< get unique system ID

	void setPosition( const Coord3D *pos );			///< set the position of the particle system
	void getPosition( Coord3D *pos );				///< get the position of the particle system
	void setLocalTransform( const Matrix3D *matrix );	///< set the system's local transform
	const Matrix3D *getTransform() const { return &m_transform; }	///< Tiberium Project: where the system is and how it is turned (its parent's and its own)
	void rotateLocalTransformX( Real x );				///< rotate local transform matrix
	void rotateLocalTransformY( Real y );				///< rotate local transform matrix
	void rotateLocalTransformZ( Real z );				///< rotate local transform matrix
	void setSkipParentXfrm(Bool enable) { m_skipParentXfrm = enable; } ///<disable transforming particle system with parent matrix.

	const Coord3D *getDriftVelocity() { return &m_driftVelocity; }	///< get the drift velocity of the system

	void attachToDrawable( const Drawable *draw );							///< attach this particle system to a Drawable
	void attachToObject( const Object *obj );									///< attach this particle system to an Object

	virtual Bool update( Int localPlayerIndex );								///< update this particle system, return false if dead
	void updateWindMotion();							///< update wind motion

	void draw( Real timeScale ); ///< render update

	void setControlParticle( Particle *p );			///< set control particle

	void start();													///< (re)start a stopped particle system
	void stop();													///< stop a particle system from emitting
	void destroy();												///< stop emitting, and wait for particles to die, then destroy self

	void setVelocityMultiplier( const Coord3D *value ) { m_velCoeff = *value; }	///< set the velocity multiplier coefficient
	const Coord3D *getVelocityMultiplier() { return &m_velCoeff; }					///< get the velocity multiplier coefficient

	void setBurstCountMultiplier( Real value ) { m_countCoeff = value; }
	Real getBurstCountMultiplier() { return m_countCoeff; }

	void setBurstDelayMultiplier( Real value ) { m_delayCoeff = value; }
	Real getBurstDelayMultiplier() { return m_delayCoeff; }

	void setSizeMultiplier( Real value ) { m_sizeCoeff = value; }
	Real getSizeMultiplier() { return m_sizeCoeff; }

	/// Force a burst of particles to be emitted immediately.
	void trigger () { m_burstDelayLeft = 0; m_delayLeft = 0;}

	void setInitialDelay( UnsignedInt delay ) { m_delayLeft = delay; }

	/// Tiberium Project @feature where a lightning system's bolt ends (see ParticleSystemTemplate::isLightning)
	void setLightningTarget( const Coord3D *pos );
	/// Tiberium Project @feature lightning: where a point of a bolt is at an age (0 to 1 of its life)
	void placeLightningPoint( Int bolt, Real t, Real age, Coord3D *pos ) const;
	/// Tiberium Project @feature a stream's line (a laser's StreamParticleSystem): emitted along the system's Y from
	/// startY to endY, arcing up its Z by arcHeight * sin(pi * u), u running from arcFrom to arcTo (the line's
	/// share of the whole stream), at its full length whatever the particle detail
	void setStreamLine( Real startY, Real endY, Real arcFrom, Real arcTo, Real arcHeight );

	const AsciiString& getParticleTypeName() const { return m_particleTypeName; }	///< return the name of the particles
	Bool isUsingParticles() const { return m_particleType == PARTICLE; }
	Bool isUsingDrawables() const { return m_particleType == DRAWABLE; }
	Bool isUsingStreak() const { return m_particleType == STREAK; }
	Bool isUsingSmudge() const { return m_particleType == SMUDGE; }
	Bool isUsingVolumeParticles() const { return m_particleType == VOLUME_PARTICLE; }
	UnsignedInt getVolumeParticleDepth() const { return m_volumeParticleDepth; }

	ParticleAlignmentType getParticleAlignment() const { return m_particleAlignment; }
	Bool isFieldParticle() const { return m_particleAlignment != PARTICLE_ALIGNMENT_BILLBOARD; }

	ParticleShaderType getShaderType() const { return m_shaderType; }

	void setSlave( ParticleSystem *slave );			///< set a slave system for us
	ParticleSystem *getSlave() { return m_slaveSystem; }
	/// Tiberium Project @feature its colours times its maker's house colour, if its template asks (once, slave included)
	void setHouseColor( Color houseColor );
	void setMaster( ParticleSystem *master );  ///< make this a slave with a master
	ParticleSystem *getMaster() { return m_masterSystem; }
	const Coord3D *getSlavePositionOffset() { return &m_slavePosOffset; }

	void setSystemLifetime( UnsignedInt frames ) { m_systemLifetimeLeft = frames; }; ///< not the particle life, the system!... Lorenzen
	void setLifetimeRange( Real min, Real max );
	Bool isSystemForever() const {return m_isForever;}

	UnsignedInt getStartFrame() { return m_startTimestamp; }	///< return frame when this system was created
	Bool isDestroyed() const { return m_isDestroyed; }

	void setSaveable( Bool b );
	Bool isSaveable() const { return m_isSaveable; }

	/// called when the particle this system is controlled by dies
	void detachControlParticle( Particle *p ) { m_controlParticle = nullptr; }

	/// called to merge two systems info. If slaveNeedsFullPromotion is true, then the slave needs to be aware of how many particles
	/// to generate as well.
	static ParticleInfo mergeRelatedParticleSystems( ParticleSystem *masterParticleSystem, ParticleSystem *slaveParticleSystem, Bool slaveNeedsFullPromotion);

	/// @todo Const this (MSB)
	const ParticleSystemTemplate *getTemplate() const { return m_template; }	///< get the template used to create this system

	// @todo Const this jkmcd
	Particle *getFirstParticle() { return m_systemParticlesHead; }

	void addParticle( Particle *particleToAdd );
	/// when a particle dies, it calls this method - ONLY FOR USE BY PARTICLE
	void removeParticle( Particle *p );
	UnsignedInt getParticleCount() const { return m_particleCount; }

	ObjectID getAttachedObject() { return m_attachedToObjectID; }
	DrawableID getAttachedDrawable() { return m_attachedToDrawableID; }

	// Access to dynamically changing part of a particle system.
	void setEmissionVolumeSphereRadius( Real newRadius ) { if (m_emissionVolumeType == SPHERE) m_emissionVolume.sphere.radius = newRadius; }
	void setEmissionVolumeCylinderRadius( Real newRadius ) { if (m_emissionVolumeType == CYLINDER) m_emissionVolume.cylinder.radius = newRadius; }
	EmissionVolumeType getEmisionVolumeType() const { return m_emissionVolumeType; }
	ParticlePriorityType getPriority() const { return m_priority; }

	// Access to wind motion
	Real getWindAngle() { return m_windAngle; }
	WindMotion getWindMotion() { return m_windMotion; }

protected:

	struct VisibilityState
	{
		VisibilityState() : isShrouded(false) {}
		Bool isShrouded;
	};

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

	virtual Particle *createParticle( const ParticleInfo *data,
																		ParticlePriorityType priority,
																		Bool forceCreate = FALSE );	///< factory method for particles

	void updateTransform();
	void carryParticles( const Matrix3D &before );	///< Tiberium Project: attached particles moved as the system moved since 'before'
	void applyParentTransform(const Matrix3D &parentXfrm);
	void applyLocalTransform();

	VisibilityState updateVisibility( Int localPlayerIndex );

	const ParticleInfo *generateParticleInfo( Int particleNum, Int particleCount );	///< generate a new, random set of ParticleInfo
	const Coord3D *computeParticlePosition();		///< compute a position based on emission properties
	const Coord3D *computeParticleVelocity( const Coord3D *pos );	///< compute a velocity vector based on emission properties
	const Coord3D *computePointOnUnitSphere();	///< compute a random point on a unit sphere
	void computeLightningPosition( Int particleNum, Int particleCount, ParticleInfo *info );	///< Tiberium Project: a point of a bolt

protected:
	Particle *				m_systemParticlesHead;
	Particle *				m_systemParticlesTail;

	UnsignedInt				m_particleCount;								///< current count of particles for this system
	ParticleSystemID	m_systemID;											///< unique id given to this system from the particle system manager

	DrawableID				m_attachedToDrawableID;					///< if non-zero, system is parented to this Drawable
	ObjectID					m_attachedToObjectID;						///< if non-zero, system is parented to this Object

	Matrix3D					m_localTransform;								///< local orientation & position of system
	Matrix3D					m_transform;										///< composite transform of parent Drawable and local

	UnsignedInt				m_burstDelayLeft;								///< when zero, emit a particle burst
	UnsignedInt				m_delayLeft;										///< decremented until zero

	UnsignedInt				m_startTimestamp;								///< timestamp when this particle system was (re)started
	UnsignedInt				m_systemLifetimeLeft;						///< lifetime remaining for entire particle system
	UnsignedInt				m_personalityStore;							///< increments each time it is assigned to each new particle
																										///< so that each particle gets an ever greater number

	Real							m_accumulatedSizeBonus;					///< For a system that wants to make particles start bigger and bigger.  StartSizeRate

	Coord3D						m_velCoeff;											///< scalar value multiplied by all velocity parameters
	Real							m_countCoeff;										///< scalar value multiplied by burst count
	Real							m_delayCoeff;										///< scalar value multiplied by burst delay
	Real							m_sizeCoeff;										///< scalar value multiplied by initial size

	Coord3D						m_pos;													///< this is the position to emit at.
	Coord3D						m_lastPos;											///< this is the previous position we emitted at.

	ParticleSystem *	m_slaveSystem;									///< if non-null, another system this one has control of
	ParticleSystemID	m_slaveSystemID;								///< id of slave system (if present)

	ParticleSystem *	m_masterSystem;									///< if non-null, the system that controls this one
	ParticleSystemID	m_masterSystemID;								///< master system id (if present);

	const ParticleSystemTemplate *	m_template;						///< the template this system was constructed from
	Bool														m_houseColored;				///< Tiberium Project: its colours have taken its house colour (not saved: the keys are)
	Particle *											m_controlParticle;		///< if non-null, this system is controlled by this particle

	Bool							m_isLocalIdentity;										///< if true, the matrix can be ignored
	Bool							m_isIdentity;													///< if true, the matrix can be ignored
	Bool							m_isForever;													///< System has infinite lifetime
	Bool							m_isStopped;													///< if stopped, do not emit particles
	Bool							m_isDestroyed;												///< are we destroyed and waiting for particles to die
	Bool							m_isFirstPos;													///< true if this system hasn't been drawn before.
	Bool							m_isSaveable;													///< true if this system should be saved/loaded
	Bool							m_skipParentXfrm;											///< true if this system is already in world space.

	// Tiberium Project @feature lightning (not saved: a bolt lives a moment)
	Bool							m_hasLightningTarget;									///< m_lightningTarget is set
	Coord3D						m_lightningTarget;										///< where the bolts end (world)
	struct LightningBolt
	{
		Coord3D start, end;
		Real amplitude[ParticleSystemTemplate::MAX_LIGHTNING_WAVES], amplitudeChange[ParticleSystemTemplate::MAX_LIGHTNING_WAVES];
		Real frequency[ParticleSystemTemplate::MAX_LIGHTNING_WAVES], frequencyChange[ParticleSystemTemplate::MAX_LIGHTNING_WAVES];
		Real phase[ParticleSystemTemplate::MAX_LIGHTNING_WAVES], phaseChange[ParticleSystemTemplate::MAX_LIGHTNING_WAVES];
	};
	std::vector<LightningBolt>	m_lightningBolts;								///< each bolt's line and waves, by the index its points hold

	// Tiberium Project @feature a stream's line (not saved: its laser sets it every frame)
	Bool							m_streamLine;													///< the line volume is a stream's (setStreamLine)
	Real							m_streamArcFrom;											///< the line's share of the stream: from
	Real							m_streamArcTo;												///< to
	Real							m_streamArcHeight;										///< the stream's arc at its middle

	// Tiberium Project @feature attached particles (not saved: the first update after a load carries nothing)
	Bool							m_carryReady;													///< m_transform is where the particles were carried to last


	// the actual particle system data is inherited from ParticleSystemInfo

};


//--------------------------------------------------------------------------------------------------------------
/**
 * The particle system manager, responsible for maintaining all ParticleSystems
 */
// TheSuperHackers @tweak The particle render update is now decoupled from the logic step.
// The lifetime management and the velocity and rate changes remain coupled to the logic step.
// The render updates integrate exactly one logic time step per logic frame, regardless of how many render updates
// fall into it, so the particles follow the same course as in the original update.
//
class ParticleSystemManager : public SubsystemInterface,
															public Snapshot
{

public:

	typedef std::list<ParticleSystem*> ParticleSystemList;
	typedef ParticleSystemList::iterator ParticleSystemListIt;
	typedef std::hash_map<ParticleSystemID, ParticleSystem *, rts::hash<ParticleSystemID>, rts::equal_to<ParticleSystemID>/**/> ParticleSystemIDMap;
	typedef std::hash_map<AsciiString, ParticleSystemTemplate *, rts::hash<AsciiString>, rts::equal_to<AsciiString>/**/> TemplateMap;

	ParticleSystemManager();
	virtual ~ParticleSystemManager() override;

	virtual void init() override;									///< initialize the manager
	virtual void reset() override;									///< reset the manager and all particle systems
	virtual void update() override;								///< logic update for all particle systems
	virtual void draw() override;									///< render update for all particle systems

	virtual Bool isDummy() const { return false; }

	virtual Int getOnScreenParticleCount() = 0;   ///< returns the number of particles on screen
  virtual void setOnScreenParticleCount(int count);

	ParticleSystemTemplate *findTemplate( const AsciiString &name ) const;
	ParticleSystemTemplate *findParentTemplate( const AsciiString &name, int parentNum ) const;
	ParticleSystemTemplate *newTemplate( const AsciiString &name );

	/// given a template, instantiate a particle system
#if RETAIL_COMPATIBLE_CRC
	virtual ParticleSystem *createParticleSystem( const ParticleSystemTemplate *sysTemplate, Bool createSlaves = TRUE );
#else
	ParticleSystem* createParticleSystem(const ParticleSystemTemplate* sysTemplate, Bool createSlaves = TRUE);
#endif

	/** given a template, instantiate a particle system.
		if attachTo is not null, attach the particle system to the given object.
		return the particle system's ID, NOT its pointer.
	*/
	ParticleSystemID createAttachedParticleSystemID( const ParticleSystemTemplate *sysTemplate,
																				Object* attachTo,
																				Bool createSlaves = TRUE );

	/// find a particle system given a unique system identifier
	ParticleSystem *findParticleSystem( ParticleSystemID id );

	/// destroy the particle system with the given id (if it still exists)
	void destroyParticleSystemByID(ParticleSystemID id);

	/// return iterators to the particle system template
	TemplateMap::iterator beginParticleSystemTemplate() { return m_templateMap.begin(); }
	TemplateMap::iterator endParticleSystemTemplate() { return m_templateMap.end(); }
	TemplateMap::const_iterator beginParticleSystemTemplate() const { return m_templateMap.begin(); }
	TemplateMap::const_iterator endParticleSystemTemplate() const { return m_templateMap.end(); }

	/// destroy attached systems to object
	void destroyAttachedSystems( Object *obj );

	void setLocalPlayerIndex(Int index)	{m_localPlayerIndex=index;}
	void addParticle( Particle *particleToAdd, ParticlePriorityType priority );
	void removeParticle( Particle *particleToRemove );
	Int removeOldestParticles( UnsignedInt count, ParticlePriorityType priorityCap );
	UnsignedInt getParticleCount() const { return m_particleCount; }

	UnsignedInt getFieldParticleCount()     const { return m_fieldParticleCount; }

	UnsignedInt getParticleSystemCount() const { return m_particleSystemCount; }

	// @todo const this jkmcd
	ParticleSystemList &getAllParticleSystems() { return m_allParticleSystemList; }
	UnsignedInt getUpdateCount() const { return m_updateCount; }	///< Tiberium Project: the updates so far

	virtual void doParticles(RenderInfoClass &rinfo) = 0;
	virtual void queueParticleRender() = 0;

	virtual void preloadAssets( TimeOfDay timeOfDay );

	// these are only for use by particle systems to link and unlink themselves
	void friend_addParticleSystem( ParticleSystem *particleSystemToAdd );
	void friend_removeParticleSystem( ParticleSystem *particleSystemToRemove );

protected:

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

	void completeLogicFrameDrawUpdate(); ///< render update for the rest of the current logic frame
	void drawSystems( Real timeScale ); ///< render update for all particle systems

	Particle *m_allParticlesHead[ NUM_PARTICLE_PRIORITIES ];
	Particle *m_allParticlesTail[ NUM_PARTICLE_PRIORITIES ];

	ParticleSystemID m_uniqueSystemID;					///< unique system ID to assign to each system created

	ParticleSystemList m_allParticleSystemList;

	UnsignedInt m_particleCount;
	UnsignedInt m_fieldParticleCount; ///< this does not need to be xfered, since it is evaluated every frame
	UnsignedInt m_particleSystemCount;
	Int m_onScreenParticleCount;                ///< number of particles displayed on screen per frame
	Int m_localPlayerIndex;	///<used to tell particle systems which particles can be skipped due to player shroud status
	Real m_drawnLogicFramePhase; ///< How far the render updates have integrated the current logic frame, ranging 0 to 1.
	UnsignedInt m_updateCount; ///< Tiberium Project: the updates so far (which particles are of the latest one)

private:
	TemplateMap m_templateMap;		///< a hash map of all particle system templates
	ParticleSystemIDMap m_systemMap; ///< a hash map of all particle systems
};

// TheSuperHackers @feature bobtista 31/01/2026
// ParticleSystemManager that does nothing. Used for Headless Mode.
// GeneralsX @bugfix fbraz 04/05/2026 Prevent headless replay from entering full particle update path.
// Does not load particle system templates and does not create particle systems.
class ParticleSystemManagerDummy : public ParticleSystemManager
{
public:
#if RETAIL_COMPATIBLE_CRC
	// The creation of particle systems needs to be handled explicitly,
	// because they're not destroyed in the update function anymore.
	virtual ParticleSystem* createParticleSystem(const ParticleSystemTemplate* sysTemplate, Bool createSlaves = TRUE) override { return nullptr; }

	// Must not overload init to keep loading the particle system templates,
	// which are unfortunately needed to preserve the correct logic crc.
#else
	virtual void init() override {}
	virtual void reset() override {}
#endif
	virtual void update() override {}
	virtual void draw() override {}

	virtual Bool isDummy() const override { return true; }

	virtual Bool isXferEnabled() const override { return FALSE; }

	virtual Int getOnScreenParticleCount() override { return 0; }
	virtual void doParticles(RenderInfoClass &rinfo) override {}
	virtual void queueParticleRender() override {}

protected:
	virtual void crc( Xfer *xfer ) override {}
	virtual void xfer( Xfer *xfer ) override {}
	virtual void loadPostProcess() override {}
};

/// The particle system manager singleton
extern ParticleSystemManager *TheParticleSystemManager;

class DebugDisplayInterface;
extern void ParticleSystemDebugDisplay( DebugDisplayInterface *dd, void *, FILE *fp = nullptr );
