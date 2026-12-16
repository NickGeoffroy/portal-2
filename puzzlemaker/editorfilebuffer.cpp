#include "editorfiles.h"
#include "utils.h"
#include "filesystem.h"

QFile::QFile( const char *path ) : name( path ), isOpen( false ), mode( QIODevice::ReadOnly ) {}
QFile::~QFile() { close(); }

bool QFile::open( QIODevice::OpenModeFlag access )
{
	mode = access;
	if ( mode == QIODevice::ReadOnly )
		return isOpen = g_pFullFileSystem->ReadFile( name.Get(), nullptr, buffer );

	// The Win32 editor tests write access with a single zero byte. The
	// actual payload starts with an empty buffer and replaces it on close.
	buffer.PutChar( 0 );
	isOpen = g_pFullFileSystem->WriteFile( name.Get(), nullptr, buffer );
	buffer.Purge();
	return isOpen;
}

void QFile::close()
{
	if ( isOpen && mode == QIODevice::WriteOnly )
		g_pFullFileSystem->WriteFile( name.Get(), nullptr, buffer );
	buffer.Purge();
	isOpen = false;
}

QDataStream::QDataStream( QFile *source ) : file( source )
{
	if ( file->mode == QIODevice::ReadOnly ) file->buffer.SeekGet( CUtlBuffer::SEEK_HEAD, 0 );
	if ( file->mode == QIODevice::WriteOnly ) file->buffer.SeekPut( CUtlBuffer::SEEK_HEAD, 0 );
}

QDataStream::Status QDataStream::status()
{
	return file->buffer.IsValid() ? Ok : ReadPastEnd;
}
