# Sourced by build_legacy_wrapper.ps1 for the isolated PortalDynamics build.
$dynamicsEnvironment = @(
    'void SetAlternateGravity( const Vector &gravity )',
    'void GetAlternateGravity( Vector *gravity ) const',
    'float GetDeltaFrameTime( int maxTicks ) const',
    'void ForceObjectsToSleep( IPhysicsObject **objects, int count )'
)
$dynamicsObject = @(
    'void SetUseAlternateGravity( bool enabled )',
    'void SetCollisionHints( uint32 hints )',
    'uint32 GetCollisionHints() const',
    'IPredictedPhysicsObject *GetPredictedInterface() const',
    'void SyncWith( IPhysicsObject *other )'
)
$environmentInterface = ($dynamicsEnvironment | ForEach-Object { "`tvirtual $_ = 0;" }) -join "`r`n"
$objectInterface = ($dynamicsObject | ForEach-Object { "`tvirtual $_ = 0;" }) -join "`r`n"
$debugContacts = 'DebugCheckContacts(void)'
$objectOutput = 'OutputDebugInfo() const'
$getRadius = 'GetSphereRadius() const'
$newRadius = 'SetSphereRadius( float radius )'
$recheck = 'RecheckContactPoints('
$physicsHeader = Edit-DonorSource 'public\vphysics_interface.h' @(
    "$debugContacts = 0;",
    "$objectOutput = 0;",
    "$getRadius = 0;",
    "${recheck}) = 0;",
    'abstract_class IPhysicsObject'
) @(
    "$debugContacts = 0;`r`n$environmentInterface",
    "$objectOutput = 0;`r`n$objectInterface",
    "$getRadius = 0;`r`n`tvirtual void $newRadius = 0;",
    "${recheck} bool searchForNewContacts = false ) = 0;",
    "class IPredictedPhysicsObject;`r`n`r`nabstract_class IPhysicsObject"
) -InputFile $physicsHeader

# Use the retail layout already declared for the game's Windows client and server.
$surfacePattern = '(?s)struct surfaceaudioparams_t\s*\{.*?(?=#define VPHYSICS_SURFACEPROPS_INTERFACE_VERSION)'
$retailHeader = Get-Content -LiteralPath "$repo\public\vphysics_interface.h" -Raw
$header = Get-Content -LiteralPath $physicsHeader -Raw
$retailLayout = [regex]::Match($retailHeader, $surfacePattern).Value
$donorLayout = [regex]::Match($header, $surfacePattern).Value
if (-not $retailLayout -or -not $donorLayout) { throw 'The surface property declarations were not found.' }
$retailLayout = $retailLayout -replace '(?m)^#(?:ifdef PORTAL2_RETAIL_PHYSICS|endif)\r?\n', ''
$retailLayout = "typedef unsigned int HSOUNDSCRIPTHASH;`r`n`r`n" + $retailLayout
$physicsParameters = 'GetPhysicsParameters( int surfaceDataIndex, surfacephysicsparams_t *pParamsOut ) const'
$physicsHeader = Edit-DonorSource 'public\vphysics_interface.h' @(
    $donorLayout,
    "$physicsParameters = 0;"
) @(
    $retailLayout,
    "$physicsParameters = 0;`r`n`tvirtual ISaveRestoreOps *GetMaterialIndexDataOps() const = 0;"
) -InputFile $physicsHeader

