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
    'FLOW reset=1 zoom=1 drag=1 nudge=1'
    'FLOW frame=1 angles=28.728,27.185 distance=40.084 pivot=3.645,3.051,1.768 limits=9.983,8.808'
    'FLOW gated=1 routes=EKkMWWPDRCL payload=1 moves=1 wheels=2 closes=1 empty=1'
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
Write-Host 'Matched eighteen editor service results including camera transforms, shadows, motion and input dispatch.'
