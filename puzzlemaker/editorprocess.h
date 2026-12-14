#pragma once
#include "exportplane.h"
#include "tier1/utlvector.h"

class QWidget;
class IProcess;
class QStringList : public CUtlVector<QString> {};
static_assert( sizeof( QStringList ) == 20, "Win32 process argument list layout" );

class QProcess
{
public:
	enum ProcessState { NotRunning = 0, Running = 2 };
	explicit QProcess( QWidget * );
	~QProcess();
	QProcess( const QProcess & ) = delete;
	QProcess &operator=( const QProcess & ) = delete;
	void start( const QString &, const QStringList & );
	void setWorkingDirectory( const QString & );
	ProcessState state();
	int exitCode();
	void close();
	QString readAllStandardOutput();

	IProcess *m_process;
	QString m_arguments, m_directory, m_stdout, m_stderr;
	int m_exitCode;

private:
	void AddArgument( const CUtlString & );
	void DrainPipes();
};
static_assert( sizeof( QProcess ) == 72 && offsetof( QProcess, m_stdout ) == 0x24 &&
	offsetof( QProcess, m_stderr ) == 0x34 && offsetof( QProcess, m_exitCode ) == 0x44,
	"Win32 process layout" );
