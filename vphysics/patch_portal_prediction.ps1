# Sourced after the PortalDynamics headers and wrapper sources have been patched.
$predictionMethods = @(
    'void SetPredicted( bool enabled )',
    'bool IsPredicted() const',
    'void SetPredictionCommandNum( int command )',
    'int GetPredictionCommandNum() const',
    'void DoneReferencingPreviousCommands( int command )',
    'void RestorePredictedSimulation()',
    'void DestroyCollideOnDeadObjectFlush( CPhysCollide *collide )'
)
$predictionInterface = ($predictionMethods | ForEach-Object { "`tvirtual $_ = 0;" }) -join "`r`n"
$physicsHeader = Edit-DonorSource 'public\vphysics_interface.h' @(
    'void ForceObjectsToSleep( IPhysicsObject **objects, int count ) = 0;',
    "void SyncWith( IPhysicsObject *other ) = 0;`r`n`r`n};"
) @(
    "void ForceObjectsToSleep( IPhysicsObject **objects, int count ) = 0;`r`n$predictionInterface",
    @'
void SyncWith( IPhysicsObject *other ) = 0;
};

abstract_class IPredictedPhysicsObject : public IPhysicsObject
{
public:
	virtual ~IPredictedPhysicsObject() {}
	virtual void SetErrorDelta_Position( const Vector &delta ) = 0;
	virtual void SetErrorDelta_Velocity( const Vector &delta ) = 0;
};
'@
) -InputFile $physicsHeader

$envHeader = Join-Path "$lab\patched" 'physics_environment.h'
$null = Edit-DonorSource 'vphysics\physics_environment.h' @(
    'void ForceObjectsToSleep( IPhysicsObject **objects, int count ) override;',
    'bool m_hasAlternateGravity;'
) @(
    @'
void ForceObjectsToSleep( IPhysicsObject **objects, int count ) override;
	void SetPredicted( bool enabled ) override;
	bool IsPredicted() const override { return m_portalPredicted; }
	void SetPredictionCommandNum( int command ) override;
	int GetPredictionCommandNum() const override { return m_portalCommand; }
	void DoneReferencingPreviousCommands( int command ) override;
	void RestorePredictedSimulation() override;
	void DestroyCollideOnDeadObjectFlush( CPhysCollide *collide ) override;
'@,
    @'
bool m_hasAlternateGravity;
	bool m_portalPredicted = false;
	int m_portalCommand = -1;
	CUtlVector<CPhysCollide *> m_portalDeadCollides;
'@
) -InputFile $envHeader

$objectHeader = Join-Path "$lab\patched" 'physics_object.h'
$null = Edit-DonorSource 'vphysics\physics_object.h' @(
    'class CPhysicsObject : public IPhysicsObject',
    'IPredictedPhysicsObject *GetPredictedInterface() const override { return nullptr; }',
    'bool m_useAlternateGravity;'
) @(
    "struct PortalObjectPrediction;`r`nstruct PortalPredictionState;`r`n`r`nclass CPhysicsObject : public IPredictedPhysicsObject",
    @'
IPredictedPhysicsObject *GetPredictedInterface() const override
	{
		return m_portalPrediction ? const_cast<CPhysicsObject *>( this ) : nullptr;
	}
	void SetErrorDelta_Position( const Vector &delta ) override;
	void SetErrorDelta_Velocity( const Vector &delta ) override;
	void SelectPortalPredictionCommand( int command, bool rewind );
	void BeginPortalPredictionStep( int command );
	void EndPortalPredictionStep( int command, float duration, float commandTime );
	void RestorePortalPredictionStep( int command );
	void DiscardPortalPredictionCommands( int command );
	void RecordPortalControllerStep( float timestep );
	bool SetPortalReplayTarget( const Vector &position, const Vector &velocity, float arrival );
'@,
    @'
bool m_useAlternateGravity;
	PortalObjectPrediction *m_portalPrediction;
	void InitializePortalPrediction();
	void ClearPortalPrediction();
	PortalPredictionState CapturePortalPredictionState() const;
	void ApplyPortalPredictionState( const PortalPredictionState &state );
'@
) -InputFile $objectHeader

$objectSource = Edit-DonorSource 'vphysics\physics_object.cpp' @(
    'SetVolume( volume );',
    "CPhysicsObject::~CPhysicsObject( void )`r`n{"
) @(
    "SetVolume( volume );`r`n`tInitializePortalPrediction();",
    "CPhysicsObject::~CPhysicsObject( void )`r`n{`r`n`tClearPortalPrediction();"
) -InputFile $objectSource
Add-Content -LiteralPath $objectSource -Value '#include "portal_prediction_object.inl"'

$shadowSource = Edit-DonorSource 'vphysics\physics_shadow.cpp' @(
    'void MaxSpeed( const Vector &velocity );',
    "IVP_U_Point`ttargetPositionIVP;",
    'if ( !m_enable )'
) @(
    @'
void MaxSpeed( const Vector &velocity );
	friend struct PortalControllerReplay;
'@,
    @'
if ( m_pObject->SetPortalReplayTarget( position, velocity, secondsToArrival ) )
		return;
	IVP_U_Point targetPositionIVP;
'@,
    @'
m_pObject->RecordPortalControllerStep( es->delta_time );
	if ( !m_enable )
'@
) -InputFile $shadowSource
Add-Content -LiteralPath $shadowSource -Value '#include "portal_prediction_controller.inl"'

$environmentSource = Edit-DonorSource 'vphysics\physics_environment.cpp' @(
    'IPhysicsObjectPairHash *CreateObjectPairHash();',
    'm_pCollisionSolver->EventPSI( this );',
    "END_IVP_ALLOCATION();`r`n`t`tm_inSimulation = false;",
    'm_deadObjects.Purge();'
) @(
    "IPhysicsObjectPairHash *CreateObjectPairHash();`r`nextern IPhysicsCollision *physcollision;",
    @'
const IVP_Time predictionStart = m_pPhysEnv->get_current_time();
		if ( m_portalPredicted )
		{
			FOR_EACH_VEC( m_objects, i )
				static_cast<CPhysicsObject *>( m_objects[i] )->BeginPortalPredictionStep( m_portalCommand );
		}
		m_pCollisionSolver->EventPSI( this );
'@,
    @'
END_IVP_ALLOCATION();
		m_inSimulation = false;
		if ( m_portalPredicted )
		{
			const float duration = static_cast<float>( m_pPhysEnv->get_current_time() - predictionStart );
			if ( duration > 0 )
			{
				FOR_EACH_VEC( m_objects, i )
					static_cast<CPhysicsObject *>( m_objects[i] )->EndPortalPredictionStep( m_portalCommand, duration, deltaTime );
			}
		}
'@,
    @'
m_deadObjects.Purge();
	FOR_EACH_VEC( m_portalDeadCollides, i )
		physcollision->DestroyCollide( m_portalDeadCollides[i] );
	m_portalDeadCollides.RemoveAll();
'@
) -InputFile $environmentSource
$wrapperFlags += '/DPORTAL_PREDICTION_BUILD'
