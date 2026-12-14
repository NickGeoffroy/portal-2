#include "brushcreation.h"
#include "itemVMFExport.h"

Orientation_t NormalSurface( const IntVector3D &normal );
IntVector3D GetMins( const IntVector3D &, const IntVector3D & );
IntVector3D GetMaxs( const IntVector3D &, const IntVector3D & );

namespace
{
	const QString hullEdge( "ANIM_WP/FRAMEWORK/SQUAREBEAMS" );
	const QString hullBack( "ANIM_WP/FRAMEWORK/BACKPANELS_CHEAP" );
	const QString noDraw( "TOOLS/TOOLSNODRAW" );
	const QString pedestalEdge( "PLASTIC/PLASTICWALL004A" );
	const QString pedestalTop( "METAL/BLACK_FLOOR_METAL_001C" );
	const QString fizzlerEdge( "EFFECTS/FIZZLER_CENTER" );
	const QString triggerMaterial( "TOOLS/TOOLSTRIGGER" );

	void SetEdges( CExportSolid &solid, const QString &material, PlaneTextureAlignment_t alignment )
	{
		for ( int i = 2; i < 6; ++i ) solid.planes[i].SetMaterial( material, alignment );
	}

	void SetAllFaces( CExportSolid &solid, const QString &material )
	{
		for ( auto &face : solid.planes ) face.SetMaterial( material, ALIGN_TOP_LEFT );
	}

	unsigned FaceID( const IntVector3D &p, Orientation_t side )
	{
		return g_TestChamber.GetExportIDForVoxelSurface( p.x(), p.y(), p.z(), side );
	}

	bool ContainsItem( const IntVector3D &pos, CEditorItemBase *item )
	{
		const auto *entries = g_TestChamber.CollisionEntries( pos );
		if ( entries )
			for ( int i = 0; i < entries->Count(); ++i )
				if ( (*entries)[i].m_pItem == item ) return true;
		return false;
	}
}

const IntVector3D &GetForwardForEmbeddingHullPlane( const IntVector3D &normal )
{
	static const IntVector3D forward[] = {
		{0,1,0}, {0,0,-1}, {0,1,0}, {0,1,0}, {0,0,1}, {0,-1,0}
	};
	Orientation_t side = NormalSurface( normal );
	return forward[side >= 0 && side < ORIENTATION_COUNT ? side : ORIENTATION_Z_POS];
}

void GenerateEmbeddingHullSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, const QString &material, const IntVector3D &voxel, CExportSolid &solid )
{
	Orientation_t side = NormalSurface( normal );
	solid.planes[0].SetMaterial( material, ALIGN_TOP_LEFT );
	solid.planes[1].SetMaterial( hullBack, ALIGN_FIT );
	SetEdges( solid, hullEdge, ALIGN_BEVELED_EDGE );
	for ( int i = 0; i < 6; ++i ) solid.planes[i].m_nSmoothingGroup = i == 0 ? 0 : 2;
	solid.GenerateRectangularSolid( origin.ToQVector3D(), normal.ToQVector3D(), axis.ToQVector3D(), size.ToQVector3D(), true );
	// A partial panel shares the voxel with other faces and needs a separate ID.
	solid.planes[0].m_uiFaceID = size.x() == 128 && size.y() == 128 ?
		FaceID( voxel, side ) : g_TestChamber.AddAdditionalFace( voxel, side );
}

void GenerateEmbeddingHull( CEditorItemBase *item, ExportLimitData_t &limits, QString *output )
{
	static const IntVector3D normals[] = {
		{1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1}
	};
	const auto *voxels = item->GetTransformedCollisionVoxels();
	for ( int i = 0; i < voxels->Count(); ++i )
	{
		const auto &voxel = (*voxels)[i];
		if ( !voxel.m_bIsEmbedded ) continue;
		const auto &pos = voxel.m_ivPos;
		for ( int j = 0; j < ORIENTATION_COUNT; ++j )
		{
			const auto side = Orientation_t( j );
			const auto &normal = normals[j];
			const IntVector3D adjacent = pos + normal;
			if ( ContainsItem( adjacent, item ) ) continue;

			IntVector3D center = pos, offset = normal;
			center *= 128;
			offset *= 64;
			const IntVector3D origin = center + offset + IntVector3D( 64, 64, 64 );
			const bool goo = g_TestChamber.IsGoo( adjacent );
			const bool small = goo || g_TestChamber.HasSmallGridItem( pos, side );
			const bool portalable = !goo && g_TestChamber.IsPortalableSide( adjacent, side );
			const QString material = g_TestChamber.GetSurfaceMaterial( side, portalable, small ? GRID_SMALL : GRID_DEFAULT );
			CExportSolid solid;
			GenerateEmbeddingHullSolid( origin, normal, GetForwardForEmbeddingHullPlane( normal ),
				IntVector3D( 128, 128, 4 ), material, pos, solid );
			solid.Export( limits, output );
		}
	}
}

