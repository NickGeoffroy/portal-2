#pragma once
#include "intvector.h"
#include "carat.h"
#include "editoritemconnection.h"
#include "tier1/utlvector.h"
#include "tier1/utlstring.h"

class QString : public CUtlString
{
public:
	QString() {}
	explicit QString( const char *s ) : CUtlString( s ) {}
};

class QVector2D
{
public:
	QVector2D() : v{} {}
	QVector2D( const float ( &values )[2] ) : v{ values[0], values[1] } {}
	QVector2D( float x, float y ) : v{ x, y } {}
	QVector2D &operator=( const QVector2D &other )
	{
		v[0] = other.v[0];
		v[1] = other.v[1];
		return *this;
	}
	float x() const;
	float y() const;
	void setX( float );
	void setY( float );
	float length() const;
	float v[2];
};

enum Orientation_t
{
	INVALID_ORIENTATION = -1,
	ORIENTATION_X_POS, ORIENTATION_Y_POS, ORIENTATION_Z_POS,
	ORIENTATION_X_NEG, ORIENTATION_Y_NEG, ORIENTATION_Z_NEG, ORIENTATION_COUNT
};

enum PlaneTextureAlignment_t
{
	ALIGN_TOP_LEFT, ALIGN_FIT, ALIGN_BEVELED_EDGE, ALIGN_GLASS, ALIGN_GRATING,
	ALIGN_FIZZLER, ALIGN_PEDESTAL, ALIGN_LASER_FIELD, ALIGN_GOO, ALIGN_DOOR_EDGE
};

enum TextureJustification_t
{
	TEXTURE_JUSTIFY_NONE, TEXTURE_JUSTIFY_TOP, TEXTURE_JUSTIFY_BOTTOM, TEXTURE_JUSTIFY_LEFT,
	TEXTURE_JUSTIFY_CENTER, TEXTURE_JUSTIFY_RIGHT, TEXTURE_JUSTIFY_FIT, TEXTURE_JUSTIFY_MAX
};

struct ExportTexture
{
	QString strMaterial;
	float UAxis[4], VAxis[4];
	float rotate, scale[2], width, height;
};

class CExportPlane
{
public:
	CExportPlane();
	void Initialize( const QVector3D &, const QVector3D &, const QVector3D &, const QVector3D & );
	void GetFaceExtents( QVector3D *const points ) const;
	void RotateTextureAxes( float degrees );
	void JustifyTextureUsingExtents( TextureJustification_t mode, QVector3D *const points );
	Orientation_t GetOrientation() const;
	void SetMaterial( const QString &material, PlaneTextureAlignment_t alignment );
	QString Export();

	PlaneTextureAlignment_t m_eAlignmentType;
	QVector3D m_vecPlanePoints[4];
	ExportTexture m_Texture;
	QVector3D m_vecNormal;
	unsigned m_uiFaceID;
	int m_nSmoothingGroup;

private:
	void ComputeNormalFromPoints();
	void NormalizeTextureShifts();
	void GetTextureExtents( QVector3D *const points, QVector2D &mins, QVector2D &maxs ) const;
};

template <typename T> class QVector : public CUtlVector<T>
{
public:
	int size() const { return this->Count(); }
	T &at( int i ) { return this->Element( i ); }
	T &last() { return at( size() - 1 ); }
	void pop_back() { this->RemoveMultipleFromTail( 1 ); }
	void push_back( const T &value ) { this->AddToTail( value ); }
	void clear() { this->Purge(); }
	void append( const T &value ) { this->AddToTail( value ); }
};

