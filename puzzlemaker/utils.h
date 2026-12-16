#pragma once
#include "itempanels.h"
#include "itemcube.h"
#include "itempaintdropper.h"
#include "editoruipanel.h"
#include "tier1/utlbuffer.h"
#include <math.h>

enum BarrierHazardType_t { HAZARD_FIZZLER, HAZARD_LASER_FIELD };
enum ButtonType_t { BUTTON_WEIGHTED, BUTTON_CUBE, BUTTON_SPHERE };
enum PaintType_t { PAINT_BOUNCE, PAINT_SPEED, PAINT_CONVERSION, PAINT_WATER };

AngledPanelType_t GetAngledPanelTypeFromString( const QString & );
QString GetAngledPanelTypeString( AngledPanelType_t );
CubeType_t GetCubeTypeFromString( const QString & );
QString GetCubeTypeString( CubeType_t );
QString GetCubeItemTypeFromCubeType( const QString & );
BarrierHazardType_t GetHazardTypeFromString( const QString & );
QString GetHazardTypeString( BarrierHazardType_t );
ButtonType_t GetButtonTypeFromString( QString );
QString GetButtonTypeString( ButtonType_t );
QString GetButtonItemTypeFromButtonType( ButtonType_t );
PaintFlowType_t GetPaintFlowTypeFromString( const QString & );
QString GetPaintFlowTypeString( PaintFlowType_t );
PaintType_t GetPaintTypeFromString( const QString & );
QString GetPaintTypeString( PaintType_t );
HandleType_t GetHandleTypeFromString( const QString & );
QString GetHandleStringFromType( HandleType_t );
MaterialGridType_t GetGridTypeFromString( const QString & );
QString GetGridTypeString( MaterialGridType_t );
DesiredOrientation_t GetDesiredFacingFromString( QString );
QString GetDesiredFacingStringFromType( DesiredOrientation_t );
Orientation_t GetOrientationFromString( const QString & );
QString GetOrientationString( Orientation_t );
int GetVoxelCollisionFlagFromString( const QString & );
int GetInvalidSurfacesFromString( const QString & );
QString GetInvalidSurfacesString( int );

QString QVector3DToString( const QVector3D & );
QString IntVector3DToString( const IntVector3D & );
QVector3D QStringToQVector3D( const QString & );
IntVector3D QStringToIntVector3D( const QString & );
const QString &GetSpecialHammerCharacter();
QString CreateConnectionString( const QString &, const QString &, const QString & );
void PrintTab( int, const QString & );

// Win32 editor output streams point to a file with a name, open flag and buffer.
class QFile;
class QDataStream
{
public:
	enum Status { Ok, ReadPastEnd };
	explicit QDataStream( QFile * );
	Status status();
	QFile *file;
};
static_assert( sizeof( QDataStream ) == 4, "Win32 editor stream layout" );
void WriteRawStringToDataStream( QDataStream &, const QString & );

bool AnyButtonDown( const UI_MouseState_t & );
bool IsPointInQuad( int, int, int, int, int, int );
float GetPulsingAlpha();
float CalcFovXFromFovY( float, float );
float AngleBetween( const QVector3D &, const QVector3D & );
inline bool NearEnough( float a, float b, float tolerance ) { return fabsf( a-b ) <= tolerance; }
void QVectorAngles( const QVector3D &, const QVector3D &, QVector3D & );
void VectorAngles( const IntVector3D &, const IntVector3D &, IntVector3D & );
void AngleVectors( const IntVector3D &, IntVector3D *, IntVector3D *, IntVector3D * );
void VectorMatrix( const IntVector3D &, const IntVector3D &, QMatrix4x4 & );
QVector3D GetMins( const QVector3D &, const QVector3D & );
QVector3D GetMaxs( const QVector3D &, const QVector3D & );
IntVector3D GetMins( const IntVector3D &, const IntVector3D & );
IntVector3D GetMaxs( const IntVector3D &, const IntVector3D & );
void ClampIntVector3D( const IntVector3D &, IntVector3D &, const IntVector3D & );
bool IsPointWithinBounds( const IntVector3D &, const IntVector3D &, const IntVector3D & );
bool IsPositiveNormal( const IntVector3D & );
bool IsPositiveNormal( const QVector3D & );
IntVector3D GetPositiveNormal( const IntVector3D & );
Orientation_t GetOppositeSide( Orientation_t );
void GetXYonPlane( Orientation_t, IntVector3D &, IntVector3D & );
QVector3D AddCenterVoxelOffset( const QVector3D & );
QVector3D GetVoxelCenter( const IntVector3D & );
QVector3D GetCenterOnPlane( const IntVector3D &, Orientation_t );
IntVector3D SurfacePosToVoxelPos( const QVector3D &, Orientation_t );
void UTIL_GetSolidVoxelsBehindSurfaceBounds( const QVector3D &, const QVector3D &, Orientation_t, QVector<IntVector3D> & );
bool IsSurfaceOppositeToItem( const IntVector3D &, const IntVector3D &, CEditorItemBase * );
bool GetPosInAdjacentLine( const IntVector3D &, const IntVector3D &, const IntVector3D &, IntVector3D & );
void UTIL_GetSenderReceiver( CEditorItemBase *, CEditorItemBase *, CEditorItemBase **, CEditorItemBase ** );
bool UTIL_CanConnectItems( CEditorItemBase *, CEditorItemBase *, bool );
CEditorItemConnection *GetConnectionTypeItems( const CEditorItemBase *, CEditorItemBase **, CEditorItemBase **, ConnectionType_t );
