#pragma once
#include "editorfiles.h"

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