class CEditorItemBase;
class QColor;
struct CollisionEntry_t;
class ExtraVoxelData_t
{
public:
	QVector<CollisionEntry_t> *entries;
};
struct AntLineNode_t;
enum VoxelGooState_t { GOO_NONE, GOO_FILLED, GOO_TOP };
enum MaterialGridType_t
{
	GRID_1X1, GRID_2X1, GRID_2X2, GRID_SMALL, GRID_CHECKERED, GRID_DEFAULT
};
struct VoxelSurface_t;
struct VoxelData_t
{
	bool m_bSolid;
	VoxelGooState_t m_gooState;
	bool portalable[3];
	bool dark[3];
	unsigned char material[3];
	unsigned char drawDecorators; // One bit per visible face.
	unsigned char vertexShading[6];
	VoxelSurface_t *surfaces[6];
};
static_assert( sizeof( VoxelData_t ) == 48, "Unexpected Win32 voxel layout" );
struct ExportLimitData_t
{
	int m_nEntityCount, m_nBrushCount, m_nBrushSideCount, m_nOverlayCount;
};

struct AdditionalFace_t
{
	unsigned id;
	IntVector3D position;
	Orientation_t side;
};
static_assert( sizeof( AdditionalFace_t ) == 20, "Win32 export face layout" );

