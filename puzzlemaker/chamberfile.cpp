#include "editorfiles.h"
#include "tier0/dbg.h"

bool CVoxelTestChamber::ExportVMFFile( const QString &path )
{
	Msg( "[PORTAL2 PUZZLEMAKER]  CVoxelTestChamber::Export VMF %s ...\n", path.Get() );
	QFile file( path.Get() );
	if ( !file.open( QIODevice::WriteOnly ) || !file.buffer.IsValid() )
	{
		Msg( "[PORTAL2 PUZZLEMAKER]  Can't write file %s\n", path.Get() );
		return false;
	}

	QString text;
	GetVMFExportString( &text );
	file.buffer.Put( text.Get(), text.Length() );
	file.close();
	Msg( "[PORTAL2 PUZZLEMAKER]  CVoxelTestChamber::Export VMF success, chamber size: (%d,%d,%d)\n",
		m_ivChamberSize.x(), m_ivChamberSize.y(), m_ivChamberSize.z() );
	return true;
}
