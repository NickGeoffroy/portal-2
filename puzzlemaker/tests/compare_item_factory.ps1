# Run on an isolated test directory with the two editor console logs.
param([Parameter(Mandatory=$true)][string]$Results)
$ErrorActionPreference = 'Stop'
$reference = @(Get-Content -LiteralPath (Join-Path $Results 'reference.log') | Where-Object { $_ -match 'LINKED_FACTORY ' })
$candidate = @(Get-Content -LiteralPath (Join-Path $Results 'candidate.log') | Where-Object { $_ -match 'LINKED_FACTORY ' })
$expected = @{ counts = 1; creator = 30; property = 44; connection = 9; sound = 22; data = 42; item = 10; link = 5 }
foreach ($key in $expected.Keys) {
    $rows = @($candidate | Where-Object { $_ -match "LINKED_FACTORY $key " })
    "$key $($rows.Count)"
    if ($rows.Count -ne $expected[$key]) { throw "Missing $key results" }
}
if ((Compare-Object $reference $candidate -SyncWindow 0 -CaseSensitive)) {
    Compare-Object $reference $candidate -SyncWindow 0 -CaseSensitive | Select-Object -First 12 | Format-List
    throw 'Factory results changed'
}
"Matched $($candidate.Count) factory rows"

$expectedPlacement = 'LINKED_CREATION added=1 type=ITEM_BUTTON_FLOOR subtype=1 value=1 dropped=0 pos=1 angles=1 lookup=1'
foreach ($variant in 'reference','candidate') {
    $placement = @(Get-Content -LiteralPath (Join-Path $Results "$variant.log") | Where-Object { $_ -match 'LINKED_CREATION ' })
    if ($placement.Count -ne 1 -or !$placement[0].Trim().EndsWith($expectedPlacement)) {
        throw "Unexpected palette placement for $variant"
    }
}
Write-Host 'Matched floor button palette placement.'

$active = 'items=0,0 links=0,0 flags=0,0 present=1,1 endpoints=1,1'
$removed = 'items=-1,1 links=-1,1 flags=1,1 present=0,0 endpoints=0,0'
$expectedLifecycle = @(
    "initial $active"
    "delete $removed"
    "undo $active"
    "redo $removed"
    "restore $active"
    'repeat=1,0,1,0 tail=1,1'
    'move lines=1,1 cancel=1,1'
    'expired-line counts=0,0 endpoints=1,0'
    'expired-item counts=0,0 gone=1'
    'pair plain=1 connected=1'
    'disable enabled=0 marked=0 active=1 linked=1'
    'enable enabled=1 marked=0 active=1 linked=1'
    'disable-again enabled=0 marked=0 active=1 linked=1'
    'active-delete counts=0,0 endpoints=0,0'
    'by-cell removed=1 gone=1'
)
foreach ($variant in 'reference','candidate') {
    $actual = @(Get-Content -LiteralPath (Join-Path $Results "$variant.log") | ForEach-Object {
        if ($_ -cmatch 'LINKED_LIFECYCLE (.+)$') { $Matches[1].Trim() }
    })
    if ($actual.Count -ne $expectedLifecycle.Count) { throw "$variant recorded $($actual.Count) lifecycle results" }
    for ($i = 0; $i -lt $expectedLifecycle.Count; ++$i) {
        if ($actual[$i] -cne $expectedLifecycle[$i]) {
            throw "$variant expected '$($expectedLifecycle[$i])' but recorded '$($actual[$i])'"
        }
    }
}
Write-Host "Matched all $($expectedLifecycle.Count) item and connection lifecycle checks."

$expectedPlacementRows = @(
    'collision self=0 hit=1 mask=0 embedded=1 separate=0 overlap=1'
    'anchors filtered=1 total=2 order=0,1'
    'single states=2,0 selected=1,0'
    'drag states=2,0 selected=1,0'
    'locked-drag states=2,0 selected=1,0'
    'group states=3,3 selected=0,0'
    'back states=0,0 selected=0,0'
    'locked-item states=0,2 selected=0,1'
    'clear states=0,0 selected=0,0'
    'sorted count=2 indices=1,0'
    'validation valid=1 invalid=0 creating=0 repaired=1 removed=1'
    'copy unique=1 pos=1 angles=1 timer=6 dropped=0'
    'replay gone=1 restored=1'
    'pair complete=1 own=1 linked=1'
    'paint before=0 after=1'
)
foreach ($variant in 'reference','candidate') {
    $log = Get-Content -LiteralPath (Join-Path $Results "$variant.log")
    $actual = @($log | ForEach-Object {
        if ($_ -cmatch 'LINKED_PLACEMENT (.+)$') { $Matches[1].Trim() }
    })
    if ($actual.Count -ne $expectedPlacementRows.Count) { throw "$variant recorded $($actual.Count) placement results" }
    for ($i = 0; $i -lt $expectedPlacementRows.Count; ++$i) {
        if ($actual[$i] -cne $expectedPlacementRows[$i]) {
            throw "$variant expected '$($expectedPlacementRows[$i])' but recorded '$($actual[$i])'"
        }
    }
    $rejected = @($log | Where-Object { $_ -match 'LINKED_REJECT_COPY ' })
    if ($variant -eq 'candidate') {
        if ($rejected.Count -ne 1 -or $rejected[0] -cnotmatch 'rejected=1 selected=1 items=3 pending=0\s*$') {
            throw "Incomplete copy check failed in $variant"
        }
    } elseif ($rejected.Count) { throw 'Copy rejection test must run only on the candidate' }
}
Write-Host "Matched all $($expectedPlacementRows.Count) placement results and verified incomplete copy rejection."