void GenerateFlipPanelBrush( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, const IntVector3D &voxel, CExportSolid &solid )
{
	Orientation_t side = NormalSurface( normal );
	for ( int i = 0; i < 2; ++i )
		solid.planes[i].SetMaterial( g_TestChamber.GetSurfaceMaterial( side, i == 0, GRID_DEFAULT ), ALIGN_FIT );
	SetEdges( solid, hullEdge, ALIGN_DOOR_EDGE );
	for ( int i = 0; i < 6; ++i ) solid.planes[i].m_nSmoothingGroup = i < 2 ? 0 : 2;
	solid.GenerateRectangularSolid( origin.ToQVector3D(), normal.ToQVector3D(), axis.ToQVector3D(), size.ToQVector3D(), false );
	solid.planes[0].m_uiFaceID = FaceID( voxel, side );
}

void GeneratePedestalSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, CExportSolid &solid )
{
	solid.planes[0].SetMaterial( pedestalTop, ALIGN_TOP_LEFT );
	solid.planes[1].SetMaterial( noDraw, ALIGN_TOP_LEFT );
	SetEdges( solid, pedestalEdge, ALIGN_PEDESTAL );
	for ( auto &face : solid.planes ) face.m_nSmoothingGroup = 2;
	Orientation_t side = NormalSurface( normal );
	bool wallX = side == ORIENTATION_X_POS || side == ORIENTATION_X_NEG;
	bool wallY = side == ORIENTATION_Y_POS || side == ORIENTATION_Y_NEG;
	for ( int i = 2; i < 6; ++i )
		if ( wallX || ( wallY && ( i < 4 ) == ( abs( axis.x() ) == 1 ) ) )
			solid.planes[i].m_Texture.rotate = 90;
	solid.GenerateRectangularSolid( origin.ToQVector3D(), normal.ToQVector3D(), axis.ToQVector3D(), size.ToQVector3D(), false );
}

void GenerateInvisibleTriggerSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, CExportSolid &solid )
{
	SetAllFaces( solid, triggerMaterial );
	QVector3D front = origin.ToQVector3D(), n = normal.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) front.v[i] += n.v[i] * ( size.z() * 0.5f );
	solid.GenerateRectangularSolid( front, n, axis.ToQVector3D(), size.ToQVector3D(), false );
}

void GenerateBarrierSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const QVector3D &size, const QString &material, CExportSolid &solid, PlaneTextureAlignment_t alignment )
{
	solid.planes[0].SetMaterial( material, alignment );
	solid.planes[1].SetMaterial( material, alignment );
	SetEdges( solid, noDraw, ALIGN_TOP_LEFT );
	solid.GenerateRectangularSolid( origin.ToQVector3D(), normal.ToQVector3D(), axis.ToQVector3D(), size, false );
}

void GenerateFizzlerSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, const QString &material, CExportSolid &solid )
{
	for ( auto &face : solid.planes ) face.m_Texture.width = face.m_Texture.height = 1024;
	for ( int i = 0; i < 6; ++i )
		solid.planes[i].SetMaterial( i < 2 ? material : i < 4 ? fizzlerEdge : noDraw,
			i < 2 ? ALIGN_FIZZLER : ALIGN_TOP_LEFT );
	solid.GenerateRectangularSolid( origin.ToQVector3D(), normal.ToQVector3D(), axis.ToQVector3D(), size.ToQVector3D(), false );
}

void GenerateLaserFieldSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, const QString &material, CExportSolid &solid, bool trigger )
{
	if ( !trigger )
	{
		GenerateBarrierSolid( origin, normal, axis, size.ToQVector3D(), material, solid, ALIGN_LASER_FIELD );
		return;
	}
	SetAllFaces( solid, material );
	solid.GenerateRectangularSolid( origin.ToQVector3D(), normal.ToQVector3D(), axis.ToQVector3D(), size.ToQVector3D(), false );
}

static void ExportGooBounds( const IntVector3D &a, const IntVector3D &b, int inset,
	CExportSolid &solid, ExportLimitData_t &limits, QString *output )
{
	IntVector3D low = GetMins( a, b ), high = GetMaxs( a, b );
	high += IntVector3D( 1, 1, 1 );
	low *= 128;
	high *= 128;
	high.setZ( high.z() - inset );
	solid.GenerateRectangularSolid( low.ToQVector3D(), high.ToQVector3D() );
	solid.Export( limits, output );
}

void CreateGooSolid( const IntVector3D &a, const IntVector3D &b, bool surface, bool cheap,
	ExportLimitData_t &limits, QString *output )
{
	CExportSolid solid;
	SetAllFaces( solid, surface ? noDraw : QString( "metal/black_wall_metal_002b" ) );
	if ( surface )
		solid.planes[0].SetMaterial( QString( cheap ? "nature/toxicslime_puzzlemaker_cheap" :
			"NATURE/TOXICSLIME_A2_BRIDGE_INTRO" ), ALIGN_GOO );
	ExportGooBounds( a, b, surface ? 32 : 0, solid, limits, output );
}

void CreateGooTrigger( const IntVector3D &a, const IntVector3D &b, float inset,
	ExportLimitData_t &limits, QString *output )
{
	CExportSolid solid;
	SetAllFaces( solid, triggerMaterial );
	ExportGooBounds( a, b, int( inset * 128 ), solid, limits, output );
}
