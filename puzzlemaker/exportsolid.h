#pragma once
#include "exportplane.h"

class CExportSolid
{
public:
	void GenerateRectangularSolid( const QVector3D &a, const QVector3D &b );
	void GenerateRectangularSolid( const QVector3D &origin, const QVector3D &normal,
		const QVector3D &up, const QVector3D &size, bool beveled );
	void Export( ExportLimitData_t &limits, QString *output );

	CExportPlane planes[6];
	QVector3D m_vecMins, m_vecMaxs;
	bool m_bBeveled;

private:
	void ComputePlanePoints( const QVector3D &up, const QVector3D &right, const QVector3D &origin,
		float halfWidth, float halfHeight, QVector3D *const points );
	void InitializePlanes( const QVector3D *const front, const QVector3D *const back );
};

static_assert( sizeof( CExportSolid ) == 868 && sizeof( ExportLimitData_t ) == 16, "Unexpected Win32 solid layout" );