$assetRows = @{}
foreach ($variant in 'reference','candidate') {
    $log = Get-Content -LiteralPath (Join-Path $Results "$variant.log")
    $assetRows[$variant] = @($log | ForEach-Object {
        if ($_ -cmatch 'LINKED_ASSETS (.+)$') { $Matches[1].Trim() }
    })
    $counts = @{item=42; subtype=48; render=2; summary=1}
    foreach ($key in $counts.Keys) {
        $rows = @($assetRows[$variant] | Where-Object { $_.StartsWith("$key ") })
        if ($rows.Count -ne $counts[$key]) { throw "$variant recorded $($rows.Count) $key asset rows" }
    }
    foreach ($row in $assetRows[$variant]) {
        if ($row.StartsWith('subtype ') -and $row -cnotmatch 'models=[1-9][0-9]* loaded=1$') {
            throw "$variant subtype model check failed for $row"
        }
        if ($row.StartsWith('render ') -and $row -cnotmatch 'loaded=1 found=1 created=1$') {
            throw "$variant renderable check failed for $row"
        }
    }
    if ($assetRows[$variant][-1] -cne 'summary handles=91/91 missing=1') {
        throw "$variant model handle or missing renderable check failed"
    }
}
$diff = Compare-Object $assetRows.reference $assetRows.candidate -SyncWindow 0 -CaseSensitive
if ($diff) {
    $diff | Select-Object -First 12 | Format-List
    throw 'Item or renderable data changed'
}
Write-Host "Matched all $($assetRows.candidate.Count) item and renderable results."

$fileRows = @{}
foreach ($variant in 'reference','candidate') {
    $fileRows[$variant] = @(Get-Content -LiteralPath (Join-Path $Results "$variant.log") | ForEach-Object {
        if ($_ -cmatch 'LINKED_FILE (.+)$') { $Matches[1].Trim() }
    })
    $rows = $fileRows[$variant]
    if ($rows.Count -ne 7 -or
        $rows[0] -cnotmatch '^chamber items=10 links=5 bytes=[1-9]\d* hash=[a-f0-9]{8}$' -or
        $rows[1] -cnotmatch '^empty items=0 links=0 bytes=14 hash=3904cbb3$' -or
        $rows[2] -cnotmatch '^before items=3 links=2 bytes=[1-9]\d* hash=[a-f0-9]{8}$' -or
        $rows[3] -cne $rows[2].Replace('before ', 'after ') -or
        $rows[4] -cne 'restored timer=6 pos=0.25,-0.125,0 yaw=90 standard=1 polarity=1') {
        throw "$variant item save or sparse-index reload failed"
    }
    if ($rows[5] -cne 'goo pass=0 items=1 links=0 budget=6,6,36 hurt=0 dissolve=0 bytes=0 hash=811c9dc5' -or
        $rows[6] -cnotmatch '^goo pass=1 items=1 links=0 budget=6,6,36 hurt=3 dissolve=3 bytes=[1-9]\d* hash=[a-f0-9]{8}$') {
        throw "$variant goo budget, trigger output or temporary item cleanup failed"
    }
}
if (Compare-Object $fileRows.reference $fileRows.candidate -SyncWindow 0 -CaseSensitive) {
    throw 'Saved item data or goo export differs between clients'
}
Write-Host 'Matched all seven chamber save, reload and goo export results.'

