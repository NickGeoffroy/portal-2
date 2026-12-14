param(
    [string]$SourceEngineRoot = $env:PORTAL2_SOURCE_ENGINE,
    [string]$PortalInstall = 'C:\Portal2',
    [string]$WindowsSdkVersion = '10.0.19041.0',
    [switch]$PortalCollision,
    [switch]$PortalDynamics,
    [switch]$PortalPrediction,
    [string]$ReferenceDll,
    [string]$BuildDirectory,
    [string]$LibraryDirectory,
    [switch]$BuildOnly
)

$ErrorActionPreference = 'Stop'
if ($PortalPrediction) { $PortalDynamics = $true }
if ($PortalDynamics) { $PortalCollision = $true }
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
if (!$SourceEngineRoot) { $SourceEngineRoot = Join-Path $repo 'thirdparty\source-engine-vphysics' }
$donor = (Resolve-Path -LiteralPath $SourceEngineRoot).Path
if ($BuildOnly) {
    if (!$LibraryDirectory) { throw 'BuildOnly requires the five physics libraries and the Tier0 and VStdLib import libraries.' }
    $LibraryDirectory = (Resolve-Path -LiteralPath $LibraryDirectory).Path
} else {
    $install = (Resolve-Path -LiteralPath $PortalInstall).Path
}
$programFiles = ${env:ProgramFiles(x86)}
if ($PortalCollision -and !$BuildOnly) {
    # Keep the comparison independent after the custom DLL is installed.
    if (!$ReferenceDll) {
        $ReferenceDll = Join-Path $programFiles 'Steam\steamapps\common\Portal 2\bin\vphysics.dll'
    }
    if (!(Test-Path -LiteralPath $ReferenceDll -PathType Leaf)) {
        throw 'Pass -ReferenceDll with the path to the original Steam bin\vphysics.dll.'
    }
    $ReferenceDll = (Resolve-Path -LiteralPath $ReferenceDll).Path
}
$vsWhere = Join-Path $programFiles 'Microsoft Visual Studio\Installer\vswhere.exe'
$visualStudio = & $vsWhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $visualStudio) {
    throw 'Visual Studio 2022 x86 C++ Build Tools are required.'
}
$vcVersion = (Get-Content -LiteralPath "$visualStudio\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" -Raw).Trim()
$vc = Join-Path $visualStudio "VC\Tools\MSVC\$vcVersion"
$sdk = Join-Path $programFiles 'Windows Kits\10'
$compiler = Join-Path $vc 'bin\Hostx64\x86\cl.exe'
$linker = Join-Path $vc 'bin\Hostx64\x86\link.exe'

# The donor exposes older interfaces under the same version names.
# Keep the DLL and test executable together in a fresh directory outside the game.
$lab = if ($BuildDirectory) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDirectory) }
       else { Join-Path ([System.IO.Path]::GetTempPath()) "portal2-legacy-vphysics-$([guid]::NewGuid().ToString('N'))" }
New-Item -ItemType Directory -Path $lab,"$lab\bin","$lab\obj","$lab\patched" | Out-Null

function Edit-DonorSource([string]$RelativePath, [string[]]$Before, [string[]]$After, [string]$InputFile) {
    if (-not $InputFile) { $InputFile = Join-Path $donor $RelativePath }
    $source = Get-Content -LiteralPath $InputFile -Raw
    for ($index = 0; $index -lt $Before.Length; ++$index) {
        if (-not $source.Contains($Before[$index])) {
            throw "Unexpected donor source in $RelativePath. Expected $($Before[$index])."
        }
        $source = $source.Replace($Before[$index], $After[$index])
    }
    $patched = Join-Path "$lab\patched" (Split-Path -Leaf $RelativePath)
    Set-Content -LiteralPath $patched -Value $source -Encoding UTF8
    return $patched
}

$wrapper = @(
    'convert', 'ledgewriter', 'main', 'physics_airboat', 'physics_collide',
    'physics_constraint', 'physics_controller_raycast_vehicle', 'physics_environment',
    'physics_fluid', 'physics_friction', 'physics_material', 'physics_motioncontroller',
    'physics_object', 'physics_shadow', 'physics_spring', 'physics_vehicle',
    'physics_virtualmesh', 'trace', 'vcollide_parse', 'vphysics_saverestore'
) | ForEach-Object { "$donor\vphysics\$_.cpp" }
$wrapper += "$donor\public\filesystem_helpers.cpp"

