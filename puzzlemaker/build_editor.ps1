# Run in a fresh PowerShell process. Uses the same VC10 headers and libraries as the Win32 client.
param(
    [string]$SdkRoot = "$env:TEMP\portal2-win7-sdk-71\tools",
    [string]$GameBin = "C:\Portal2\bin",
    [string]$ClientLinkResponse,
    [switch]$BuildOnly,
    [switch]$CheckAssembly,
    [string]$Zig = "$env:TEMP\pm-compiler\ziglang\zig.exe",
    [string]$BitmapLibrary = "$env:TEMP\portal2-extra-build\bitmap-safeseh\bin\bitmap.lib",
    [string]$BuildDirectory
)
$ErrorActionPreference = 'Stop'
if ($BuildOnly -and $CheckAssembly) { throw 'Assembly comparison requires a reference build' }
$root = (Resolve-Path "$PSScriptRoot\..").Path
$work = if ($BuildDirectory) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDirectory) }
        else { Join-Path $env:TEMP ("portal2-pm-" + [guid]::NewGuid().ToString("N")) }
New-Item -ItemType Directory -Path $work | Out-Null
Write-Host "Build directory $work"
function Assert-BuildStep([string]$step) {
    if ($LASTEXITCODE -ne 0) { throw "$step failed with exit code $LASTEXITCODE" }
}
$actionClasses = @('CBatchActions','CAddObject','CMoveObject','CPlaceConnection','CSetSolid','CSetPortalable',
    'CSetChamberSize','CSelectItem','CMoveCarat','CMoveCamera','CSetItemProperty','CTransmuteItem',
    'CSetConfig','CMoveAntLine','CSetConnectionVisibility','CAdjustCatapultHeight','CToggleUIItem')

$batchClasses = @('CBatchGeometryTrianglePrivate','CBatchGeometryQuadPrivate','CBatchGeometrySurfaceTexturePrivate')

function Get-ItemVirtualMethods([string]$object, [string[]]$classes) {
    $relocations = & $dumpbin /nologo /relocations $object
    Assert-BuildStep "Read relocations from $object"
    $tables = @{}
    $current = $null
    foreach ($line in $relocations) {
        if ($line -match '^RELOCATIONS #') { $current = $null }
        if ($line -notmatch '\sDIR32\s+\w+\s+\w+\s+(\S+)') { continue }
        $symbol = $Matches[1]
        if ($symbol -match '^\?\?_R4(C\w+)@@6B@$') {
            $name = $Matches[1]
            if ($name -in $classes) {
                $current = $name
                $tables[$name] = @()
            }
        } elseif ($current) {
            $tables[$current] += $symbol
        }
    }
    foreach ($name in $classes) {
        $slots = switch ($name) {
            { $_ -in $actionClasses } { 9 }
            { $_ -in $batchClasses } { 1 }
            'CEditorItemConnectionAntLine' { 5 }
            'CBaseRenderable' { 1 }
            'CPuzzleMaker' { 55 }
            'CQP2EditorViewport' { 20 }
            { $_ -in 'CEditorUIPanel','CEditorUIBorderControls','CEditorUIMenu','CEditorUIBudgetBar','CEditorUISubMenu',
                'CEditorUIConnectionView','CEditorUIMainMenu','CEditorUIToolbar','CEditorUIPalette' } { 17 }
            { $_ -in 'CEditorUISubMenuItem','CEditorUITimerItem' } { 20 }
            { $_ -in 'CEditorUIPushButton','CEditorUICheckBox','CEditorUIDraggableButton' } { 18 }
            'CItemBarrierAnchor' { 53 }
            { $_ -in 'CItemBaseDoor','CItemEntranceDoor','CItemCoopEntranceDoor' } { 56 }
            { $_ -in 'CItemExitDoorBase','CItemExitDoor','CItemCoopExitDoor' } { 58 }
            default { 52 }
        }
        if ($tables[$name].Count -ne $slots) { throw "Expected $slots virtual methods for $name in $object" }
        $tables[$name]
    }
}
# Compare the complete public and private item base method set, including
# the constructor, destructor and inline methods emitted with the vtable.
function Get-ItemBaseMethods([string]$object) {
    $symbols = & $dumpbin /nologo /symbols $object
    Assert-BuildStep "Read item base methods in $object"
    foreach ($line in $symbols) {
        if ($line -cmatch ' SECT\w+ .*External\s+\| (\?(?:\w+@|\?[01])CEditorItemBase@@\S+)' -and
            $Matches[1] -notlike '?ValidateVoxelPlacement@*') {
            $Matches[1]
        }
    }
}

