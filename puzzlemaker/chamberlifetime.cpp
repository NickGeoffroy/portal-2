#include "exportplane.h"

CVoxelTestChamber::CVoxelTestChamber()
	: m_lastCompileTime( 0 ), m_extraVoxelData{}, m_ivChamberSize( 8, 6, 4 ), m_exportLimit{}
{
	ResetExportID();
}

void CVoxelTestChamber::BroadcastModifiedStatusChanged()
{
	// The Win32 editor updates the UI through MarkAllDirty. This virtual hook is empty.
}
