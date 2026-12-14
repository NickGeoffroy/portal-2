#pragma once
#include "editorfiles.h"

class QColor;
class QEvent;

class QPixmap
{
public:
	explicit QPixmap( const QString &path );
	~QPixmap();
	QString m_path;
};

class QCursor
{
public:
	explicit QCursor( Qt::CursorShape );
	QCursor( const QPixmap &, int hotX, int hotY );
	unsigned shape() const;

private:
	unsigned m_shape;
};

class QWidget
{
public:
	QWidget();
	void setFocus();
	void enterEvent( QEvent * );
	void leaveEvent( QEvent * );
	void setMouseTracking( bool );
	void setAcceptDrops( bool );
	void setCursor( const QCursor & );
	void resize( int width, int height );
	int width() const;
	int height() const;

private:
	int m_width, m_height;
};

struct QGLFormat
{
	explicit QGLFormat( int );
	void setSamples( int );
	void setSwapInterval( int );
};

class QGLWidget : public QWidget
{
public:
	explicit QGLWidget( QWidget * );
	void updateGL();
	void makeCurrent();
	void resizeGL( int, int );
	void qglColor( const QColor & );
	void setFormat( const QGLFormat & );
};

class QTimer
{
public:
	explicit QTimer( void * );
	void setInterval( float );
	float m_interval;
};

class QElapsedTimer
{
public:
	QElapsedTimer();
	void start();
	int64 elapsed();

private:
	double m_start;
};

static_assert( sizeof( QCursor ) == 4 && sizeof( QPixmap ) == 16 &&
	sizeof( QWidget ) == 8 && sizeof( QGLWidget ) == 8, "Win32 widget layout" );
static_assert( sizeof( QTimer ) == 4 && sizeof( QElapsedTimer ) == 8, "Win32 timer layout" );
