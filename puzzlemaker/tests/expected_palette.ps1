# The supplied editor uses a fixed tab. Account for the new label, border
# and hit coordinates only, leaving the rest of the UI trace unchanged.
param([string[]]$Trace)
$changes = @{}
$text = '7 ff000000 0054006500720075006700202190' # 56-pixel test label
foreach ($layout in @(
    # left, top, grid right, cell size, tab width, label left
    @(16, 38, 190, 40, 72, 24),
    @(19, 78, 273, 60, 72, 27),
    @(26, 138, 400, 90, 95, 45),
    @(54, 318, 788, 180, 185, 118)
)) {
    $x,$y,$gridRight,$cell,$width,$labelX = $layout
    $oldRight = $x + 5 + $cell
    $right = $x + $width
    $bottom = $y + 26
    $oldLabelX = $x + $cell / 2 - 28
    $changes["hit palette $x $y 0 0 0 1"] = "hit palette $x $y 0 1 1 1"
    $changes["draw $oldLabelX $($y+4) $text"] = "draw $labelX $($y+4) $text"
    if ($right -eq $oldRight) { continue }
    $changes["fill $($x+5) $y $cell 26 c4ffffff"] = "fill $($x+5) $y $($width-5) 26 c4ffffff"
    $changes["line $($x+4) $y $oldRight $y c8000000"] = "line $($x+4) $y $right $y c8000000"
    $changes["line $oldRight $y $oldRight $bottom c8000000"] = "line $right $y $right $bottom c8000000"
    $changes["line $oldRight $bottom $gridRight $bottom c8000000"] = "line $right $bottom $gridRight $bottom c8000000"
}
$changed = 0
foreach ($line in $Trace) {
    if ($changes.ContainsKey($line)) {
        $changes[$line]
        ++$changed
    } else {
        $line
    }
}
if ($changed -ne 112) { throw "Unexpected palette trace ($changed lines)" }