# Compile donor Tier1 and math objects using the same ABI and toolchain as the wrapper.
$support = @(
    'utlbuffer', 'convar', 'tier1', 'byteswap', 'utlsymbol', 'datamanager',
    'utlstring', 'stringpool', 'characterset', 'generichash', 'strtools_unicode'
) | ForEach-Object { "$donor\tier1\$_.cpp" }
$support += @(
    'polyhedron', 'sseconst', 'randsse', 'color_conversion', 'vector',
    'sse', '3dnow', 'almostequal', 'vmatrix'
) | ForEach-Object { "$donor\mathlib\$_.cpp" }

# Adapt the donor support code to the installed Portal 2 Tier0 exports and Win32 CRT.
$support += Edit-DonorSource 'tier1\interface.cpp' @(
    'ThreadWaitForObject( h, true, nTimeout )',
    '#include "tier0/icommandline.h"'
) @(
    'WaitForSingleObject( h, nTimeout )',
    ('#include "tier0/icommandline.h"' + "`r`n#undef CommandLine`r`nPLATFORM_INTERFACE ICommandLine *CommandLine();")
)
$support += Edit-DonorSource 'tier1\strtools.cpp' @(
    'struct tm tmToDisplay = *( Plat_localtime( ( const time_t* )&timeVal, &tmStruct ) );'
) @(
    "if ( localtime_s( &tmStruct, &timeVal ) != 0 )`r`n`t`t`treturn false;`r`n`t`tstruct tm tmToDisplay = tmStruct;"
)
$support += Edit-DonorSource 'mathlib\mathlib_base.cpp' @(
    'if ( !HushAsserts() )',
    '#include "tier0/dbg.h"'
) @(
    'if ( !AreAllAssertsDisabled() )',
    ('#include "tier0/dbg.h"' + "`r`nDBG_INTERFACE bool AreAllAssertsDisabled();")
)

$flags = @(
    '/nologo', '/c', '/MP', '/O2', '/MT', '/EHsc', '/DNDEBUG', '/DWIN32',
    '/DCOMPILER_MSVC', '/DCOMPILER_MSVC32', '/DVPHYSICS_EXPORTS', '/DHAVANA_CONSTRAINTS',
    '/DHAVOK_MOPP', '/D_CRT_SECURE_NO_WARNINGS', "/I$donor\public",
    "/I$donor\public\tier0", "/I$donor\public\tier1", "/I$donor\common"
)
$flags += @(
    'ivp_intern', 'ivp_collision', 'ivp_physics', 'ivp_surface_manager',
    'ivp_utility', 'ivp_controller', 'ivp_compact_builder', 'havana', 'havana\havok'
) | ForEach-Object { "/I$repo\ivp\$_" }
$supportFlags = @(
    '/Gy', '/DTIER1_STATIC_LIB=1', '/DMATHLIB_LIB=1', "/I$donor",
    "/I$donor\public\mathlib", "/I$donor\tier1", "/I$donor\mathlib"
)
$commonLib = if ($BuildOnly) { $LibraryDirectory } else { "$install\lib\common" }
$publicLib = if ($BuildOnly) { $LibraryDirectory } else { "$install\lib\public" }
$libraries = @(
    'ivp_physics', 'ivp_compactbuilder', 'havana_constraints', 'hk_math', 'hk_base'
) | ForEach-Object { "$commonLib\$_.lib" }
$libraries += "$publicLib\tier0.lib", "$publicLib\vstdlib.lib"

