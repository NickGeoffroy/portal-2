#pragma once
#include "editoritemconnectionantline.h"
#include "utils.h"

// Each face is sampled at the centers of an 8 by 8 grid. Opposite
// faces use the same increasing world axes for their node indices.
struct AntLineGrid
{
	enum { Size = 8 };
	explicit AntLineGrid( Orientation_t side )
	{
		GetXYonPlane( side, u, v );
		u = GetPositiveNormal( u );
		v = GetPositiveNormal( v );
	}
	IntVector3D u, v;
};

struct VoxelSurface_t : AntLineSurface_t
{
	void Initialize( Orientation_t, VoxelData_t * );
	bool HasAntLineNodes() const;
	void ResetAntLineTempData();
	QVector<QVector<AntLineNode_t>> nodes;
	VoxelSurface_t *neighbors[4];
	VoxelData_t *voxel;
};

static_assert( sizeof( VoxelSurface_t ) == 44 && offsetof( VoxelSurface_t, nodes ) == 4 &&
	offsetof( VoxelSurface_t, neighbors ) == 24 && offsetof( VoxelSurface_t, voxel ) == 40,
	"Win32 chamber surface layout" );