$appSystem = Get-Content -LiteralPath "$donor\public\appframework\iappsystem.h" -Raw
$appSystemStart = $appSystem.IndexOf('abstract_class IAppSystem' + "`r`n{")
if ($appSystemStart -lt 0) { throw 'Donor IAppSystem declaration was not found.' }
$appSystemEnd = $appSystem.IndexOf('};', $appSystemStart)
if ($appSystemEnd -lt 0) { throw 'Donor IAppSystem declaration was incomplete.' }
$appSystem = $appSystem.Insert($appSystemEnd, @'
	virtual const AppSystemInfo_t *GetDependencies() { return NULL; }
	virtual AppSystemTier_t GetTier() { return APP_SYSTEM_TIER_OTHER; }
	virtual void Reconnect( CreateInterfaceFn factory, const char *name ) {}

'@)
$appSystem = $appSystem.Insert($appSystemStart, @'
struct AppSystemInfo_t
{
	const char *m_pModuleName;
	const char *m_pInterfaceName;
};

enum AppSystemTier_t
{
	APP_SYSTEM_TIER0 = 0,
	APP_SYSTEM_TIER1,
	APP_SYSTEM_TIER2,
	APP_SYSTEM_TIER3,
	APP_SYSTEM_TIER_OTHER,
};

'@)
$appSystemHeader = "$lab\patched\iappsystem.h"
Set-Content -LiteralPath $appSystemHeader -Value $appSystem -Encoding UTF8
# Both the wrapper and its Tier1 objects must see the same IAppSystem layout.
$wrapperFlags = @('/FIstring', "/FI$appSystemHeader") + @($wrapperFlags | Where-Object { $_ -ne '/FIstring' })
$supportFlags = @('/FIstring', "/FI$appSystemHeader") + @($supportFlags | Where-Object { $_ -ne '/FIstring' })

# Preserve quoted includes among the donor wrapper sources.
Get-ChildItem -LiteralPath "$donor\vphysics" -File -Filter '*.h' |
    Copy-Item -Destination "$lab\patched"
# CSave walks physics datamaps using the server's field offsets and stride.
# Keep both sides on the Portal 2 layout, including the restore interface.
Copy-Item -LiteralPath "$repo\public\datamap.h","$repo\public\isaverestore.h" -Destination "$lab\patched"
$saveHeader = Edit-DonorSource 'vphysics\vphysics_saverestore.h' @(
    '{ offsetof(classNameTypedef,name), 0 }'
) @(
    'offsetof(classNameTypedef,name)'
)
Add-Content -LiteralPath $saveHeader -Value @'
static_assert( sizeof( typedescription_t ) == 60 &&
    offsetof( typedescription_t, fieldSize ) == 12 &&
    offsetof( typedescription_t, pSaveRestoreOps ) == 20 &&
    sizeof( datamap_t ) == 24, "Portal 2 Win32 physics save metadata" );
'@
foreach ($file in $wrapper) {
    if ((Split-Path -Parent $file) -eq "$donor\vphysics") {
        Copy-Item -LiteralPath $file -Destination "$lab\patched"
    }
}
$wrapper = @($wrapper | ForEach-Object {
    if ((Split-Path -Parent $_) -eq "$donor\vphysics") {
        Join-Path "$lab\patched" (Split-Path -Leaf $_)
    } else {
        $_
    }
})

$playerControllerHeader = "$lab\patched\player_controller.h"
Copy-Item -LiteralPath "$repo\public\vphysics\player_controller.h" -Destination $playerControllerHeader
$shadowSource = Edit-DonorSource 'vphysics\physics_shadow.cpp' @(
    'bool IsInContact( void );',
    'm_dampFactor = 1.0f;'
) @(
    "bool IsInContact( void );`r`n`tuint32 GetContactState( uint16 gameFlags ) override;",
    @'
m_dampFactor = 1.0f;
	m_secondsToArrival = 0.0f;
	m_groundPosition.set_to_zero();
	m_maxSpeed.set_to_zero();
	m_currentSpeed.set_to_zero();
	m_lastImpulse.set_to_zero();
	m_enable = false;
	m_onground = false;
	m_updatedSinceLast = false;
'@
)
Add-Content -LiteralPath $shadowSource -Value '#include "portal_player_contact.inl"'
$wrapperFlags += "/FI$playerControllerHeader"

$environmentMethods = ($dynamicsEnvironment | ForEach-Object { "`t$_ override;" }) -join "`r`n"
$null = Edit-DonorSource 'vphysics\physics_environment.h' @(
    "virtual void $debugContacts;",
    'class IVP_Controller;'
) @(
    ("virtual void $debugContacts;`r`n$environmentMethods`r`n" +
        "`tIVP_Standard_Gravity_Controller *GetAlternateGravityController() const { return m_pAlternateGravity; }`r`n" +
        "private:`r`n`tIVP_Standard_Gravity_Controller *m_pAlternateGravity;`r`n`tbool m_hasAlternateGravity;`r`npublic:"),
    "class IVP_Controller;`r`nclass IVP_Standard_Gravity_Controller;"
)
$null = Edit-DonorSource 'vphysics\physics_object.h' @(
    "${recheck});",
    "$getRadius;",
    "$objectOutput;"
) @(
    "${recheck} bool searchForNewContacts = false ) override;",
    "$getRadius;`r`n`tvoid $newRadius override;",
    ("$objectOutput;`r`n" +
        "`tvoid SetUseAlternateGravity( bool enabled ) override;`r`n" +
        "`tvoid SetCollisionHints( uint32 hints ) override { m_collisionHints = hints; }`r`n" +
        "`tuint32 GetCollisionHints() const override { return m_collisionHints; }`r`n" +
        "`tIPredictedPhysicsObject *GetPredictedInterface() const override { return nullptr; }`r`n" +
        "`tvoid SyncWith( IPhysicsObject *other ) override;`r`n" +
        "private:`r`n`tIVP_Controller *GetObjectGravityController() const;`r`n" +
        "`tbool m_useAlternateGravity;`r`n`tuint32 m_collisionHints;`r`npublic:")
)
# SetVelocityInstantaneous writes even when a carried object is stationary.
# WakeNow revives sleeping cores but leaves an active core's idle timers running.
$instantWake = "`tWakeNow();`r`n`r`n`tif ( velocity )"
$objectSource = Edit-DonorSource 'vphysics\physics_object.cpp' @(
    $instantWake,
    "void CPhysicsObject::${recheck})",
    "DestroyFrictionSnapshot( pSnapshot );`r`n}`r`n`r`nCPhysicsEnvironment",
    'return IsControlling( m_pObject->get_core()->environment->get_gravity_controller() );',
    'IVP_Controller *pGravity = m_pObject->get_core()->environment->get_gravity_controller();'
) @(
    "`tWakeNow();`r`n`tcore->reset_freeze_check_values();`r`n`r`n`tif ( velocity )",
    "void CPhysicsObject::${recheck} bool searchForNewContacts )",
    "DestroyFrictionSnapshot( pSnapshot );`r`n`tif ( searchForNewContacts )`r`n`t`tRecheckCollisionFilter();`r`n}`r`n`r`nCPhysicsEnvironment",
    'return IsControlling( GetObjectGravityController() );',
    'IVP_Controller *pGravity = GetObjectGravityController();'
)
Add-Content -LiteralPath $objectSource -Value '#include "portal_dynamics_object.inl"'
$environmentSource = Edit-DonorSource 'vphysics\physics_environment.cpp' @(
    'm_pPhysEnv->simulate_time_step();',
    'm_pPhysEnv->client_data = (void *)this;',
    'delete m_pPhysEnv;',
    'm_pPhysEnv->set_gravity( &gravity );'
) @(
    # Portal 2 samples just before the second PSI boundary. The donor's
    # default of 1.99 reports contact positions too early at 60 Hz.
    'm_pPhysEnv->simulate_time_step( 1.99999f );',
    ("m_pPhysEnv->client_data = (void *)this;`r`n`tm_hasAlternateGravity = false;`r`n" +
        "`tm_pAlternateGravity = new IVP_Standard_Gravity_Controller;`r`n" +
        "`tIVP_U_Point defaultGravity = *m_pPhysEnv->get_gravity();`r`n" +
        "`tm_pAlternateGravity->set_standard_gravity( &defaultGravity );"),
    "delete m_pAlternateGravity;`r`n`tdelete m_pPhysEnv;",
    "m_pPhysEnv->set_gravity( &gravity );`r`n`tif ( !m_hasAlternateGravity )`r`n`t`tm_pAlternateGravity->set_standard_gravity( &gravity );"
)
Add-Content -LiteralPath $environmentSource -Value '#include "portal_dynamics_environment.inl"'
$materialSource = Edit-DonorSource 'vphysics\physics_material.cpp' @(
    "$physicsParameters;",
    'int GetReservedSurfaceIndex( const char *pPropertyName ) const;',
    'prop.data.sounds.stepleft =',
    'prop.data.sounds.stepright =',
    "else`r`n`t`t`t`t{`r`n`t`t`t`t`t// force a breakpoint"
) @(
    "$physicsParameters;`r`n`tISaveRestoreOps *GetMaterialIndexDataOps() const override;",
    "int GetReservedSurfaceIndex( const char *pPropertyName ) const;`r`n`tbool ParsePortalProperty( surfacedata_t &data, const char *key, const char *value );",
    'prop.data.sounds.runStepLeft = prop.data.sounds.walkStepLeft =',
    'prop.data.sounds.runStepRight = prop.data.sounds.walkStepRight =',
    "else if ( !ParsePortalProperty( prop.data, key, value ) )`r`n`t`t`t`t{`r`n`t`t`t`t`t// force a breakpoint"
)
Add-Content -LiteralPath $materialSource -Value '#include "portal_surface_properties.inl"'