$wrapperFlags = @('/GR-')
if ($PortalCollision) {
    # Keep the older object and environment interfaces while porting the collision ABI.
    # MSVC emits overloaded virtuals in reverse order within an overload group.
    $parser = 'VPhysicsKeyParserCreate( const char *pKeyData )'
    $readStat = 'ReadStat( int statID )'
    $declarations = @'
float CollideGetRadius( const CPhysCollide *pCollide )
void *VCollideAllocUserData( vcollide_t *pVCollide, size_t size )
void VCollideFreeUserData( vcollide_t *pVCollide )
void VCollideCheck( vcollide_t *pVCollide, const char *name )
bool TraceBoxAA( const Ray_t &ray, const CPhysCollide *pCollide, trace_t *trace )
'@ -split '\r?\n'
    $interfaceMethods = ($declarations | ForEach-Object { "`tvirtual $_ = 0;" }) -join "`r`n"
    $classMethods = ($declarations | ForEach-Object { "`tvirtual $_;" }) -join "`r`n"

    # VBSP passes this block by reference. Import the Portal 2 definition,
    # including Defaults(), so internal and external callers use the same ABI.
    $convexPattern = '(?ms)^struct convertconvexparams_t\s*\{.*?^\};'
    $oldConvex = [regex]::Matches((Get-Content -LiteralPath "$donor\public\vphysics_interface.h" -Raw), $convexPattern)
    $newConvex = [regex]::Matches((Get-Content -LiteralPath "$repo\public\vphysics_interface.h" -Raw), $convexPattern)
    if ($oldConvex.Count -ne 1 -or $newConvex.Count -ne 1) { throw 'Expected one convex conversion parameter block in each physics header.' }
    $physicsHeader = Edit-DonorSource 'public\vphysics_interface.h' @(
        $oldConvex[0].Value,
        "$parser = 0;",
        "$readStat = 0;"
    ) @(
        $newConvex[0].Value,
        "$parser = 0;`r`n`tvirtual IVPhysicsKeyParser *VPhysicsKeyParserCreate( vcollide_t *pVCollide ) = 0;",
        "$readStat = 0;`r`n`r`n$interfaceMethods"
    )
    $null = Edit-DonorSource 'public\vcollide.h' @(
        '*pKeyValues;'
    ) @(
        "*pKeyValues;`r`n`tvoid *pUserData;"
    )
    $vector4DHeader = Edit-DonorSource 'public\mathlib\vector4d.h' @(
        'class alignas(16) Vector4D'
    ) @(
        'class Vector4D'
    )
    $rayHeader = Edit-DonorSource 'public\cmodel.h' @(
        "bool`tm_IsRay;",
        'm_IsSwept = (m_Delta.LengthSqr() != 0);'
    ) @(
        "const matrix3x4_t *m_pWorldAxisTransform;`r`n`tbool`tm_IsRay;",
        "m_pWorldAxisTransform = nullptr;`r`n`t`tm_IsSwept = (m_Delta.LengthSqr() != 0);"
    )
    $parserHeader = "$lab\patched\vcollide_parse.h"
    Copy-Item -LiteralPath "$repo\public\vcollide_parse.h" -Destination $parserHeader
    $parserSource = Edit-DonorSource 'vphysics\vcollide_parse.cpp' @(
        '#include "vcollide_parse_private.h"',
        'CVPhysicsParse( const char *pKeyData );',
        'CVPhysicsParse::CVPhysicsParse( const char *pKeyData )',
        'm_pText = pKeyData;',
        'char m_blockName[MAX_KEYVALUE];',
        'SkipBlock( void ) { ParseCustom(NULL, NULL); }',
        "pSolid->index = atoi(value);`r`n`t`t}",
        'V_strcpy_safe( pFluid->surfaceprop, "water" );'
    ) @(
        "#include <cstdint>`r`n#include `"vcollide_parse_private.h`"`r`n#include `"vphysics/collision_set.h`"",
        'CVPhysicsParse( const char *pKeyData, bool readContents = false, std::string packedText = {} );',
        'CVPhysicsParse::CVPhysicsParse( const char *pKeyData, bool readContents, std::string packedText ) : m_readContents( readContents ), m_packedText( std::move( packedText ) )',
        'm_pText = m_packedText.empty() ? pKeyData : m_packedText.c_str();',
        "char m_blockName[MAX_KEYVALUE];`r`n`tbool m_readContents;`r`n`tstd::string m_packedText;",
        ("SkipBlock( void ) { if ( m_packedText.empty() ) ParseCustom(NULL, NULL); else NextBlock(); }`r`n" +
            "`tvoid ParseCollisionRules( ragdollcollisionrules_t *rules, IVPhysicsKeyHandler *handler ) override;`r`n" +
            "`tvoid ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *friction, IVPhysicsKeyHandler *handler ) override;"),
        ("pSolid->index = atoi(value);`r`n`t`t}`r`n`t`telse if ( m_readContents && !Q_stricmp( key, `"contents`" ) )`r`n`t`t{`r`n`t`t`tpSolid->contents = atoi(value);`r`n`t`t}" +
            "`r`n`t`telse if ( m_readContents && !Q_stricmp( key, `"rotinertialimit`" ) )`r`n`t`t{`r`n`t`t`tpSolid->params.rotInertiaLimit = atof(value);`r`n`t`t}"),
        "if ( m_packedText.empty() )`r`n`t`t`tV_strcpy_safe( pFluid->surfaceprop, `"water`" );"
    )
    Add-Content -LiteralPath $parserSource -Value '#include "portal_ragdoll_parser.inl"', '#include "portal_packed_descriptor.inl"', '#include "portal_packed_descriptor_writer.inl"'
    $collisionSource = Edit-DonorSource 'vphysics\physics_collide.cpp' @(
        "$parser;",
        "$readStat { return 0; }",
        'delete[] pVCollide->pKeyValues;',
        'void CPhysicsCollision::VCollideLoad(',
        "pOutput->pKeyValues = new char[keySize];`r`n`tmemcpy( pOutput->pKeyValues, pBuffer + position, keySize );`r`n`tpOutput->descSize = 0;"
    ) @(
        "$parser;`r`n`tvirtual IVPhysicsKeyParser *VPhysicsKeyParserCreate( vcollide_t *pVCollide );",
        "$readStat { return 0; }`r`n$classMethods",
        "delete[] pVCollide->pKeyValues;`r`n`tVCollideFreeUserData( pVCollide );",
        "void LoadPortalCollisionDescription( vcollide_t &model, const char *bytes, size_t size, bool swap );`r`n`r`nvoid CPhysicsCollision::VCollideLoad(",
        'LoadPortalCollisionDescription( *pOutput, pBuffer + position, keySize, swap );'
    )
    Add-Content -LiteralPath $collisionSource -Value '#include "portal_collision.inl"'
    $wrapper = @($wrapper | Where-Object {
        $_ -ne "$donor\vphysics\physics_collide.cpp" -and $_ -ne "$donor\vphysics\vcollide_parse.cpp"
    })
    $wrapper += $collisionSource, $parserSource
    # Include the STL before the donor platform headers define their inline macro.
    $layoutFlags = @('/FIstring', "/FI$donor\public\mathlib\vector.h", "/FI$vector4DHeader")
    $wrapperFlags += $layoutFlags + @("/FI$physicsHeader", "/FI$rayHeader", "/FI$parserHeader", "/I$donor\vphysics", "/I$PSScriptRoot")
    $supportFlags += $layoutFlags
    if ($PortalDynamics) {
        . "$PSScriptRoot\patch_portal_dynamics.ps1"
    }
    if ($PortalPrediction) {
        . "$PSScriptRoot\patch_portal_prediction.ps1"
    }
}