$support = @{}
foreach ($variant in 'reference','candidate') {
    $log = Get-Content -LiteralPath (Join-Path $Results "$variant.log")
    $support[$variant] = @($log | ForEach-Object {
        if ($_ -cmatch 'LINKED_SUPPORT (.+)$') { $Matches[1].Trim() }
    })
    $rows = $support[$variant]
    if ($rows.Count -ne 12 -or $rows[0] -cne 'defaults=44 flags=1011 lookup=1 subtype=dd536d70') {
        throw "$variant factory defaults or support results missing"
    }
    for ($i = 0; $i -lt 6; ++$i) {
        if ($rows[$i + 1] -cnotmatch "^side=$i counts=16,96 face=[a-f0-9]{8} slice=[a-f0-9]{8} partial=[a-f0-9]{8}$") {
            throw "$variant voxel data missing on side $i"
        }
    }
    for ($i = 0; $i -lt 5; ++$i) {
        if ($rows[$i + 7] -cnotmatch "^depth=$i count=10 hash=[a-f0-9]{8}$") { throw "$variant depth results missing for camera $i" }
    }
    $counts = @{ Entity=48; Brush=388; 'Brush side'=3136 }
    foreach ($kind in $counts.Keys) {
        $message = "$kind count mismatch for LINKED_INSTANCE with -1 from editoritems.txt and $($counts[$kind]) from pm_verify_2112.vmf"
        if (@($log | Where-Object { $_.Trim().EndsWith($message) }).Count -ne 1) {
            throw "$variant instance check failed for $kind"
        }
    }
}
$diff = Compare-Object $support.reference $support.candidate -SyncWindow 0 -CaseSensitive
if ($diff) {
    $diff | Format-List
    throw 'Factory constructor, collision surface or camera sort results changed'
}
Write-Host 'Matched factory defaults, six voxel orientations, five camera positions and three instance counts.'

# The compatibility QFileInfo adds a trailing period for an extensionless name.
$expectedWindow = @(
    'reset=1 file=folder/example.p2c title=example. id=0 modified=10'
    'timer=1 settings=1 convars=111'
    'step=0 running=0 fraction=0.0000000 untouched=1'
    'step=1 running=0 fraction=0.0000000 untouched=1'
    'step=2 running=1 fraction=0.0877193 untouched=1'
    'step=3 running=1 fraction=0.1612903 untouched=1'
    'step=4 running=1 fraction=0.0173010 untouched=1'
    'failure=1 error=7 tool=test step=0 running=0'
)
foreach ($variant in 'reference','candidate') {
    $rows = @(Get-Content -LiteralPath (Join-Path $Results "$variant.log") | ForEach-Object {
        if ($_ -cmatch 'LINKED_WINDOW (.+)$') { $Matches[1].Trim() }
    })
    if ($rows.Count -ne $expectedWindow.Count -or
        (Compare-Object $expectedWindow $rows -SyncWindow 0 -CaseSensitive)) {
        throw "$variant window results changed or missing"
    }
}
Write-Host 'Matched eight main window results for metadata, timing, preferences, progress and failures.'

$expectedFiles = @(
    'defaults=1 folders=1'
    'preview=1 publish=1 export=1'
    'copy=1 missing=1'
    'unnamed=1 manual=1 clean=1 timestamp=1'
    'automatic=1 retained=1 dirty=1'
    'manual_open=1'
    'recovered=1 restored=1'
    'cleared=1 rearmed=1'
    'vmf=1 preview_off=1'
)
foreach ($variant in 'reference','candidate') {
    $rows = @(Get-Content -LiteralPath (Join-Path $Results "$variant.log") | ForEach-Object {
        if ($_ -cmatch 'LINKED_WINDOW_FILE (.+)$') { $Matches[1].Trim() }
    })
    if ($rows.Count -ne $expectedFiles.Count -or
        (Compare-Object $expectedFiles $rows -SyncWindow 0 -CaseSensitive)) {
        throw "$variant window file results changed or missing"
    }
}
Write-Host 'Matched nine main window file results including save, recovery, cleanup and VMF export.'

$expectedCompile = @(
    'vbsp=1 step=2 preview=1 recovery=1 map=1'
    'vvis=1 step=3 released=1'
    'vrad=1 step=4 released=1'
    'error=8 tool=VRAD step=0 stopped=1 retained=1'
    'canceled=1 step=0 stopped=1'
    'timed=1 cleanup=1'
    'publish_args=1 released=1'
    'close=1 calls=4'
)
foreach ($variant in 'reference','candidate') {
    $rows = @(Get-Content -LiteralPath (Join-Path $Results "$variant.log") | ForEach-Object {
        if ($_ -cmatch 'LINKED_COMPILE (.+)$') { $Matches[1].Trim() }
    })
    if ($rows.Count -ne $expectedCompile.Count -or
        (Compare-Object $expectedCompile $rows -SyncWindow 0 -CaseSensitive)) {
        throw "$variant window compilation results changed or missing"
    }
}
Write-Host 'Matched eight compiler, cancellation, publishing argument and close results.'
