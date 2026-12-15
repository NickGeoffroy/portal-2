#include "itemVMFExport.h"

Camera_t::Camera_t( int initialWidth, int initialHeight )
	: distance( 1 ), pitch( 0 ), yaw( 0 ), fovX( 20 ), fovY( 20 ), nearPlane( 1 ), farPlane( 150 ),
	  width( initialWidth ), height( initialHeight ), cameraX( 0 ), cameraY( 0 ), cameraVertical( 0 ), pixelScale( 0 ), clipPlanes{}
{
	// The Win32 camera starts with a blank transform until the first Update.
	memset( viewMatrix.Base(), 0, sizeof( viewMatrix ) );
}