if ($CheckAssembly) {
    if (!$PSBoundParameters.ContainsKey('Zig') -and !(Test-Path -LiteralPath $Zig)) { $Zig = 'zig.exe' }
    $Zig = (Get-Command $Zig -CommandType Application -ErrorAction Stop).Source
}
$oldZigCache = $env:ZIG_GLOBAL_CACHE_DIR
$oldInclude = $env:INCLUDE
$oldLib = $env:LIB
Push-Location $work
try {
    $programFiles = ${env:ProgramFiles(x86)}
    $vsWhere = Join-Path $programFiles 'Microsoft Visual Studio\Installer\vswhere.exe'
    $visualStudio = & $vsWhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $vcVersion = (Get-Content -LiteralPath "$visualStudio\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" -Raw).Trim()
    $vc = Join-Path $visualStudio "VC\Tools\MSVC\$vcVersion"
    $compiler = Join-Path $vc 'bin\Hostx64\x86\cl.exe'
    $linker = Join-Path $vc 'bin\Hostx64\x86\link.exe'
    $vc="$SdkRoot\vc_stdx86\Program Files\Microsoft Visual Studio 10.0\VC"
    $sdk="$SdkRoot\WinSDKBuild\Program Files\Microsoft SDKs\Windows\v7.1"
    $env:INCLUDE="$vc\include;$sdk\Include"
    $env:LIB="$vc\lib;$sdk\Lib"
    $librarian=Join-Path (Split-Path $compiler) 'lib.exe'
    $flags=@('/nologo','/c','/MT','/O2','/Gy','/GF','/Zc:sizedDealloc-','/Zc:threadSafeInit-','/DWIN32','/D_WIN32','/DNDEBUG','/DCOMPILER_MSVC','/DCOMPILER_MSVC32','/DLIBNAME=puzzlemaker_lib',"/I$root\public","/I$root\public\tier0","/I$root\public\tier1","/I$root\common")
    $libpath="$root\lib\public"
    $linkFlags=@('/nologo','/SAFESEH','/MACHINE:X86','/SUBSYSTEM:CONSOLE','/OPT:REF',"/LIBPATH:$libpath",'tier1.lib','tier0.lib','vstdlib.lib','mathlib.lib','user32.lib','advapi32.lib','kernel32.lib')

    $dumpbin = Join-Path (Split-Path $compiler) 'dumpbin.exe'
    $reference = "$root\lib\common\puzzlemaker_lib.lib"
    $candidate = "$work\puzzlemaker_lib.lib"
    $itemClasses = @('itembuttonfloor','itempedestalbutton','itemcatapulttarget','itembasedropper',
        'itemcubedropper','itemcatapult','itemcube','itempaintdropper','itempaintsplat','itemlightstrip',
        'itemlightbridge','itemstairs','itemangledpanel','itempanelflip','itempistonplatform','itempistonplatformextent',
        'itemrailplatform','itemrailplatformextent','itembarrieranchor','itembarrierextent','itembarrierhazard','itembarrierhazardextent',
        'itemlaseremitter','itemtbeam','itemgoo','itemexitdoor','itemturret')
    $names = @('editorkeyvalues','editorfilebuffer','chamberantlines','chambergoo','chamberread','chamberwrite','chamberlifetime','chamberfile','chamberexport','chamberworld','chamberlights','chamberbrushes','chambermaterials','chamberneighbors','chambergenerate','chamberprogress','chambernodes','chamberinit','chambercache','chamberlayouts','chambercollision','chamberdelete','chamberqueries','chamberlinks','chamberpieces','chamberextrusion','chambersize','chamberanchors','chamberbounds','chamberflood','chambercopy','chamberfaces','chambercarat','chamberportal','chamberselection','chambervoxels','chamberstate','editoroverlay','editorlight','editorstartup','editorlevels','editorsave','editormetadata','editorfiles','editormodelrender','editormodelsetup','editorgeometry','editormodel','editortexture','editorrenderstate','editorgraphics','editorresources','editorpasses','editorframe','editorpresentation','editorstate','viewport','viewportstartup','editorcamera','viewportdispatch','viewportvoxels','viewportshading','viewportoverlay','viewportscene','viewportdrawing','viewportrender','viewportkeyboard','viewportmouse','viewportselection','viewportprojection','cameratransform','editorvectors','viewportcamera','viewportinit','viewportcursors','editorwidgets','editorevents','editorservice','mainwindow','mainwindow_state','editoritemfactory_create','editoritemfactory','stdafx','editoritembase','intvector','carat','editoritemconnection','exportplane','exportsolid','itemVMFExport',
        'antline_texture_manager','editoritemconnectionantline','keybindings','save_versioning','baserenderable',
        'editoruilabel','editoruipanel','editoruipushbutton','editoruicheckbox',
        'editoruidraggablebutton','editoruibordercontrols','editoruimenu','editoruibudgetbar',
        'editoruisubmenu','editoruisubmenuitem','editoruitimeritem','editoruiconnectionview',
        'editoruimainmenu','editoruitoolbar','editoruipalette','editoruicallbacks','actionfactory','actions','brushcreation','render_batch','render_utils','vbsp_test','reader3ds','puzzlemaker_jpeg','utils','editoruimanager') + $itemClasses + 'puzzlemaker_internal'
    $sources = @($names | ForEach-Object { "$PSScriptRoot\$_.cpp" })
    $sources += "$root\common\debug_lib_check.cpp"
    $objects = @($sources | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) + '.obj' })
    $probes = [ordered]@{ editor = 4721; export = 9720; item = 167085; keybindings = 689; save = 3483; ui = 12636; actions = 234; brushcreation = 9701;
        render_utils = 834; vbsp_test = 895; reader3ds = 828; puzzlemaker_jpeg = 16; utils = 1827 }
    $tests = @($probes.Keys | ForEach-Object { "$PSScriptRoot\tests\${_}_probe.cpp" })
    $tests += "$PSScriptRoot\tests\factory_fixture.cpp"
    $tests += "$PSScriptRoot\tests\viewport_controls_probe.cpp"
    $tests += "$PSScriptRoot\tests\menu_budget_probe.cpp"
    $tests += "$PSScriptRoot\tests\callback_probe.cpp"
    $itemTests = @('button_probe','linked_item_probe','cube_probe','catapult_probe','box_probe','paint_probe',
        'splat_probe','bridge_probe','panel_probe','piston_probe','rail_probe','barrier_probe','hazard_probe','beam_probe','door_probe',
        'antline_probe','routing_probe','turret_probe','renderable_probe','connection_view_probe')
    $tests += @($itemTests | ForEach-Object { "$PSScriptRoot\tests\$_.cpp" })
    $tests += "$PSScriptRoot\tests\frustum_probe.cpp"
    $tests += "$PSScriptRoot\tests\picking_probe.cpp"
    $tests += "$PSScriptRoot\tests\drawing_probe.cpp"
    $tests += "$PSScriptRoot\tests\scene_probe.cpp"
    $tests += "$PSScriptRoot\tests\overlay_probe.cpp"
    $tests += "$PSScriptRoot\tests\shading_probe.cpp"
    $tests += "$PSScriptRoot\tests\voxels_probe.cpp"
    $tests += "$PSScriptRoot\tests\dispatch_probe.cpp"
    $tests += "$PSScriptRoot\tests\startup_probe.cpp"
    $tests += "$PSScriptRoot\tests\editormodel_probe.cpp"
    $tests += "$PSScriptRoot\tests\editorbackend_probe.cpp"
    $tests += "$PSScriptRoot\tests\chamber_edit_probe.cpp"
    $tests += "$PSScriptRoot\tests\chamber_init_probe.cpp"
    $tests += "$PSScriptRoot\tests\chamber_surface_probe.cpp"
    $tests += "$PSScriptRoot\tests\chamber_vmf_probe.cpp"
    $tests += "$PSScriptRoot\tests\editorfilebuffer_probe.cpp"
    $tests += "$PSScriptRoot\tests\chamber_file_probe.cpp"
    $tests += "$PSScriptRoot\tests\chamber_render_probe.cpp"
    $tests += "$PSScriptRoot\tests\chamber_probe.cpp"
    $tests += "$PSScriptRoot\tests\editor_lifetime_probe.cpp"
    $tests += "$PSScriptRoot\tests\editoroverlay_probe.cpp"
    $tests += "$PSScriptRoot\tests\editorresources_probe.cpp"
    $tests += "$PSScriptRoot\tests\editorfiles_probe.cpp"
    $tests += "$PSScriptRoot\tests\editorstate_probe.cpp"
    if ($BuildOnly) { $tests = @() }
    # IA32 uses the VC10 runtime's __ftol2 for 64-bit milliseconds. SSE2
    # would require the newer __dtol3 helper when linking the client.
    $timerSources = "$PSScriptRoot\editorwidgets.cpp","$PSScriptRoot\chamberlayouts.cpp"
    & $compiler @flags /arch:IA32 @timerSources > compile.log
    Assert-BuildStep 'Compile editor widgets and timers'
    $sseSources = $sources | Where-Object { $_ -notin $timerSources }
    & $compiler @flags /arch:SSE2 @sseSources @tests >> compile.log
    Get-Content compile.log
    Assert-BuildStep 'Compile editor sources and probe'

    # Always create a fresh archive. Only the comparison tests need the supplied one.
    & $librarian /nologo /machine:x86 "/out:$candidate" @objects > archive.log
    Get-Content archive.log
    Assert-BuildStep 'Create editor archive'
    if (Select-String 'LNK4006' archive.log) { throw 'Duplicate definition in editor archive' }
    $built = @(& $librarian /nologo /list $candidate)
    Assert-BuildStep 'Check archive membership'
    if ($built.Count -ne 150 -or (Compare-Object $objects $built)) { throw 'Unexpected editor archive members' }
    Write-Host "Rebuilt $($built.Count) objects from $($sources.Count) C++ sources."

    if (!$BuildOnly) {
        Copy-Item "$GameBin\tier0.dll","$GameBin\vstdlib.dll" -Destination $work
        $members = @(& $librarian /nologo /list $reference)
        Assert-BuildStep 'Read supplied archive'
        foreach ($object in ($objects + 'keyvalues_qt.obj' + 'datamodel.obj')) {
            if ($object -in 'editoritemfactory_create.obj','mainwindow_state.obj','editorservice.obj','editorevents.obj','editorwidgets.obj','viewportcursors.obj','viewportinit.obj','editorvectors.obj','viewportcamera.obj','cameratransform.obj','viewportprojection.obj','viewportselection.obj','viewportmouse.obj','viewportkeyboard.obj','viewportrender.obj','viewportdrawing.obj','viewportscene.obj','viewportoverlay.obj','viewportshading.obj','viewportvoxels.obj','viewportdispatch.obj','editorcamera.obj','editorstate.obj','editorpresentation.obj','editorframe.obj','editorpasses.obj','editorresources.obj','editorgraphics.obj','editorrenderstate.obj','editortexture.obj','editormodel.obj','editorgeometry.obj','editormodelsetup.obj','editormodelrender.obj','editorfiles.obj','editormetadata.obj','editorsave.obj','editorlevels.obj','editorstartup.obj','editorlight.obj','editoroverlay.obj','chamberstate.obj','chambervoxels.obj','chamberselection.obj','chamberportal.obj','chambercarat.obj','chamberfaces.obj','chambercopy.obj','chamberflood.obj','chamberbounds.obj','chamberanchors.obj','chambersize.obj','chamberextrusion.obj','chamberpieces.obj','chamberlinks.obj','chamberqueries.obj','chamberdelete.obj','chambercollision.obj','chamberlayouts.obj','chambercache.obj','chamberinit.obj','chambernodes.obj','chamberprogress.obj','chambergenerate.obj','chamberneighbors.obj','chambermaterials.obj','chamberbrushes.obj','chamberlights.obj','chamberworld.obj','chamberexport.obj','chamberfile.obj','chamberlifetime.obj','chamberwrite.obj','chamberread.obj','chambergoo.obj','chamberantlines.obj','editorfilebuffer.obj','editorkeyvalues.obj','viewportstartup.obj') { continue } # split reference objects
            $match = @($members | Where-Object { (Split-Path -Leaf $_) -eq $object })
            if ($match.Count -ne 1) { throw "Expected one copy of $object" }
            if ($object -in 'editoritemfactory.obj','mainwindow.obj','viewport.obj','puzzlemaker_internal.obj','datamodel.obj') {
                & $librarian /nologo "/extract:$($match[0])" "/out:original-$object" $reference
                Assert-BuildStep "Extract comparison reference for $object"
            }
            if ([IO.Path]::GetFileNameWithoutExtension($object) -in $itemClasses -or
                $object -in 'editoritemconnectionantline.obj','baserenderable.obj','editoruicheckbox.obj',
                    'editoruipanel.obj','editoruipushbutton.obj','editoruidraggablebutton.obj','editoruibordercontrols.obj',
                    'editoruimenu.obj','editoruibudgetbar.obj','editoruisubmenu.obj','editoruisubmenuitem.obj',
                    'editoruitimeritem.obj','editoruiconnectionview.obj','editoruimainmenu.obj','editoruitoolbar.obj',
                    'editoruipalette.obj','actions.obj','render_batch.obj') {
                & $librarian /nologo "/extract:$($match[0])" "/out:original-$object" $reference
                Assert-BuildStep "Extract original $object"
                $classes = if ($object -eq 'render_batch.obj') {
                    $batchClasses
                } elseif ($object -eq 'actions.obj') {
                    $actionClasses
                } elseif ($object -eq 'itemexitdoor.obj') {
                    'CItemBaseDoor','CItemExitDoorBase'
                } elseif ($object -eq 'editoritemconnectionantline.obj') {
                    'CEditorItemConnectionAntLine'
                } elseif ($object -eq 'baserenderable.obj') {
                    'CBaseRenderable'
                } elseif ($object -eq 'editoruicheckbox.obj') {
                    'CEditorUICheckBox'
                } elseif ($object -eq 'editoruipanel.obj') {
                    'CEditorUIPanel'
                } elseif ($object -eq 'editoruipushbutton.obj') {
                    'CEditorUIPushButton'
                } elseif ($object -eq 'editoruidraggablebutton.obj') {
                    'CEditorUIDraggableButton'
                } elseif ($object -eq 'editoruibordercontrols.obj') {
                    'CEditorUIBorderControls'
                } elseif ($object -eq 'editoruimenu.obj') {
                    'CEditorUIMenu'
                } elseif ($object -eq 'editoruibudgetbar.obj') {
                    'CEditorUIBudgetBar'
                } elseif ($object -eq 'editoruisubmenu.obj') {
                    'CEditorUISubMenu'
                } elseif ($object -eq 'editoruisubmenuitem.obj') {
                    'CEditorUISubMenuItem'
                } elseif ($object -eq 'editoruitimeritem.obj') {
                    'CEditorUITimerItem'
                } elseif ($object -eq 'editoruiconnectionview.obj') {
                    'CEditorUIConnectionView'
                } elseif ($object -eq 'editoruimainmenu.obj') {
                    'CEditorUIMainMenu'
                } elseif ($object -eq 'editoruitoolbar.obj') {
                    'CEditorUIToolbar'
                } elseif ($object -eq 'editoruipalette.obj') {
                    'CEditorUIPalette'
                } else { 'C' + [IO.Path]::GetFileNameWithoutExtension($object) }
                $originalMethods = Get-ItemVirtualMethods "original-$object" $classes
                $rebuiltMethods = Get-ItemVirtualMethods $object $classes
                if (($originalMethods -join '|') -cne ($rebuiltMethods -join '|')) {
                    throw "Virtual method order or signatures changed in $object"
                }
            }
            if ($object -eq 'keyvalues_qt.obj') {
                # The Win32 editor has no Qt key/value implementation in this member.
                & $librarian /nologo "/extract:$($match[0])" "/out:$object" $reference
                Assert-BuildStep "Inspect $object"
                $headers = & $dumpbin /nologo /headers $object
                Assert-BuildStep "Check $object sections"
                $sections = @($headers | Where-Object { $_ -match '^\s*(\.\S+) name\s*$' } |
                    ForEach-Object { $_.Trim().Split(' ')[0] })
                if (!$sections.Count -or ($sections | Where-Object { $_ -notin '.debug$S','.debug$T','.drectve' })) {
                    throw 'Cannot confirm that keyvalues_qt.obj has no code or data'
                }
            }
        }

        $baseMember = $members | Where-Object { (Split-Path -Leaf $_) -eq 'editoritembase.obj' }
        & $librarian /nologo "/extract:$baseMember" /out:original-editoritembase.obj $reference
        Assert-BuildStep 'Extract item base'
        $baseSlots = Get-ItemVirtualMethods 'original-editoritembase.obj' 'CEditorItemBase'
        $newSlots = Get-ItemVirtualMethods 'editoritembase.obj' 'CEditorItemBase'
        if (($baseSlots -join '|') -cne ($newSlots -join '|')) { throw 'Item base virtual methods changed' }
        $baseOriginal = @(Get-ItemBaseMethods 'original-editoritembase.obj')
        $baseRebuilt = @(Get-ItemBaseMethods 'editoritembase.obj')
        if ($baseOriginal.Count -ne 139 -or (Compare-Object $baseOriginal $baseRebuilt -CaseSensitive)) {
            throw 'Item base method set changed'
        }

        # The factory constructs the four concrete door types and owns their virtual tables.
        $doors = 'CItemEntranceDoor','CItemCoopEntranceDoor','CItemExitDoor','CItemCoopExitDoor'
        $originalDoors = Get-ItemVirtualMethods 'original-editoritemfactory.obj' $doors
        $rebuiltDoors = Get-ItemVirtualMethods 'door_probe.obj' $doors
        if (($originalDoors -join '|') -cne ($rebuiltDoors -join '|')) { throw 'Door factory virtual methods changed' }

        $cppDoors = Get-ItemVirtualMethods 'editoritemfactory_create.obj' $doors
        if (($originalDoors -join '|') -cne ($cppDoors -join '|')) { throw 'C++ door virtual methods changed' }
        function Get-FactoryMethods([string]$object) {
            $symbols = & $dumpbin /nologo /symbols $object
            Assert-BuildStep "Read factory methods in $object"
            foreach ($line in $symbols) {
                if ($line -cmatch ' SECT\w+ .*External\s+\| (\?\w+@CEditorItemFactory@@\S+)') { $Matches[1] }
            }
        }
        # Also compare the support functions and constructors outside the 106 named methods.
        $supportPattern = '^(\?\?[01]CEditorItemFactory@@|\?\?0(ItemData|ItemSubType)@CEditorItemFactory@@|\?(VerifyInstanceData|DepthTest)@@|\?Mark(EntireSurface|EntirePosition|PartialSlice|Slice)@OccupiedVoxel@CEditorItemFactory@@|\?IsValidPosition@ItemTransformedOffsetConnectionPoints_t@CEditorItemFactory@@)'
        function Get-FactorySupport([string]$object) {
            $symbols = & $dumpbin /nologo /symbols $object
            Assert-BuildStep "Read factory support in $object"
            foreach ($line in $symbols) {
                if ($line -cmatch ' SECT\w+ .*External\s+\| (\S+)') {
                    $symbol = $Matches[1]
                    if ($symbol -cmatch $supportPattern) { $symbol }
                }
            }
        }
        $oldSupport = @(Get-FactorySupport 'original-editoritemfactory.obj')
        $newSupport = @(Get-FactorySupport 'editoritemfactory.obj') + @(Get-FactorySupport 'editoritemfactory_create.obj')
        if ($oldSupport.Count -ne 11 -or (Compare-Object $oldSupport $newSupport -CaseSensitive)) {
            throw 'Factory support method set changed'
        }
        $oldFactory = @(Get-FactoryMethods 'original-editoritemfactory.obj')
        $cppFactory = @(Get-FactoryMethods 'editoritemfactory_create.obj')
        $cppFactory += @(Get-FactoryMethods 'editoritemfactory.obj')
        if ($cppFactory.Count -ne 106 -or $oldFactory.Count -ne 106 -or
            (Compare-Object $oldFactory $cppFactory -CaseSensitive)) {
            throw 'Factory method set changed'
        }
        Write-Host "Matched $($cppFactory.Count) C++ factory methods and $($newSupport.Count) support symbols."
        function Get-WindowMethods([string]$object) {
            $symbols = & $dumpbin /nologo /symbols $object
            Assert-BuildStep "Read window methods in $object"
            foreach ($line in $symbols) {
                if ($line -cmatch ' SECT\w+ .*External\s+\| (\?\w+@CQP2EditorMainWindow@@\S+)') {
                    $symbol = $Matches[1]
                    if ($symbol -cnotmatch '^\?(SetMapFileName|GetViewport|SetPuzzleTitle)@') { $symbol }
                }
            }
        }
        # The headless cube probe instantiates both types, so MSVC emits
        # their full virtual tables without pulling in the game runtime.
        $originalSlots = @(Get-ItemVirtualMethods 'original-puzzlemaker_internal.obj' @('CPuzzleMaker'))
        $originalSlots += @(Get-ItemVirtualMethods 'original-viewport.obj' @('CQP2EditorViewport'))
        $serviceSlots = @(Get-ItemVirtualMethods 'puzzlemaker_internal.obj' @('CPuzzleMaker'))
        if (Compare-Object $originalSlots[0..54] $serviceSlots -SyncWindow 0 -CaseSensitive) {
            throw 'Live editor service virtual table changed'
        }
        $liveSlots = @(Get-ItemVirtualMethods 'viewportstartup.obj' @('CQP2EditorViewport'))
        if (Compare-Object $originalSlots[55..74] $liveSlots -SyncWindow 0 -CaseSensitive) {
            throw 'Live viewport virtual table changed'
        }
        $cppSlots = @(Get-ItemVirtualMethods 'cube_probe.obj' @('CPuzzleMaker','CQP2EditorViewport'))
        if (Compare-Object $originalSlots $cppSlots -SyncWindow 0 -CaseSensitive) {
            throw 'Editor service or viewport virtual table changed'
        }
        Write-Host "Matched all $($cppSlots.Count) service and viewport virtual slots."
        $oldWindow = @(Get-WindowMethods 'original-mainwindow.obj')
        $cppWindow = @(Get-WindowMethods 'mainwindow_state.obj')
        if ($oldWindow.Count -ne 58 -or $cppWindow.Count -ne 58 -or
            (Compare-Object $oldWindow $cppWindow -CaseSensitive)) {
            throw 'Main window method set changed'
        }
        $constructor = '??0CQP2EditorMainWindow@@QAE@PAVQWidget@@@Z'
        foreach ($object in 'original-mainwindow.obj','mainwindow.obj') {
            $symbols = & $dumpbin /nologo /symbols $object
            Assert-BuildStep "Read window constructor in $object"
            if (!($symbols -cmatch (' SECT\w+ .*External\s+\| ' + [regex]::Escape($constructor)))) {
                throw "Missing window constructor in $object"
            }
        }
        Write-Host "Matched the constructor and $($cppWindow.Count) C++ window methods."
        if ($CheckAssembly) {
            # Assemble the historical helpers only for comparison, outside the C++ archive.
            $env:ZIG_GLOBAL_CACHE_DIR = "$work\zig-cache"
            & $Zig cc -target x86-windows-msvc -g0 -Wno-unused-command-line-argument -c -x assembler "$PSScriptRoot\recovered\datamodel.s" -o datamodel.obj
            Assert-BuildStep 'Assemble the data model comparison fixture'
            & python "$PSScriptRoot\tests\compare_assembly.py" viewport puzzlemaker_internal datamodel
            Assert-BuildStep 'Compare recovered x86 code and data'
        }

        foreach ($probe in $probes.Keys) {
            $prefix = if ($probe -eq 'editor') { '' } else { "$probe-" }
            $lines = $probes[$probe]
            foreach ($variant in 'reference','candidate') {
                $library = if ($variant -eq 'reference') { $reference } else { $candidate }
                $name = "$prefix$variant"
                $probeObjects = @("${probe}_probe.obj")
                # The test viewports use the editor camera without pulling the original GL renderer into the mocks.
                if ($probe -in 'item','ui','actions','brushcreation','render_utils') { $probeObjects += 'editorcamera.obj' }
                if ($probe -in 'item','ui','actions','utils') { $probeObjects += 'factory_fixture.obj' }
                if ($probe -eq 'utils') { $probeObjects += 'editorfilebuffer.obj' }
                if ($probe -eq 'ui') { $probeObjects += 'viewport_controls_probe.obj','menu_budget_probe.obj','callback_probe.obj' }
                if ($probe -eq 'puzzlemaker_jpeg') {
                    $probeObjects += "$root\lib\common\jpeglib.lib",$BitmapLibrary,'tier2.lib'
                }
                if ($probe -eq 'item') { $probeObjects += @($itemTests | ForEach-Object { "$_.obj" }) }
                & $linker @linkFlags "/out:$name.exe" "/map:$name.map" @probeObjects $library
                Assert-BuildStep "Link $variant $probe probe"
                & "$work\$name.exe" | Where-Object { $_ -notmatch '^CDynamicFunction:' } |
                    Set-Content "$name.txt" -Encoding ASCII
                Assert-BuildStep "Run $variant $probe probe"
            }
            $expectedPath = "${prefix}reference.txt"
            if ($probe -eq 'ui') {
                & "$PSScriptRoot\tests\expected_palette.ps1" -Trace (Get-Content $expectedPath) |
                    Set-Content ui-expected.txt -Encoding ASCII
                $expectedPath = 'ui-expected.txt'
            }
            $expected = Get-Content $expectedPath
            $actual = Get-Content "${prefix}candidate.txt"
            if ($expected.Count -ne $lines -or (Get-FileHash $expectedPath).Hash -ne (Get-FileHash "${prefix}candidate.txt").Hash) {
                Compare-Object $expected $actual -CaseSensitive -SyncWindow 0 | Select-Object -First 12 | Out-Host
                throw "$probe comparison failed"
            }
            Write-Host "Matched all $lines lines of $probe probe output."
        }
        & $linker @linkFlags /out:frustum.exe frustum_probe.obj $candidate
        Assert-BuildStep 'Link the frustum drawing probe'
        & "$work\frustum.exe"
        Assert-BuildStep 'Verify the 12 frustum edges and depth state'
        # Keep the mock selection renderer isolated from the real viewport and game globals.
        & $linker @linkFlags /out:picking.exe picking_probe.obj editorcamera.obj factory_fixture.obj viewportprojection.obj editorvectors.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the selection buffer probe'
        & "$work\picking.exe"
        Assert-BuildStep 'Verify pick priority, depth, bounds, matrix state and shadow culling'
        & $linker @linkFlags /out:drawing.exe drawing_probe.obj editorcamera.obj viewportdrawing.obj editorvectors.obj intvector.obj
        Assert-BuildStep 'Link the viewport drawing probe'
        & "$work\drawing.exe"
        Assert-BuildStep 'Compare drawing commands, handle picking and selection outlines'
        & $linker @linkFlags /out:scene.exe scene_probe.obj editorcamera.obj viewportscene.obj editorvectors.obj intvector.obj factory_fixture.obj
        Assert-BuildStep 'Link the viewport scene probe'
        & "$work\scene.exe"
        Assert-BuildStep 'Compare model commands, selection colors, highlights and shadows'
        & $linker @linkFlags /out:overlay.exe overlay_probe.obj editorcamera.obj viewportoverlay.obj render_batch.obj editorvectors.obj intvector.obj factory_fixture.obj
        Assert-BuildStep 'Link the viewport overlay probe'
        & "$work\overlay.exe"
        Assert-BuildStep 'Compare voxel profiles, chamber reset, carat meshes, extrusion guides and collisions'
        & $linker @linkFlags /out:shading.exe shading_probe.obj editorcamera.obj viewportshading.obj render_batch.obj editorvectors.obj intvector.obj factory_fixture.obj
        Assert-BuildStep 'Link the viewport shading probe'
        & "$work\shading.exe"
        Assert-BuildStep 'Compare voxel shading and outline geometry'
        & $linker @linkFlags /out:voxels.exe voxels_probe.obj editorcamera.obj viewportvoxels.obj render_batch.obj editorvectors.obj intvector.obj factory_fixture.obj
        Assert-BuildStep 'Link the viewport voxels probe'
        & "$work\voxels.exe"
        Assert-BuildStep 'Compare textured voxel colors, picking, shadows and opaque traversal'
        & $linker @linkFlags /out:editormodel.exe editormodel_probe.obj editormodelsetup.obj editormodelrender.obj
        Assert-BuildStep 'Link the model and pose probe'
        & "$work\editormodel.exe"
        Assert-BuildStep 'Verify model paths, selection draws, bounds and bone setup'
        & $linker @linkFlags /out:editorbackend.exe editorbackend_probe.obj editortexture.obj editormodel.obj editorgraphics.obj editorrenderstate.obj
        Assert-BuildStep 'Link the editor backend probe'
        & "$work\editorbackend.exe"
        Assert-BuildStep 'Verify selection meshes, texture overrides and graphics state'
        & $linker @linkFlags /out:chamber_edit.exe chamber_edit_probe.obj chamberpieces.obj chamberlinks.obj chamberqueries.obj chamberdelete.obj editoritemconnection.obj chamberbounds.obj chamberanchors.obj chambersize.obj chamberextrusion.obj chambercarat.obj chamberfaces.obj chambercopy.obj chamberflood.obj chambervoxels.obj chamberselection.obj chamberportal.obj actions.obj utils.obj factory_fixture.obj editorcamera.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the chamber editing probe'
        & "$work\chamber_edit.exe"
        Assert-BuildStep 'Verify chamber edits, extrusion, resizing, item placement and connections'
        & $linker @linkFlags /out:chamber_init.exe chamber_init_probe.obj chambercollision.obj chamberlayouts.obj chambercache.obj chamberinit.obj chamberstate.obj chambervoxels.obj chamberportal.obj factory_fixture.obj editorcamera.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the chamber initialization probe'
        & "$work\chamber_init.exe"
        Assert-BuildStep 'Verify collision storage, chamber layouts, voxel shading and frame updates'
        & $linker @linkFlags /out:chamber_surface.exe chamber_surface_probe.obj chambernodes.obj chamberprogress.obj chambergenerate.obj chamberneighbors.obj chambercache.obj chambercollision.obj chambervoxels.obj utils.obj editorvectors.obj factory_fixture.obj editoritemconnection.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the chamber surface probe'
        & "$work\chamber_surface.exe"
        Assert-BuildStep 'Verify antline nodes, collision patches, surface links and route costs'
        & $linker @linkFlags /out:chamber_vmf.exe chamber_vmf_probe.obj chambermaterials.obj chamberbrushes.obj chamberlights.obj chamberworld.obj chamberexport.obj chamberfile.obj chamberstate.obj chamberportal.obj chambervoxels.obj factory_fixture.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the chamber VMF probe'
        & "$work\chamber_vmf.exe"
        Assert-BuildStep 'Verify materials, face IDs, world brushes, lights, export limits and VMF writes'
        & $linker @linkFlags /out:editorfilebuffer.exe editorfilebuffer_probe.obj $candidate
        Assert-BuildStep 'Link the editor file buffer probe'
        & "$work\editorfilebuffer.exe"
        Assert-BuildStep 'Check binary file access, stream positions and KeyValues reads'
        & $linker @linkFlags /out:chamber_file.exe chamber_file_probe.obj editorkeyvalues.obj chamberread.obj chamberwrite.obj chamberlifetime.obj chamberstate.obj factory_fixture.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the chamber file probe'
        & "$work\chamber_file.exe"
        Assert-BuildStep 'Verify chamber file round trips and rejected loads'
        & $linker @linkFlags /out:chamber_render.exe chamber_render_probe.obj chambergoo.obj chamberantlines.obj editorvectors.obj factory_fixture.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the chamber render probe'
        & "$work\chamber_render.exe"
        Assert-BuildStep 'Verify goo, picking and antline command traces'
        & $linker @linkFlags /out:chamber.exe chamber_probe.obj chamberstate.obj chambervoxels.obj chamberselection.obj chamberportal.obj factory_fixture.obj editorcamera.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the chamber probe'
        & "$work\chamber.exe"
        Assert-BuildStep 'Verify chamber state, grid, shared faces and selection'
        & $linker @linkFlags /out:editor_lifetime.exe editor_lifetime_probe.obj puzzlemaker_internal.obj stdafx.obj
        Assert-BuildStep 'Link the editor lifetime probe'
        & "$work\editor_lifetime.exe"
        Assert-BuildStep 'Verify service defaults, global initialization and resource cleanup'
        & $linker @linkFlags /out:editoroverlay.exe editoroverlay_probe.obj editoroverlay.obj factory_fixture.obj editorcamera.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the editor overlay probe'
        & "$work\editoroverlay.exe"
        Assert-BuildStep 'Verify snapshot, foreground, text and freeze-frame rendering'
        & $linker @linkFlags /out:editorresources.exe editorresources_probe.obj editorresources.obj editorlevels.obj
        Assert-BuildStep 'Link the editor resource probe'
        & "$work\editorresources.exe"
        Assert-BuildStep 'Verify model, texture and animation handles across level transitions'
        & $linker @linkFlags /out:editorfiles.exe editorfiles_probe.obj editorfiles.obj editormetadata.obj editorsave.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the puzzle file probe'
        & "$work\editorfiles.exe"
        Assert-BuildStep 'Verify puzzle paths, metadata, screenshot requests and save side effects'
        & $linker @linkFlags /out:editorstate.exe editorstate_probe.obj editorstate.obj editorpresentation.obj factory_fixture.obj editorcamera.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the editor state probe'
        & "$work\editorstate.exe"
        Assert-BuildStep 'Verify compile, save, screenshot, visibility, menu and quit behavior'
        & $linker @linkFlags /out:startup.exe startup_probe.obj viewport.obj editorcamera.obj viewportstartup.obj intvector.obj carat.obj
        Assert-BuildStep 'Link the viewport startup probe'
        & "$work\startup.exe"
        Assert-BuildStep 'Verify viewport and camera initialization, resource lookup and picking order'
        & $linker @linkFlags /out:dispatch.exe dispatch_probe.obj editorcamera.obj viewportdispatch.obj editoritemconnection.obj editorvectors.obj intvector.obj factory_fixture.obj
        Assert-BuildStep 'Link the viewport dispatch probe'
        & "$work\dispatch.exe"
        Assert-BuildStep 'Compare handle selection and scene render order'
        & "$work\ui-candidate.exe" -palette > palette-tab.txt
        Assert-BuildStep 'Check localized palette tab dimensions, resize and click bounds'
        & "$work\utils-candidate.exe" -guards > utils-guards.txt
        Assert-BuildStep 'Bound adjacent line searches and reject invalid surface orientations'
        & "$work\reader3ds-candidate.exe" -guards > reader3ds-guards.txt
        Assert-BuildStep 'Reject malformed and unsupported meshes'
        & "$work\puzzlemaker_jpeg-candidate.exe" -guards > jpeg-guards.txt
        Assert-BuildStep 'Detect preview resize and file errors and release render contexts'
        & "$work\vbsp_test-candidate.exe" -guards > vbsp-guards.txt
        Assert-BuildStep 'Reject malformed plane data and stop cyclic instance loads'
        & "$work\actions-candidate.exe" -limits > actions-limits.txt
        Assert-BuildStep 'Check empty extrusion undo and history truncation'
        # Exercise invalid inputs only against the guarded replacement.
        & "$work\save-candidate.exe" -reject > save-rejected.txt
        Assert-BuildStep 'Reject unsupported puzzle versions, invalid grids, overflowing indices and failed backups'
        if (!(Select-String -SimpleMatch 'Rejected six unsafe upgrades' save-rejected.txt -Quiet)) {
            throw 'Missing save rejection results'
        }
    }
    if ($ClientLinkResponse) {
        # Replay the existing SafeSEH client link using isolated outputs.
        $linkText = Get-Content -LiteralPath $ClientLinkResponse -Raw
        if ($linkText -notmatch '(?i)/SAFESEH(\s|$)' -or $linkText -match '(?i)/SAFESEH:NO') {
            throw 'Expected a SafeSEH client link'
        }
        foreach ($pair in @{OUT='dll'; MAP='map'; PDB='pdb'; IMPLIB='lib'}.GetEnumerator()) {
            $option = '/' + $pair.Key + ':'
            $pattern = $option + '"[^"]+"'
            if ($pair.Key -eq 'IMPLIB' -and $linkText -notmatch $option) { continue }
            if ($linkText -notmatch $pattern) { throw "Missing $option" }
            $linkText = $linkText -replace $pattern, ($option + '"' + $work + '\client.' + $pair.Value + '"')
        }
        $pattern = '(?im)^(?:\.\.\\\.\.\\lib\\common\\puzzlemaker_lib\.lib|"[^"]+\\lib\\puzzlemaker_lib\.lib")(?=\r?$)'
        if ([regex]::Matches($linkText, $pattern).Count -ne 1) { throw 'Cannot identify Puzzle Maker input' }
        $linkText = $linkText -replace $pattern, ('"' + $candidate + '"')
        Set-Content client.rsp $linkText -Encoding ASCII
        Set-Location "$root\game\client"
        & $linker "@$work\client.rsp" /LTCG > "$work\client-link.log"
        Get-Content "$work\client-link.log" -Tail 12
        Assert-BuildStep 'Relink client'
        if (Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:datamodel\.obj$' -Quiet) {
            throw 'The assembly comparison fixture reached the client'
        }
        foreach ($name in $names) {
            # The standalone probes call the diagnostic layouts and ambient lighting helpers directly.
            if ($name -in 'chamberlayouts','chamberlights') { continue }
            if (!(Select-String -SimpleMatch "puzzlemaker_lib:$name.obj" "$work\client.map" -Quiet)) {
                throw "No linked symbols for $name"
            }
        }
        $lifetimeMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:puzzlemaker_internal\.obj$'
        foreach ($symbol in '??0CPuzzleMaker@@','??1CPuzzleMaker@@','??_7CPuzzleMaker@@',
            '?g_PuzzleMaker@@3VCPuzzleMaker@@A','?g_pPuzzleMaker@@3PAVIPuzzleMaker@@A') {
            if (!($lifetimeMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked editor service symbol $symbol"
            }
        }
        $serviceMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorservice\.obj$'
        foreach ($method in 'GetMainWindow','UpdateQProcesses','ProcessQtEventQueue','GetKeyboardModifiers',
            'QueueKeyEvent','QueueMouseEvent','OnKeyCodeTyped','OnKeyCodeReleased','OnMousePressed',
            'OnMouseReleased','OnMouseDoublePressed','OnMouseWheeled','OnCursorMoved','EnableInput','Shutdown') {
            if (!($serviceMap | Where-Object { $_.Line.Contains(" ?$method@CPuzzleMaker@@") })) {
                throw "Missing linked C++ editor service method $method"
            }
        }
        if (!($serviceMap | Where-Object { $_.Line.Contains(' ?Process@QEvent@@') })) {
            throw 'Missing linked C++ event dispatch'
        }
        $editorstateMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorstate\.obj$'
        foreach ($method in 'CompilePuzzle','CancelCompile','IsCompiling','GetCurrentCompileProgress',
            'HasUnsavedChanges','HasUncompiledChanges','HasErrors','IsOverLimits',
            'GetPuzzleInfo','GetTagsForCurrentPuzzle','PublishPuzzle_Dev','AutoSave_Dev',
            'UpdateSaveFileVersion','DoAutosave','IsSaving','UpdateScreenshotAsync') {
            if (!($editorstateMap | Where-Object { $_.Line.Contains(" ?$method@CPuzzleMaker@@") })) {
                throw "Missing linked C++ editorstate method $method"
            }
        }
        $editorpresentationMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorpresentation\.obj$'
        foreach ($method in 'Connect','ClientCmd','IsInCoopSession','GetTextSize',
            'FindLocalizedString','PrecacheSounds','PlaySound','RestartSounds',
            'StopSounds','Show','LevelInitPostEntity','GetActive',
            'SetActive','IsVisible','ShouldRenderWorld','CanShowInGameMenu',
            'CanQuitGame','RequestQuitGame','QuitGame') {
            if (!($editorpresentationMap | Where-Object { $_.Line.Contains(" ?$method@CPuzzleMaker@@") })) {
                throw "Missing linked C++ editorpresentation method $method"
            }
        }
        $editorframeMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorframe\.obj$'
        foreach ($method in 'FrameUpdate') {
            if (!($editorframeMap | Where-Object { $_.Line.Contains(" ?$method@CPuzzleMaker@@") })) {
                throw "Missing linked C++ editorframe method $method"
            }
        }
        $editorpassesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorpasses\.obj$'
        foreach ($method in 'RenderPuzzleMaker','RenderPuzzleMakerGlow') {
            if (!($editorpassesMap | Where-Object { $_.Line.Contains(" ?$method@CPuzzleMaker@@") })) {
                throw "Missing linked C++ editorpasses method $method"
            }
        }
        $editorresourcesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorresources\.obj$'
        foreach ($method in 'LoadOpenGLModel','LoadOpenGLTexture','GetOpenGLTexture','GetAnimationInfo') {
            if (!($editorresourcesMap | Where-Object { $_.Line.Contains(" ?$method@CPuzzleMaker@@") })) {
                throw "Missing linked C++ editorresources method $method"
            }
        }
        $editorgraphicsMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorgraphics\.obj$'
        foreach ($symbol in '??0CGLStateScope@@','??1CGLStateScope@@','?glMatrixMode@@',
            '?glPushMatrix@@','?glPopMatrix@@','?glLoadMatrixd@@',
            '?gluPickMatrix@@','?gluPerspective@@','?glOrtho@@') {
            if (!($editorgraphicsMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorgraphics symbol $symbol"
            }
        }
        $editorrenderstateMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorrenderstate\.obj$'
        foreach ($symbol in '?glBegin_RenderState@@','?glClear@@','?glBindTexture@@',
            '?glFogfv@@','?glDepthMask@@','?glRenderMode@@',
            '?glSelectBuffer@@','?glPushName@@','?glPopName@@') {
            if (!($editorrenderstateMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorrenderstate symbol $symbol"
            }
        }
        $editortextureMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editortexture\.obj$'
        foreach ($symbol in '??0CPuzzleTexture@@','??_7CPuzzleTexture@@','?GetMaterial@CPuzzleTexture@@',
            '?LoadTexture@CPuzzleTexture@@') {
            if (!($editortextureMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editortexture symbol $symbol"
            }
        }
        $editormodelMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editormodel\.obj$'
        foreach ($symbol in '?LoadModel@CPuzzleModel@@','?AddQuad@CPuzzleModel@@','?GetSequenceCycleRate@CPuzzleModel@@',
            '?IsSequenceLooping@CPuzzleModel@@') {
            if (!($editormodelMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editormodel symbol $symbol"
            }
        }
        $editorgeometryMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorgeometry\.obj$'
        foreach ($symbol in '?glBegin@@','?glEnd@@','?glVertex3f@@') {
            if (!($editorgeometryMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorgeometry symbol $symbol"
            }
        }
        $editormodelsetupMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editormodelsetup\.obj$'
        foreach ($symbol in '??0CPuzzleModel@@','??_7CPuzzleModel@@6BIClientUnknown@@@','??_7CPuzzleModel@@6BIClientRenderable@@@',
            '?SetupBones@CPuzzleModel@@','?GetRenderBounds@CPuzzleModel@@','?RenderableToWorldTransform@CPuzzleModel@@') {
            if (!($editormodelsetupMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editormodelsetup symbol $symbol"
            }
        }
        $editormodelrenderMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editormodelrender\.obj$'
        foreach ($symbol in '?glCallList@@','?Render@CPuzzleModel@@') {
            if (!($editormodelrenderMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editormodelrender symbol $symbol"
            }
        }
        $editorfilesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorfiles\.obj$'
        foreach ($symbol in '?LoadPuzzle_Dev@CPuzzleMaker@@','?SavePuzzle_Dev@CPuzzleMaker@@','?ExportPuzzle_Dev@CPuzzleMaker@@',
            '?NewPuzzle@CPuzzleMaker@@','?LoadPuzzle@CPuzzleMaker@@') {
            if (!($editorfilesMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorfiles symbol $symbol"
            }
        }
        $editormetadataMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editormetadata\.obj$'
        foreach ($symbol in '?TakeScreenshotAsync@CPuzzleMaker@@','?SetPuzzleInfo@CPuzzleMaker@@') {
            if (!($editormetadataMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editormetadata symbol $symbol"
            }
        }
        $editorsaveMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorsave\.obj$'
        foreach ($symbol in '?SavePuzzle@CPuzzleMaker@@') {
            if (!($editorsaveMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorsave symbol $symbol"
            }
        }
        $editorlevelsMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorlevels\.obj$'
        foreach ($symbol in '?LevelInitPreEntity@CPuzzleMaker@@','?LevelShutdownPostEntity@CPuzzleMaker@@') {
            if (!($editorlevelsMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorlevels symbol $symbol"
            }
        }
        $editorstartupMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorstartup\.obj$'
        foreach ($symbol in '?PostInit@CPuzzleMaker@@','?ApplySchemeSettings@CPuzzleMaker@@') {
            if (!($editorstartupMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorstartup symbol $symbol"
            }
        }
        $editorlightMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorlight\.obj$'
        foreach ($symbol in '?GetDepthShadowState@CPuzzleMaker@@') {
            if (!($editorlightMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorlight symbol $symbol"
            }
        }
        $editoroverlayMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editoroverlay\.obj$'
        foreach ($symbol in '?UpdateSnapshot@CPuzzleMaker@@','?RenderPuzzleMakerUI@CPuzzleMaker@@') {
            if (!($editoroverlayMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editoroverlay symbol $symbol"
            }
        }
        # MSVC inlines construction and Purge in the C++ service. Verify the
        # complete queue API before linking and the retained methods in the DLL.
        $queueSymbols = & $dumpbin /nologo /symbols "$work\editorevents.obj"
        Assert-BuildStep 'Read event queue symbols'
        foreach ($symbol in '??0?$CTSQueue@PAVIQEvent@@','?Purge@?$CTSQueue@PAVIQEvent@@') {
            if (!($queueSymbols -cmatch (' SECT\w+ .*External\s+\| ' + [regex]::Escape($symbol)))) {
                throw "Missing compiled event queue symbol $symbol"
            }
        }
        foreach ($symbol in '??1?$CTSQueue@PAVIQEvent@@','?Pop@?$CTSQueue@PAVIQEvent@@') {
            if (!($lifetimeMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked service queue symbol $symbol"
            }
        }
        $chamberstateMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberstate\.obj$'
        foreach ($symbol in '?MarkAllDirty@CVoxelTestChamber@@','?MarkChamberDirty@CVoxelTestChamber@@','?MarkPreviewDirty@CVoxelTestChamber@@',
            '?SetHasPreviewed@CVoxelTestChamber@@','?GetChamberDirty@CVoxelTestChamber@@','?GetPreviewDirty@CVoxelTestChamber@@',
            '?GetHasPreviewed@CVoxelTestChamber@@','?GetLastCompileTimeMS@CVoxelTestChamber@@','?SetLastCompileTime@CVoxelTestChamber@@',
            '?GetNextExportID@CVoxelTestChamber@@','?GetExportIDForVoxelSurface@CVoxelTestChamber@@') {
            if (!($chamberstateMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberstate symbol $symbol"
            }
        }
        $chambervoxelsMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambervoxels\.obj$'
        foreach ($symbol in '?SetChamberSize@CVoxelTestChamber@@','?IsPositionInBound@CVoxelTestChamber@@','?IsBoxInBound@CVoxelTestChamber@@',
            '?IsSolid@CVoxelTestChamber@@','?IsGoo@CVoxelTestChamber@@','?SetSolid@CVoxelTestChamber@@',
            '?ClearAllGoo@CVoxelTestChamber@@','?HasSurface@CVoxelTestChamber@@','?GetCachedVertexShading@CVoxelTestChamber@@') {
            if (!($chambervoxelsMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambervoxels symbol $symbol"
            }
        }
        $chamberselectionMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberselection\.obj$'
        foreach ($symbol in '?IsInSelection@CVoxelTestChamber@@','?IsInSelectionBoundary@CVoxelTestChamber@@','?IsSelectionAllSolid@CVoxelTestChamber@@',
            '?IsAtCurrentCarat@CVoxelTestChamber@@','?IsSelectingEverything@CVoxelTestChamber@@') {
            if (!($chamberselectionMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberselection symbol $symbol"
            }
        }
        $chamberportalMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberportal\.obj$'
        foreach ($symbol in '?SetPortalable@CVoxelTestChamber@@','?IsPortalableSide@CVoxelTestChamber@@','?GetMaterial@CVoxelTestChamber@@',
            '?PortalabilityFactor@CVoxelTestChamber@@','?SelectionPortalabilityFactor@CVoxelTestChamber@@') {
            if (!($chamberportalMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberportal symbol $symbol"
            }
        }
        $chambercaratMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambercarat\.obj$'
        foreach ($symbol in '?MoveCarat@CVoxelTestChamber@@','?ShiftCarat@CVoxelTestChamber@@','?SetSelectionAllVolume@CVoxelTestChamber@@') {
            if (!($chambercaratMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambercarat symbol $symbol"
            }
        }
        $chamberfacesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberfaces\.obj$'
        foreach ($symbol in '?SetPortalableAction@CVoxelTestChamber@@','?SetSelectionSurfacePortalable@CVoxelTestChamber@@','?SetSelectionVolumePortalable@CVoxelTestChamber@@',
            '?SetSelectionSurfacePortalableInvert@CVoxelTestChamber@@','?SetSelectionVolumePortalableInvert@CVoxelTestChamber@@','?PreservePortalability@CVoxelTestChamber@@') {
            if (!($chamberfacesMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberfaces symbol $symbol"
            }
        }
        $chambercopyMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambercopy\.obj$'
        foreach ($symbol in '?IsSideAllSolid@CVoxelTestChamber@@','?IsValidSolid@CVoxelTestChamber@@','?SetVoxelTo@CVoxelTestChamber@@',
            '?SetSelectionTo@CVoxelTestChamber@@','?CopyVoxel@CVoxelTestChamber@@','?CopyVolume@CVoxelTestChamber@@') {
            if (!($chambercopyMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambercopy symbol $symbol"
            }
        }
        $chamberfloodMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberflood\.obj$'
        foreach ($symbol in '?FloodFillGoo@CVoxelTestChamber@@','?FloodFillSurfaceSelection@CVoxelTestChamber@@') {
            if (!($chamberfloodMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberflood symbol $symbol"
            }
        }
        $chamberboundsMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberbounds\.obj$'
        foreach ($symbol in '?GetVolumePlanes@CVoxelTestChamber@@','?GetCurrentMaxSizeOnAxis@CVoxelTestChamber@@','?CanExpandWorld@CVoxelTestChamber@@',
            '?CanExtrudeVoid@CVoxelTestChamber@@') {
            if (!($chamberboundsMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberbounds symbol $symbol"
            }
        }
        $chamberanchorsMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberanchors\.obj$'
        foreach ($symbol in '?CanExtrudeSolid@CVoxelTestChamber@@','?CanExtrudeVolume@CVoxelTestChamber@@','?MoveItems@CVoxelTestChamber@@') {
            if (!($chamberanchorsMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberanchors symbol $symbol"
            }
        }
        $chambersizeMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambersize\.obj$'
        foreach ($symbol in '?ChangeChamberSize@CVoxelTestChamber@@','?ExpandWorldSize@CVoxelTestChamber@@','?FixUpWorldSize@CVoxelTestChamber@@') {
            if (!($chambersizeMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambersize symbol $symbol"
            }
        }
        $chamberextrusionMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberextrusion\.obj$'
        foreach ($symbol in '?ExtrudeSolid@CVoxelTestChamber@@QAEXA','?ExtrudeSolid@CVoxelTestChamber@@QAE_N','?ExtrudeVoid@CVoxelTestChamber@@QAEXA',
            '?ExtrudeVoid@CVoxelTestChamber@@QAE_N','?ExtrudeVolume@CVoxelTestChamber@@QAEXA','?ExtrudeVolume@CVoxelTestChamber@@QAE_N') {
            if (!($chamberextrusionMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberextrusion symbol $symbol"
            }
        }
        $chamberpiecesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberpieces\.obj$'
        foreach ($symbol in '?MovePiece@CVoxelTestChamber@@','?SetPieceConfigValue@CVoxelTestChamber@@') {
            if (!($chamberpiecesMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberpieces symbol $symbol"
            }
        }
        $chamberlinksMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberlinks\.obj$'
        foreach ($symbol in '?AddConnection@CVoxelTestChamber@@') {
            if (!($chamberlinksMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberlinks symbol $symbol"
            }
        }
        $chamberqueriesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberqueries\.obj$'
        foreach ($symbol in '?ItemEmbedsAtVoxel@CVoxelTestChamber@@','?HasSmallGridItem@CVoxelTestChamber@@','?PieceAcrossFrom@CVoxelTestChamber@@QAEXPBVCEditorItemBase@@ABVIntVector3D@@1PAV3@H_N@Z',
            '?PieceAcrossFrom@CVoxelTestChamber@@QAEXPBVCEditorItemBase@@PAVIntVector3D@@H_N@Z') {
            if (!($chamberqueriesMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberqueries symbol $symbol"
            }
        }
        $chamberdeleteMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberdelete\.obj$'
        foreach ($symbol in '?SelectionItemCount@CVoxelTestChamber@@','?OnDoubleClicked@CVoxelTestChamber@@','?DeleteSelection@CVoxelTestChamber@@') {
            if (!($chamberdeleteMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberdelete symbol $symbol"
            }
        }
        $chambercollisionMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambercollision\.obj$'
        foreach ($symbol in '?AddCollisionEntry@CVoxelTestChamber@@','?ClearAllCollisioEntries@CVoxelTestChamber@@') {
            if (!($chambercollisionMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambercollision symbol $symbol"
            }
        }
        $chambercacheMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambercache\.obj$'
        foreach ($symbol in '?UpdateVoxelCachedData@CVoxelTestChamber@@','?AntLineNeedsUpdate@CVoxelTestChamber@@','?FrameUpdate@CVoxelTestChamber@@') {
            if (!($chambercacheMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambercache symbol $symbol"
            }
        }
        $chamberinitMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberinit\.obj$'
        foreach ($symbol in '?InitializeEmpty@CVoxelTestChamber@@','?InitializeDefaultChamber@CVoxelTestChamber@@','?NewChamber@CVoxelTestChamber@@') {
            if (!($chamberinitMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberinit symbol $symbol"
            }
        }
        $chambernodesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambernodes\.obj$'
        foreach ($symbol in '?GetAntLineNode@CVoxelTestChamber@@','?IsValidAntLineNode@CVoxelTestChamber@@','?IsValidAntLinePosition@CVoxelTestChamber@@') {
            if (!($chambernodesMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambernodes symbol $symbol"
            }
        }
        $chamberprogressMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberprogress\.obj$'
        foreach ($symbol in '?CanUpdateAntLine@CVoxelTestChamber@@','?ResetAntLineTempData@CVoxelTestChamber@@',
            '?g_antLineLastUpdateTime@@3NA','?g_antLineStartUpdateTime@@3NA') {
            if (!($chamberprogressMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberprogress symbol $symbol"
            }
        }
        $chambergenerateMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambergenerate\.obj$'
        foreach ($symbol in '?GenerateSurfaces@CVoxelTestChamber@@') {
            if (!($chambergenerateMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambergenerate symbol $symbol"
            }
        }
        $chamberneighborsMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberneighbors\.obj$'
        foreach ($symbol in '?NeighboringSurfaces@CVoxelTestChamber@@') {
            if (!($chamberneighborsMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberneighbors symbol $symbol"
            }
        }
        $chambermaterialsMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambermaterials\.obj$'
        foreach ($symbol in '?GetSurfaceMaterial@CVoxelTestChamber@@','?AddAdditionalFace@CVoxelTestChamber@@','?GetAllFaceIDsForSurface@CVoxelTestChamber@@') {
            if (!($chambermaterialsMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambermaterials symbol $symbol"
            }
        }
        $chamberbrushesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberbrushes\.obj$'
        foreach ($symbol in '?VMFFace@CVoxelTestChamber@@','?VMFSolid@CVoxelTestChamber@@') {
            if (!($chamberbrushesMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberbrushes symbol $symbol"
            }
        }
        $chamberworldMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberworld\.obj$'
        foreach ($symbol in '?VMFWorld@CVoxelTestChamber@@') {
            if (!($chamberworldMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberworld symbol $symbol"
            }
        }
        $chamberexportMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberexport\.obj$'
        foreach ($symbol in '?GetVMFExportString@CVoxelTestChamber@@','?UpdateCachedExportLimit@CVoxelTestChamber@@') {
            if (!($chamberexportMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberexport symbol $symbol"
            }
        }
        $chamberfileMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberfile\.obj$'
        foreach ($symbol in '?ExportVMFFile@CVoxelTestChamber@@') {
            if (!($chamberfileMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberfile symbol $symbol"
            }
        }
        $chamberlifetimeMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberlifetime\.obj$'
        foreach ($symbol in '?BroadcastModifiedStatusChanged@CVoxelTestChamber@@','??0CVoxelTestChamber@@') {
            if (!($chamberlifetimeMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberlifetime symbol $symbol"
            }
        }
        $chamberwriteMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberwrite\.obj$'
        foreach ($symbol in '?WriteP2CFile@CVoxelTestChamber@@') {
            if (!($chamberwriteMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberwrite symbol $symbol"
            }
        }
        $chamberreadMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberread\.obj$'
        foreach ($symbol in '?ReadP2CFile@CVoxelTestChamber@@') {
            if (!($chamberreadMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberread symbol $symbol"
            }
        }
        $chambergooMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chambergoo\.obj$'
        foreach ($symbol in '?RenderGooSurfaces@CVoxelTestChamber@@') {
            if (!($chambergooMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chambergoo symbol $symbol"
            }
        }
        $chamberantlinesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:chamberantlines\.obj$'
        foreach ($symbol in '?RenderAntLineMap@CVoxelTestChamber@@') {
            if (!($chamberantlinesMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ chamberantlines symbol $symbol"
            }
        }
        $editorfilebufferMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorfilebuffer\.obj$'
        foreach ($symbol in '??0QFile@@','??1QFile@@','?open@QFile@@',
            '?close@QFile@@') {
            if (!($editorfilebufferMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorfilebuffer symbol $symbol"
            }
        }
        $editorkeyvaluesMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorkeyvalues\.obj$'
        foreach ($symbol in '?LoadFromFile@CKeyValues@@','?SaveToFile@CKeyValues@@') {
            if (!($editorkeyvaluesMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ editorkeyvalues symbol $symbol"
            }
        }
        $eventMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorevents\.obj$'
        foreach ($symbol in '??0QEvent@@','??0QKeyEvent@@','??0QMouseEvent@@','??0QWheelEvent@@',
            '??0QContextMenuEvent@@','?IsReady@QEvent@@') {
            if (!($eventMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ event symbol $symbol"
            }
        }
        $widgetMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorwidgets\.obj$'
        foreach ($symbol in '?SetMouseCursor@CPuzzleMaker@@','?setOverrideCursor@QApplication@@',
            '?restoreOverrideCursor@QApplication@@','?Stack@QApplication@@') {
            if (!($widgetMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ widget symbol $symbol"
            }
        }
        $cursorMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportcursors\.obj$'
        foreach ($method in 'InitializeCursors','SetDirectionalCursor','SetExtrudeCursor',
            'NudgeCursorIn','NudgeCursorOut','NudgeCursorUpAlongFloor','NudgeCursorDownAlongFloor',
            'NudgeCursorZPos','NudgeCursorZNeg') {
            if (!($cursorMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport cursor method $method"
            }
        }
        $viewportMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewport\.obj$'
        foreach ($symbol in '?GetViewport@@','?s_PickingInfo@@','?g_pUIManager@@','?g_nOpState@@','?texturepath@@','?datapath@@') {
            if (!($viewportMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked viewport symbol $symbol"
            }
        }
        $startupMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportinit\.obj$'
        foreach ($symbol in '?initializeGL@CQP2EditorViewport@@','?resizeGL@CQP2EditorViewport@@',
            '?LoadOpenGLTexture@CQP2EditorViewport@@','?LoadOpenGLModel@CQP2EditorViewport@@QAEI',
            '?LoadOpenGLModel@CQP2EditorViewport@@QAE?AUModelHandle_t@@','?lighter@QColor@@') {
            if (!($startupMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ viewport startup symbol $symbol"
            }
        }
        if (!(Select-String -Path "$work\client.map" -Pattern ' \?\?0CQP2EditorViewport@@QAE@PAVQWidget@@@Z .*puzzlemaker_lib:viewportstartup\.obj$')) {
            throw 'Unexpected viewport constructor in client'
        }
        $cameraMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportcamera\.obj$'
        foreach ($method in 'FrameUpdate','ViewReset','DragOrbitUpdate','DragPanStart','DragZoomStart',
            'ApplyMainCameraMatrix','ApplyShadowCameraMatrix','GetShadowMapParams','DragPanUpdate','DragZoomUpdate',
            'InitKineticFlick','UpdateAnimatedMotion','Pan','ConstrainPan','NudgeViewUp') {
            if (!($cameraMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport camera method $method"
            }
        }
        $vectorMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editorvectors\.obj$'
        foreach ($symbol in '?dotProduct@QVector3D@@','?length@QVector3D@@','?length@QVector2D@@') {
            if (!($vectorMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ vector symbol $symbol"
            }
        }
        $dispatchMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportdispatch\.obj$'
        foreach ($method in 'DrawHandles','Draw3DScene') {
            if (!($dispatchMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport dispatch method $method"
            }
        }
        $voxelsMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportvoxels\.obj$'
        foreach ($method in 'DrawTexturedSquareXYShaded','DrawOpaqueVoxels') {
            if (!($voxelsMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport voxels method $method"
            }
        }
        $shadingMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportshading\.obj$'
        foreach ($method in 'VertexShading','DrawOutline') {
            if (!($shadingMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport shading method $method"
            }
        }
        $overlayMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportoverlay\.obj$'
        foreach ($method in 'ResetTestChamber','DrawVoxelDecorators','DrawCaratSelectionMesh','DrawCaratVolume',
                 'DrawCaratSurface','DrawExtrusionHint','DrawExtrusionCollisionHint') {
            if (!($overlayMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport overlay method $method"
            }
        }
        $sceneMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportscene\.obj$'
        foreach ($method in 'DrawDisplayListModel','DrawDisplayListModelScreenSpace','SetSurfaceColor','DrawFaceHighlight',
            'DrawDropShadowsSoft') {
            if (!($sceneMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport scene method $method"
            }
        }
        $drawingMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportdrawing\.obj$'
        foreach ($method in 'Draw2DQuadFilled','Draw2DTriangleFilled','Draw2DTexturedQuad',
            'Draw2DLine','Draw2DBoxOutline','Draw2DLineThickAxisAligned','Draw2DBackdropRadial',
            'DrawHandleSelection4Way','DrawHandleSelection5Way','DrawHandleSelection6Way','DrawHandleSelection36Way',
            'DrawBackfaceOutline','DrawBackfaceSelection','DrawSelectionResizeHandles') {
            if (!($drawingMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport drawing method $method"
            }
        }
        $renderMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportrender\.obj$'
        foreach ($method in 'StartRenderPass','EnableFog','DrawBackground','DrawForeground') {
            if (!($renderMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport render method $method"
            }
        }
        $keyboardMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportkeyboard\.obj$'
        foreach ($method in 'keyPressEvent','keyReleaseEvent','ExecuteKeyAction') {
            if (!($keyboardMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport keyboard method $method"
            }
        }
        # The optimizer can inline CreateConnectionPickTargetEnd into MousePressLMB.
        # compare_assembly.py checks the full method set in the object before linking.
        $mouseMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportmouse\.obj$'
        foreach ($method in 'mouseMoveEvent','mousePressEvent','mouseReleaseEvent','mouseDoubleClickEvent','MousePressMMB','MousePressRMB','MouseReleaseMMB',
            'MousePressLMB','MouseReleaseLMB',
            'ConnectSelectedTo','IsItemBeingCreated','StartItemDragCreation',
            'CancelPendingActions','CancelCurrentAction','KeyAction_OpenContextMenu','MouseReleaseRMB',
            'wheelEvent') {
            if (!($mouseMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport mouse method $method"
            }
        }
        $selectionMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportselection\.obj$'
        foreach ($method in 'ClearSelection','SelectionSolid','SelectionVoid','SetSelectionPortalableToggle',
            'Hover','CanDragExtrude','GetHoveringItem','ShouldDrawCarat',
            'DragExtrudeHandleStart','DragExtrudeHandle','DragResizeHandleStart','DragResizeHandle') {
            if (!($selectionMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport selection method $method"
            }
        }
        $projectionMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:viewportprojection\.obj$'
        foreach ($method in 'ProjectPointToScreen','ComputePixelWidthAtPoint','GetMouseOnPlaneModelSpace',
            'ProjectMousePointToWorld','GetPickingInfo','GetFaceIDAtPosition','GetFaceIDAtPositionUpdateCarat','IsSurfaceVisible') {
            if (!($projectionMap | Where-Object { $_.Line.Contains(" ?$method@CQP2EditorViewport@@") })) {
                throw "Missing linked C++ viewport projection method $method"
            }
        }
        $transformMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:cameratransform\.obj$'
        # The material controls library defines a different Camera_t with the same decorated name.
        if (!(Select-String -Path "$work\client.map" -Pattern ' \?\?0Camera_t@@QAE@HH@Z .*puzzlemaker_lib:editorcamera\.obj$')) {
            throw 'Unexpected Puzzle Maker camera constructor in the linked client'
        }
        foreach ($symbol in '?Update@Camera_t@@QAEXXZ','??4QMatrix4x4@@') {
            if (!($transformMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ camera transform symbol $symbol"
            }
        }
        $windowMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:mainwindow\.obj$'
        foreach ($symbol in '??0CQP2EditorMainWindow@@','?GetMainWindow@@','??1CVoxelTestChamber@@',
            '?g_TestChamber@@','?g_ItemManager@@','?g_flCurTime@@','?g_flDeltaTime@@','?g_bIsDevPreview@@',
            '?PORTAL2_INSTALL_FOLDER@@','?PORTAL2_MOD_FOLDER@@','?SetFull3DOutlineEnabled@CQP2EditorViewport@@',
            '?SetShouldDrawCaratSolidHint@CQP2EditorViewport@@','?SetShouldDrawItemsDebugInfo@CQP2EditorViewport@@',
            '?SetDiagonalNudgingEnabled@CQP2EditorViewport@@','?SetNudgeScreenSpaceEnabled@CQP2EditorViewport@@',
            '?GetZoomToMouseMode@CQP2EditorViewport@@','?SetZoomToMouseMode@CQP2EditorViewport@@',
            '?OutlineWipeSpeedChanged@CQP2EditorViewport@@','?SetShouldDrawSelectionMeshes@CQP2EditorViewport@@',
            '??0QFileInfo@@','??1QFileInfo@@','?completeBaseName@QFileInfo@@',
            '?DrainPipes@QProcess@@','?state@QProcess@@','?close@QProcess@@',
            '?start@QProcess@@','?readAllStandardOutput@QProcess@@','?exists@QFile@@','?remove@QFile@@',
            '?mkpath@QDir@@','?absolutePath@QDir@@','?currentPath@QDir@@','?warning@QMessageBox@@') {
            if (!($windowMap | Where-Object { $_.Line.Contains(" $symbol") })) {
                throw "Missing linked C++ main window symbol $symbol"
            }
        }
        foreach ($method in 'UpdateMainTimer','CanPlaySounds','ShouldShowBudgetNumbers','IsBudgetBarEnabled',
            'GetCurrentCompileProgress','NewChamber','GetPuzzlePath','DestroyProcess','CreateProcess',
            'CheckForAutoSave','ClearAutoSaveFlag','CopyFileTo','GetExportFileName','OpenChamber','SaveChamber',
            'ReadOptionsFromRegistryAndApply','ExportFileToVMF','CompileMapVis','CompileMapLight',
            'CopyToGameMaps','CompileFinished','ExportAndCompileMap','closeEvent') {
            if (!(Select-String -Path "$work\client.map" -Pattern "\?$method@CQP2EditorMainWindow@@.*puzzlemaker_lib:mainwindow_state\.obj$" -Quiet)) {
                throw "Missing linked C++ main window method $method"
            }
        }
        $factoryMap = Select-String -Path "$work\client.map" -Pattern '\?\w+@CEditorItemFactory@@.*puzzlemaker_lib:editoritemfactory_create\.obj$'
        foreach ($method in 'Init','SetUpItemCreationFunctions','CreateItemFromItemIndex','CreateItemFromPalette','FrameUpdate',
            'MarkItemDeleted','MarkItemNotDeleted','DeleteItem','CreateConnection','DeleteConnection',
            'MarkConnectionDeleted','MarkConnectionNotDeleted','CopyItem','SelectItemsInCarat',
            'DoesItemIntersectWithOtherItems','AllItemsValid','LoadItemData','LoadRenderableModels',
            'SetRenderInfoForItemData','GetModelHandleFromIndex','GetRenderableData',
            'ReadDataFromKeyValues','WriteDataToKeyValues','ExportItemsToVMF','CreateGooTriggers','AddIndicatorItems') {
            if (!($factoryMap | Where-Object { $_.Line -cmatch "\?$method@CEditorItemFactory@@" })) {
                throw "Factory method $method did not link from the C++ implementation"
            }
        }
        $supportMap = Select-String -Path "$work\client.map" -Pattern 'puzzlemaker_lib:editoritemfactory\.obj$'
        foreach ($method in '??0CEditorItemFactory@@','??1CEditorItemFactory@@','?DepthTest@@','?IsValidPosition@ItemTransformedOffsetConnectionPoints_t@',
            '?MarkEntireSurface@OccupiedVoxel@','?MarkEntirePosition@OccupiedVoxel@','?MarkSlice@OccupiedVoxel@','?MarkPartialSlice@OccupiedVoxel@') {
            if (!($supportMap | Where-Object { $_.Line.Contains($method) })) {
                throw "Factory support symbol $method did not link"
            }
        }
        # ReAnchorOntoBarrier can be inlined into the OnWorldChanged virtual method.
        foreach ($method in 'Validate','GetProperties','SetPropertyValue','IsValid','GetModel','SetAngles','OnUpdate','AddInput',
            'SetValidPos','FindNearestBarrier','OnWorldChanged','TransformCollisionVoxelStandard','RecomputeCollisionVoxels',
            'Initialize','ConnectItemToConnectionPoint','RecomputeConnectionPoints',
            'SetConfig','SetAnimation','QueueAnimation','QueueNextAnimation','UpdateAnimations','CopyItemData',
            'ExportOverlays','ExportWorldSolidsForItem','GetRenderColor','RenderBackFacingSurfaceHint',
            'Render','RenderOpaque','RenderEmbeddingVoxels','RenderCollision','RenderDebugInfo') {
            if (!(Select-String -Path "$work\client.map" -Pattern "\?$method@CEditorItemBase@@.*puzzlemaker_lib:editoritembase\.obj$" -Quiet)) {
                throw "Item base method $method did not link from the rebuilt source"
            }
        }
        Get-FileHash "$work\client.dll"
    }
}
finally {
    Pop-Location
    $env:ZIG_GLOBAL_CACHE_DIR = $oldZigCache
    $env:INCLUDE = $oldInclude
    $env:LIB = $oldLib
}
