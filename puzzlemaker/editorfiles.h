#pragma once
#include "exportplane.h"
#include "tier1/utlbuffer.h"

// Win32 compatibility types shared with the chamber data model.
struct PuzzleFilesInfo_t;
QString PuzzleScreenshotPath( const PuzzleFilesInfo_t &info, bool usePuzzleName );

class QWidget;
class QFileInfo
{
public:
	explicit QFileInfo( const QString & );
	~QFileInfo();
	const QString &fileName() const;
	const QString &path() const;
	const QString &completeBaseName() const;
private:
	QString m_path, m_base, m_extension, m_fileName, m_fullPath;
};
static_assert( sizeof( QFileInfo ) == 80, "Win32 file information layout" );
class QIODevice
{
public:
	enum OpenModeFlag { ReadOnly = 1, WriteOnly = 2 };
};
class QFile
{
public:
	explicit QFile( const char * );
	~QFile();
	bool exists() const;
	bool open( QIODevice::OpenModeFlag );
	void close();
	bool remove();

	QString name;
	bool isOpen;
	CUtlBuffer buffer;
	QIODevice::OpenModeFlag mode;
};
static_assert( offsetof( QFile, buffer ) == 0x14 && offsetof( QFile, mode ) == 0x44,
	"Win32 file buffer layout" );
class QDir
{
public:
	explicit QDir( const char * );
	~QDir() = default;
	bool mkpath( const QString & );
	static QString currentPath();
	QString absolutePath();
private:
	QString name;
};
template <typename T> class QVector;
namespace Qt { enum CursorShape { ArrowCursor, CrossCursor, WaitCursor, DefaultCursor }; }
class QApplication
{
public:
	static void setOverrideCursor( Qt::CursorShape );
	static void restoreOverrideCursor();
private:
	static QVector<Qt::CursorShape> &Stack();
};
class QMessageBox
{
public:
	enum StandardButtons { NoButton, Ok = 0x400, SaveDiscardCancel = 0xc00800 };
	static void warning( QWidget *, const QString &, const QString &, StandardButtons, StandardButtons );
};
