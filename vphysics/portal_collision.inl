// Included by the isolated wrapper's physics_collide.cpp.

static_assert( sizeof( convertconvexparams_t ) == 16 &&
	offsetof( convertconvexparams_t, dragAreaEpsilon ) == 8 &&
	offsetof( convertconvexparams_t, pForcedOuterHull ) == 12, "Portal 2 Win32 convex parameters" );

IVPhysicsKeyParser *CreateVPhysicsKeyParser( const char *keyData, bool readContents );
IVPhysicsKeyParser *CreatePortalPackedParser( const char *bytes, size_t size );

IVPhysicsKeyParser *CPhysicsCollision::VPhysicsKeyParserCreate( vcollide_t *pVCollide )
{
	if ( !pVCollide || !pVCollide->pKeyValues )
		return nullptr;
	if ( pVCollide->isPacked )
		return CreatePortalPackedParser( pVCollide->pKeyValues, pVCollide->descSize );
	return CreateVPhysicsKeyParser( pVCollide->pKeyValues, true );
}

float CPhysicsCollision::CollideGetRadius( const CPhysCollide *pCollide )
{
	const IVP_Compact_Surface *surface = pCollide->GetCompactSurface();
	return surface ? ConvertDistanceToHL( surface->upper_limit_radius ) : pCollide->GetSphereRadius();
}

void *CPhysicsCollision::VCollideAllocUserData( vcollide_t *pVCollide, size_t size )
{
	VCollideFreeUserData( pVCollide );
	if ( size )
		pVCollide->pUserData = MemAlloc_Alloc( size );
	return pVCollide->pUserData;
}

void CPhysicsCollision::VCollideFreeUserData( vcollide_t *pVCollide )
{
	if ( pVCollide->pUserData )
		MemAlloc_Free( pVCollide->pUserData );
	pVCollide->pUserData = nullptr;
}

void CPhysicsCollision::VCollideCheck( vcollide_t *pVCollide, const char *name )
{
	for ( int i = 0; i < pVCollide->solidCount; ++i )
	{
		const CPhysCollide *collide = pVCollide->solids[i];
		const collidemap_t *map = collide ? collide->GetCollideMap() : nullptr;
		if ( !map )
		{
			Warning( "VPhysics collision solid has no vertex map in %s\n", name );
			continue;
		}
		for ( int leaf = 0; leaf < map->leafCount; ++leaf )
		{
			if ( !map->leafmap[leaf].HasSpans() )
			{
				Warning( "VPhysics collision solid has unmapped vertices in %s\n", name );
				break;
			}
		}
	}
}

bool CPhysicsCollision::TraceBoxAA( const Ray_t &ray, const CPhysCollide *pCollide, trace_t *trace )
{
	// The caller uses the return value to decide whether it can inspect the trace.
	TraceBox( ray, pCollide, vec3_origin, vec3_angle, trace );
	return true;
}