$savedInclude = $env:INCLUDE
$savedLib = $env:LIB
Push-Location "$lab\obj"
try {
    $env:INCLUDE = "$vc\include;$sdk\Include\$WindowsSdkVersion\ucrt;$sdk\Include\$WindowsSdkVersion\um;$sdk\Include\$WindowsSdkVersion\shared"
    $env:LIB = "$vc\lib\x86;$sdk\Lib\$WindowsSdkVersion\ucrt\x86;$sdk\Lib\$WindowsSdkVersion\um\x86"

    & $compiler @flags @wrapperFlags @wrapper
    if ($LASTEXITCODE -ne 0) { throw 'Legacy VPhysics wrapper compilation failed.' }
    & $compiler @flags @supportFlags @support
    if ($LASTEXITCODE -ne 0) { throw 'Donor support compilation failed.' }
    $objects = @(Get-ChildItem -LiteralPath "$lab\obj" -Filter '*.obj' | ForEach-Object FullName)
    & $linker /nologo /dll /MACHINE:X86 /SAFESEH /OPT:REF "/OUT:$lab\bin\vphysics.dll" @objects @libraries
    if ($LASTEXITCODE -ne 0) { throw 'Legacy VPhysics linking failed.' }
    if ($BuildOnly) { return }
    if ($PortalCollision) {
        $probeFlags = @(
            '/nologo', '/MT', '/EHsc', '/DNDEBUG', '/DWIN32',
            '/DCOMPILER_MSVC', '/DCOMPILER_MSVC32', '/DPORTAL2_RETAIL_PHYSICS',
            "/I$repo\public", "/I$repo\public\tier0", "/I$repo\public\tier1",
            "$PSScriptRoot\traceperf\portal_collision_probe.cpp",
            "$install\lib\public\tier0.lib", "/Fe$lab\bin\portal_collision_probe.exe"
        )
        & $compiler @probeFlags
        if ($LASTEXITCODE -ne 0) { throw 'Portal collision probe compilation failed.' }
        if ($PortalDynamics) {
            $dynamicsProbeFlags = $probeFlags |
                ForEach-Object { $_.Replace('portal_collision_probe', 'portal_dynamics_probe') }
            & $compiler @dynamicsProbeFlags
            if ($LASTEXITCODE -ne 0) { throw 'Portal dynamics probe compilation failed.' }
        }
        if ($PortalPrediction) {
            $predictionProbeFlags = $probeFlags |
                ForEach-Object { $_.Replace('portal_collision_probe', 'portal_prediction_probe') }
            & $compiler @predictionProbeFlags
            if ($LASTEXITCODE -ne 0) { throw 'Portal prediction probe compilation failed.' }
        }
    }
} finally {
    $env:INCLUDE = $savedInclude
    $env:LIB = $savedLib
    Pop-Location
}

