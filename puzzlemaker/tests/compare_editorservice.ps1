param( [Parameter(Mandatory)][string]$Results )
$ErrorActionPreference = 'Stop'

# These are the ordered results from the Win32 editor before the C++ ports.
# Requiring the actual values also catches identical failures in both clients.
$expected = @(
    'SERVICE running=1 finished=1 output=1 cleanup=1'
    'SERVICE canceled=1 merged=1'
    'SERVICE metadata=1 names=1 times=1 id=1'
    'SERVICE viewport=1 path=1 bare=1'
    'FLOW pending=1 cascade=1 failure=1 cleaned=1 publish=1'
    'FLOW deferred=1 order=213 empty=1'
    'FLOW gated=1 keys=94 hash=5bc6de0d payload=1'
    'FLOW mouse=4 payload=1'
    'FLOW points=1 ready=1 key=1 buttons=1 wheel=1 menu=1'
    'FLOW mapped=1 nested=1 helpers=1 loaded=31 directions=40 extrude=1'
    'FLOW ui=1 resize=1 grids=1 grips=12 models=91/91 reuse=1'
    'FLOW channels=1 lighter=1 alpha=1'
    'FLOW planar=1 vectors=1'
    'FLOW matrix=1 singular=1 planes=1 eye=11.407,-15.040,12.452 sides=-14.117,-10.596,-6.681,-10.202'
    'FLOW shadow=1 eye=-6.965,5.965,32.189 fov=31.000 clip=15.000,60.000'
    'FLOW projection=1 parallel=1 plane=2.354,3.000,5.179 drag=2.354,3.000,5.179 distance=0.354'
    'FLOW surfaces=208 visibility=081ced1b'
    'FLOW face=2 hit=5.239,5.992,0.558 miss=-1.000,-1.000,-1.000'
    'FLOW cursor=1800 bounds=40d88fa5'
    'FLOW reset=1 zoom=1 drag=1 nudge=1'
    'FLOW frame=1 angles=28.728,27.185 distance=40.084 pivot=3.645,3.051,1.768 limits=9.983,8.808'
    'FLOW gated=1 routes=EKkMWWPDRCL payload=1 moves=1 wheels=2 closes=1 empty=1'
    'FLOW modifiers=1 drag_start=1'
    'FLOW hover=1 gates=3adcaf27'
    'FLOW threshold=1 axes=bd277ab3 resize=a0587037'
    'FLOW empty=1 filled=1 reverse=1 portalable=1 cleared=1'
    'FLOW mouse_routes=LlRrRrMmMmMmMm focus=1 press=1'
    'FLOW mouse_orbit=1 mouse_pan=1'
    'FLOW pick=2 anchored=1 throttle=1 cell=5,5,0 side=4'
    'FLOW double_click=1 suppress_move=1'
    'FLOW wheel_gates=1 limits=1 targets=d9 distance=18.4391 pivot=4.1468,3.0000,2.0550'
    'FLOW click_select=1 extend=1 history=2'
    'FLOW click_left=4 right=6 menu=1 flick=1'
    'FLOW click_restore=1 commit=1 extrude=1 preview=1'
    'FLOW key_steps=36000 bounds=4940c0d7'
    'FLOW key_camera=1 display=1 space=1'
    'FLOW key_surfaces=1 select_all=1 cancel=1'
    'FLOW key_copy=1 repeat=1 stamp=1 duplicate=1 replay=1'
    'FLOW render_geometry=1 cameras=1 reset=1 shadows=1'
    'FLOW render_obscured=1 overlay=1'
    'FLOW placement_preview=1 locked=1 occupied=1 replay=1'
    'FLOW placement_drag=1 created=1 moved=1 committed=1'
    'FLOW placement_linked=1 handle=1'
)
foreach ($variant in 'reference','candidate') {
    $rows = @(Get-Content -LiteralPath (Join-Path $Results "$variant.log") | ForEach-Object {
        if ($_ -cmatch 'LINKED_((?:SERVICE|FLOW) .+)$') { $Matches[1].Trim() }
    })
    if ($rows.Count -ne $expected.Count -or
        (Compare-Object $expected $rows -SyncWindow 0 -CaseSensitive)) {
        throw "$variant editor service results changed or missing. Found $($rows -join ', ')"
    }
}
Write-Host 'Matched 43 editor service results including keyboard shortcuts, render passes and palette placement.'
