#pragma once
#include "exportplane.h"
#include "tier1/utlvector.h"

class QWidget;
class QStringList : public CUtlVector<QString> {};
static_assert( sizeof( QStringList ) == 20, "Win32 process argument list layout" );

// The editor service also uses the Win32 pipe and close helpers.
class QProcess
{
public:
	explicit QProcess( QWidget * );
	~QProcess();
	void start( const QString &, const QStringList & );
	void setWorkingDirectory( const QString & );
	void close();
	QString readAllStandardOutput();

	void *m_process;
	QString m_arguments, m_directory, m_stdout, m_stderr;
	int m_exitCode;

private:
	void AddArgument( const CUtlString & );
	void DrainPipes();
};
static_assert( sizeof( QProcess ) == 72 && offsetof( QProcess, m_stdout ) == 0x24,
	"Win32 process layout" );
