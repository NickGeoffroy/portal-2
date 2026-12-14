#pragma once
#include "itemVMFExport.h"

inline IntVector3D Scale( IntVector3D v, int factor )
{
	v *= factor;
	return v;
}

inline QVector3D Shift( QVector3D pos, const IntVector3D &dir, float amount )
{
	auto d = dir.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) pos.v[i] += amount * d.v[i];
	return pos;
}

inline QVector3D OffsetPosition( QVector3D p, const QVector3D &offset )
{
	for ( int i = 0; i < 3; ++i ) p.v[i] += offset.v[i];
	return p;
}

inline const char *BarrierBrushProperties()
{
	return "\t\"disablereceiveshadows\" \"0\"\n\t\"disableshadows\" \"0\"\n"
			"\t\"InputFilter\" \"0\"\n\t\"invert_exclusion\" \"0\"\n\t\"renderamt\" \"255\"\n"
			"\t\"rendercolor\" \"255 255 255\"\n\t\"renderfx\" \"14\"\n\t\"rendermode\" \"0\"\n"
			"\t\"solidbsp\" \"0\"\n\t\"Solidity\" \"1\"\n\t\"spawnflags\" \"2\"\n"
			"\t\"StartDisabled\" \"0\"\n\t\"vrad_brush_cast_shadows\" \"0\"\n";
}
