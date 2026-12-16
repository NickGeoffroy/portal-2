#include "itemVMFExport.h"

CQP2EditorMainWindow *GetMainWindow();

static_assert( offsetof( CVoxelTestChamber, m_lastCompileTime ) == 0x44 &&
	offsetof( CVoxelTestChamber, nextExportID ) == 0x5c &&
	offsetof( CVoxelTestChamber, m_chamberDirty ) == 0x413490 &&
	offsetof( CVoxelTestChamber, m_previewDirty ) == 0x413491 &&
	offsetof( CVoxelTestChamber, m_hasPreviewed ) == 0x413492, "Win32 chamber state layout" );

void CVoxelTestChamber::MarkAllDirty()
{
	m_chamberDirty = m_previewDirty = true;
	GetMainWindow()->ChamberModified();
}

void CVoxelTestChamber::ResetDirty()
{
	m_chamberDirty = m_previewDirty = m_hasPreviewed = false;
	if ( GetMainWindow() && GetViewport() )
		GetViewport()->MarkVoxelDataDirty();
}

void CVoxelTestChamber::MarkChamberDirty( bool dirty ) { m_chamberDirty = dirty; }
void CVoxelTestChamber::MarkPreviewDirty( bool dirty ) { m_previewDirty = dirty; }
void CVoxelTestChamber::SetHasPreviewed( bool value ) { m_hasPreviewed = value; }
bool CVoxelTestChamber::GetChamberDirty() const { return m_chamberDirty; }
bool CVoxelTestChamber::GetPreviewDirty() const { return m_previewDirty; }
bool CVoxelTestChamber::GetHasPreviewed() const { return m_hasPreviewed; }

int CVoxelTestChamber::GetLastCompileTimeMS() { return static_cast<int>( m_lastCompileTime * 1000.0f ); }
void CVoxelTestChamber::SetLastCompileTime( float seconds ) { m_lastCompileTime = seconds; }

static const unsigned ExportStride = CVoxelTestChamber::ChamberSize + 1;

void CVoxelTestChamber::ResetExportID()
{
	// Reserve the grid's face IDs before allocating IDs for additional geometry.
	nextExportID = 4 + 3 * ExportStride * ExportStride * ExportStride;
}

unsigned CVoxelTestChamber::GetNextExportID() { return ++nextExportID; }

unsigned CVoxelTestChamber::GetExportIDForVoxelSurface( int x, int y, int z, Orientation_t side )
{
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return 0;
	// Both sides of a shared face export under its negative-facing ID.
	if ( side == ORIENTATION_X_POS ) ++x;
	if ( side == ORIENTATION_Y_POS ) ++y;
	if ( side == ORIENTATION_Z_POS ) ++z;
	return 4 + side % 3 + 3 * ( ( x * ExportStride + y ) * ExportStride + z );
}