class CVoxelTestChamber
{
public:
	CVoxelTestChamber(); // Implemented in the chamber data model.
	~CVoxelTestChamber();
	bool GetChamberDirty() const;
	bool GetPreviewDirty() const;
	void MarkPreviewDirty( bool );
	void MarkChamberDirty( bool );
	int GetLastCompileTimeMS();
	void SetLastCompileTime( float );
	bool GetHasPreviewed() const;
	void SetHasPreviewed( bool );
	bool ReadP2CFile( const QString & );
	bool WriteP2CFile( const QString & );
	void GetVMFExportString( QString * );
	bool ExportVMFFile( const QString & );
	void PieceAcrossFrom( const CEditorItemBase *, IntVector3D *, int, bool );
	void PieceAcrossFrom( const CEditorItemBase *, const IntVector3D &, const IntVector3D &, IntVector3D *, int, bool );
	float PortalabilityFactor( const IntVector3D &, const IntVector3D &, bool );
	float SelectionPortalabilityFactor( bool );
	void ShiftCarat( const IntVector3D & );
	void SetSelectionAllVolume();
	bool IsSelectionAllSolid();
	float SelectionSolidity();
	bool IsInSelection( const IntVector3D & );
	bool IsInSelectionBoundary( const IntVector3D &, Orientation_t );
	bool IsSelectingEverything();
	const IntVector3D &GetChamberSize();
	void GetVolumePlanes( const IntVector3D &, const IntVector3D &, const IntVector3D &,
		IntVector3D *, IntVector3D *, IntVector3D *, IntVector3D * );
	int GetExtrudeOffset( const IntVector3D &, const IntVector3D & );
	int GetCurrentMaxSizeOnAxis( const IntVector3D & );
	bool CanExpandWorld( const IntVector3D &, const IntVector3D & );
	bool CanExtrudeVoid( const IntVector3D &, const IntVector3D &, const IntVector3D & );
	bool CanMoveAnchoredItems( const IntVector3D &, const IntVector3D &, const IntVector3D &, const IntVector3D & );
	bool CanExtrudeVolume( const IntVector3D &, const IntVector3D &, const IntVector3D & );
	void MoveItems( const IntVector3D &, const IntVector3D &, const IntVector3D &, bool, IntVector3D * );
	bool CanExtrudeSolid();
	bool IsAtCurrentCarat( const IntVector3D & );
	void ExtrudeSolid( const IntVector3D &, const IntVector3D &, const IntVector3D & );
	void ExtrudeVoid( const IntVector3D &, const IntVector3D &, const IntVector3D &, bool );
	bool ExtrudeSolid();
	bool ExtrudeVoid();
	bool ExtrudeVolume( const IntVector3D & );
	void SetSelectionTo( const IntVector3D &, const IntVector3D &, bool, bool, bool );
	void ChangeChamberSize( const IntVector3D & );
	bool ExpandWorldSize( const IntVector3D &, const IntVector3D & );
	void ExtrudeVolume( const IntVector3D &, const IntVector3D &, const IntVector3D &, bool );
	void FixUpWorldSize();
	CEditorItemBase *AddPieceAtCarat( const QString & );
	void InsertPieceType( int );
	bool RemovePiece( const IntVector3D & );
	void SetPieceConfigValue( CEditorItemBase *, int );
	bool MovePiece( CEditorItemBase *, const IntVector3D &, const QVector3D &, const IntVector3D & );
	void AddConnection( CEditorItemBase *, CEditorItemBase *, ConnectionType_t );
	void OnDoubleClicked();
	void DeleteSelection( bool );
	void SetPortalableAction( const IntVector3D &, Orientation_t, bool );
	void PreservePortalability( const IntVector3D &, const IntVector3D &, Orientation_t );
	void SetSelectionSurfacePortalable( bool );
	void SetSelectionVolumePortalable( bool );
	void SetSelectionSurfacePortalableInvert();
	void SetSelectionVolumePortalableInvert();
	int SelectionItemCount();
	bool IsBoxInBound( const IntVector3D &, const IntVector3D & );
	bool IsSideAllSolid( Orientation_t );
	bool IsValidSolid( const IntVector3D & );
	bool ShouldCopyVoxel( const IntVector3D & );
	bool ShouldExportVoxel( int, int, int );
	void SetVoxelTo( const IntVector3D &, bool, bool );
	void CopyVoxel( const IntVector3D &, const IntVector3D & );
	void CopyVolume( const IntVector3D &, const IntVector3D &, const IntVector3D & );
	bool IsSolid( const IntVector3D & );
	bool ItemEmbedsAtVoxel( const IntVector3D &, const CEditorItemBase * ) const;
	bool IsGoo( const IntVector3D & );
	void ClearAllGoo();
	void FloodFillSurfaceSelection();
	void FloodFillGoo( const IntVector3D & );
	const ExtraVoxelData_t &GetVoxelExtraData( int, int, int ) const;
	const ExtraVoxelData_t &GetVoxelExtraData( const IntVector3D & ) const;
	void AddCollisionEntry( const IntVector3D &, const CollisionEntry_t & );
	void AntLineNeedsUpdate();
	void ClearAllCollisioEntries();
	void MarkAllDirty();
	bool IsPositionInBound( const IntVector3D & );
	void SetSolid( const IntVector3D &, bool );
	void SetPortalable( const IntVector3D &, Orientation_t, bool );
	void InitializeAxes();
	void InitializeRandom();
	void InitializeBox();
	QString voxelMap();
	void InitializeEmpty();
	void InitializeDefaultChamber();
	void NewChamber();
	void SetChamberSize( const IntVector3D & );
	bool IsAntLineMapReady() const;
	void FrameUpdate();
	bool CanUpdateAntLine();
	void ResetAntLineTempData();
	AntLineNode_t *GetAntLineNode( const IntVector3D &, Orientation_t, const QVector3D & );
	bool IsValidAntLineNode( AntLineNode_t * );
	bool IsValidAntLinePosition( const IntVector3D &, Orientation_t, const QVector3D & );
	void MoveCarat( const IntVector3D &, Orientation_t, const IntVector3D &, Orientation_t );
	unsigned GetNextExportID();
	unsigned GetExportIDForVoxelSurface( int x, int y, int z, Orientation_t side );
	unsigned AddAdditionalFace( const IntVector3D &, Orientation_t );
	VoxelData_t &GetVoxel( int, int, int );
	VoxelData_t &GetVoxel( const IntVector3D & );
	VoxelSurface_t *GetSurface( const IntVector3D &, Orientation_t );
	bool HasSurface( const IntVector3D &, Orientation_t );
	bool HasSmallGridItem( const IntVector3D &, Orientation_t );
	void GetMaterial( const IntVector3D &, Orientation_t, unsigned &, bool & );
	void UpdateVoxelCachedData();
	void RenderGooSurfaces();
	void RenderAntLineMap();
	void GetCachedVertexShading( const IntVector3D &, Orientation_t, int &, int &, int &, int & );
	bool IsPortalableSide( const IntVector3D &voxel, Orientation_t side );
	QString GetSurfaceMaterial( Orientation_t, bool, MaterialGridType_t );
	void GetAllFaceIDsForSurface( const IntVector3D &voxel, Orientation_t side, QVector<unsigned> &ids );
	// The Win32 editor stores one pointer per grid cell, including the
	// border for negative coordinates. The chamber owns the lists.
	enum { GridSize = 95, GridOrigin = 35, ChamberSize = 26 };
	unsigned char chamberState[8];
	CCarat m_carat;
	float m_lastCompileTime;
	QVector<CEditorItemBase *> chamberItems;
	unsigned nextExportID;
	VoxelData_t voxels[ChamberSize][ChamberSize][ChamberSize];
	bool IsFullySubmerged( const IntVector3D &pos ) const
	{
		return unsigned( pos.x() ) < ChamberSize && unsigned( pos.y() ) < ChamberSize &&
			unsigned( pos.z() ) < ChamberSize && voxels[pos.x()][pos.y()][pos.z()].m_gooState == GOO_FILLED;
	}
	ExtraVoxelData_t m_extraVoxelData[GridSize][GridSize][GridSize];
	const QVector<CollisionEntry_t> *CollisionEntries( const IntVector3D &pos ) const
	{
		int x = pos.x() + GridOrigin, y = pos.y() + GridOrigin, z = pos.z() + GridOrigin;
		if ( x < 0 || y < 0 || z < 0 || x >= GridSize || y >= GridSize || z >= GridSize ) return nullptr;
		return m_extraVoxelData[x][y][z].entries;
	}
	CUtlVector<IntVector3D> markedVoxels;
	CUtlVector<AdditionalFace_t> additionalFaces;
	IntVector3D m_ivChamberSize;
	bool m_chamberDirty, m_previewDirty, m_hasPreviewed;
	unsigned char preview[5];
	bool m_bAntLineNeedsUpdate;
	bool m_bDoneGeneratingAntLineMap, m_bDoneNeighboringSurfaces;
	unsigned char antLinePadding;
	int m_surfaceX, m_surfaceY, m_surfaceZ;
	int m_nMaxCost;
	unsigned char exportState[4];
	double m_antLineTime;
	int m_surfaceCount, m_antLineFrames;
	ExportLimitData_t m_exportLimit;

private:
	friend struct ChamberProbe;
	void EditSelectedFaces( bool volume, bool invert, bool value );
	static IntVector3D SurfaceNormal( Orientation_t side )
	{
		const int sign = side < ORIENTATION_X_NEG ? 1 : -1;
		return IntVector3D( side % 3 == 0 ? sign : 0, side % 3 == 1 ? sign : 0, side % 3 == 2 ? sign : 0 );
	}
	bool ValidFloodPos( const IntVector3D &, const IntVector3D & );
	static void AdjacentPlane( const IntVector3D &, const IntVector3D &, const IntVector3D &,
		IntVector3D &, IntVector3D & );
	void FinishExtrusion();
	void UpdateAntLineSurfaceTopology();
	void RunSurfacePass( void ( CVoxelTestChamber::* )( const IntVector3D & ), bool & );
	void GenerateCellSurfaces( const IntVector3D & );
	void GenerateSurfaces();
	void LinkCellSurfaces( const IntVector3D & );
	void NeighboringSurfaces();
	QString VMFFace( int, int, int, Orientation_t, bool, bool );
	void VMFSolid( int, int, int, ExportLimitData_t &, QString * );
	void VMFLight( int, int, int, const QColor &, int, ExportLimitData_t &, QString * );
	void AutoLightAmbient( QString * );
	const QString &VMFHeader();
	const QString &VMFFooter();
	void VMFWorld( QString * );
	void UpdateCachedExportLimit();
	void ResetDirty();
	void ResetExportID();
};
static_assert( sizeof( CVoxelTestChamber ) == 0x4134d0, "Unexpected Win32 chamber layout" );
extern CVoxelTestChamber g_TestChamber;

static_assert( sizeof( ExportTexture ) == 68 && sizeof( CExportPlane ) == 140, "Unexpected Win32 face layout" );
