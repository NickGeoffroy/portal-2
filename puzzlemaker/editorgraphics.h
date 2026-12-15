#pragma once
#include "itemVMFExport.h"
#include "tier0/fasttimer.h"
#include "materialsystem/materialsystemutil.h"

class CMeshBuilder;

// Shared by the viewport, the editor passes and the Win32 batch renderer.
struct GLGlobalState
{
	GLGlobalState();
	~GLGlobalState();

	CMatRenderContextPtr context;
	int colorClears = 0, depthClears = 0;
	int batchCount = 0, pickCount = 0;
	CFastTimer pickTimer;
	float pickMilliseconds = 0;
	unsigned *selectionBuffer = nullptr;
	int selectionSize = 0;
	bool selecting = false;
	int nameDepth = 0;
	MaterialMatrixMode_t matrixMode = MATERIAL_VIEW;
	int matrixDepth = 0;
	bool shadows = false, flashlight = false, glow = false;
	bool depthWrite = true, depthTest = true, textured = false;
	CMaterialReference overrideMaterial;
	int texture = 0;
	int width = 0, height = 0;
	QColor clearColor;
	bool fog = false;
	float fogStart = 0, fogEnd = 10000;
	unsigned char fogState[4]{};
	unsigned char fogColor[4]{};
	QVector3D shadowForward;
	IMesh *mesh = nullptr;
	CMeshBuilder *builder = nullptr;
	MaterialPrimitiveType_t primitive = MATERIAL_POINTS;
	int remaining = 0;
	QColor color;
	float u = 0, v = 0;
	unsigned char vertexTail[4]{};
};
static_assert( sizeof( GLGlobalState ) == 0x98 &&
	offsetof( GLGlobalState, pickTimer ) == 0x18 &&
	offsetof( GLGlobalState, selectionBuffer ) == 0x24 &&
	offsetof( GLGlobalState, matrixMode ) == 0x34 &&
	offsetof( GLGlobalState, shadows ) == 0x3c &&
	offsetof( GLGlobalState, overrideMaterial ) == 0x44 &&
	offsetof( GLGlobalState, width ) == 0x4c &&
	offsetof( GLGlobalState, fogColor ) == 0x68 &&
	offsetof( GLGlobalState, shadowForward ) == 0x6c &&
	offsetof( GLGlobalState, mesh ) == 0x78 && offsetof( GLGlobalState, remaining ) == 0x84 &&
	offsetof( GLGlobalState, color ) == 0x88, "Win32 graphics state" );
