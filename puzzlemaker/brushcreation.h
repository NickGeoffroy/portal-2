#pragma once
#include "exportsolid.h"

const IntVector3D &GetForwardForEmbeddingHullPlane( const IntVector3D &normal );
void GenerateEmbeddingHullSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, const QString &material, const IntVector3D &voxel, CExportSolid &solid );
void GenerateEmbeddingHull( CEditorItemBase *item, ExportLimitData_t &limits, QString *output );
void GenerateFlipPanelBrush( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, const IntVector3D &voxel, CExportSolid &solid );
void GeneratePedestalSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, CExportSolid &solid );
void GenerateInvisibleTriggerSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, CExportSolid &solid );
void GenerateBarrierSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const QVector3D &size, const QString &material, CExportSolid &solid, PlaneTextureAlignment_t alignment );
void GenerateFizzlerSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, const QString &material, CExportSolid &solid );
void GenerateLaserFieldSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const IntVector3D &size, const QString &material, CExportSolid &solid, bool trigger );
void CreateGooSolid( const IntVector3D &a, const IntVector3D &b, bool surface, bool cheap,
	ExportLimitData_t &limits, QString *output );
void CreateGooTrigger( const IntVector3D &a, const IntVector3D &b, float inset,
	ExportLimitData_t &limits, QString *output );