Copy-Item -LiteralPath "$install\bin\traceperf.exe","$install\bin\tier0.dll" -Destination "$lab\bin"
& "$lab\bin\traceperf.exe"
if ($LASTEXITCODE -ne 0) { throw 'Collision baseline failed against the legacy wrapper.' }
if ($PortalCollision) {
    & "$lab\bin\portal_collision_probe.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Portal collision probe failed against the test DLL.' }

    $reference = Join-Path $lab 'reference'
    New-Item -ItemType Directory -Path $reference | Out-Null
    Copy-Item -LiteralPath $ReferenceDll -Destination "$reference\vphysics.dll"
    Copy-Item -LiteralPath "$install\bin\tier0.dll","$lab\bin\portal_collision_probe.exe" -Destination $reference
    $packedFixture = Join-Path $reference 'packed_fixture.bin'
    & "$reference\portal_collision_probe.exe" --capture $packedFixture
    if ($LASTEXITCODE -ne 0) { throw 'The installed VPhysics reference failed to produce the packed fixture.' }
    & "$lab\bin\portal_collision_probe.exe" --packed $packedFixture
    if ($LASTEXITCODE -ne 0) { throw 'The test DLL failed to read the packed reference fixture.' }
    $generatedFixture = Join-Path "$lab\bin" 'packed_fixture.bin'
    & "$lab\bin\portal_collision_probe.exe" --capture $generatedFixture
    if ($LASTEXITCODE -ne 0) { throw 'The test DLL failed to write the packed fixture.' }
    & "$reference\portal_collision_probe.exe" --read-packed $generatedFixture
    if ($LASTEXITCODE -ne 0) { throw 'The installed VPhysics parser failed to read the generated fixture.' }
    if ((Get-FileHash -LiteralPath $generatedFixture).Hash -ne (Get-FileHash -LiteralPath $packedFixture).Hash) {
        throw 'The generated packed fixture differs from the Steam reference.'
    }
    if ($PortalDynamics) {
        Copy-Item -LiteralPath "$lab\bin\portal_dynamics_probe.exe" -Destination $reference
        & "$reference\portal_dynamics_probe.exe"
        if ($LASTEXITCODE -ne 0) { throw 'The installed VPhysics reference failed the dynamics probe.' }
        & "$lab\bin\portal_dynamics_probe.exe"
        if ($LASTEXITCODE -ne 0) { throw 'The test DLL failed the dynamics probe.' }
    }
    if ($PortalPrediction) {
        Copy-Item -LiteralPath "$lab\bin\portal_prediction_probe.exe" -Destination $reference
        & "$reference\portal_prediction_probe.exe" --verify-controller-replay
        if ($LASTEXITCODE -ne 0) { throw 'The installed VPhysics reference failed the prediction probe.' }
        & "$lab\bin\portal_prediction_probe.exe" --verify-controller-replay
        if ($LASTEXITCODE -ne 0) { throw 'The test DLL failed the prediction probe.' }
    }
}
Write-Output "Legacy test DLL: $lab\bin\vphysics.dll"
