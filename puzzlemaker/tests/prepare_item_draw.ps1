# Make a separate link input for the isolated item drawing comparison.
# Only the two unresolved viewport method names change. Both method bodies,
# both archives and the objects used to build the normal client stay intact.
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][ValidateSet('reference','candidate')][string]$Variant
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $BuildDirectory).Path
$name = if ($Variant -eq 'reference') { 'original-editoritembase.obj' } else { 'editoritembase.obj' }
$bytes = [IO.File]::ReadAllBytes((Join-Path $root $name))
if ([BitConverter]::ToUInt16($bytes,0) -ne 0x14c) { throw 'Expected a Win32 COFF object' }
$table = [BitConverter]::ToUInt32($bytes,8)
$count = [BitConverter]::ToUInt32($bytes,12)
$strings = $table + 18 * $count
$ascii = [Text.Encoding]::ASCII
$found = @()
for ($i=0; $i -lt $count; ++$i) {
    $symbol = $table + 18 * $i
    $i += $bytes[$symbol+17] # skip auxiliary records
    if ($bytes[$symbol+16] -ne 2 -or [BitConverter]::ToUInt16($bytes,$symbol+12) -ne 0 -or
        [BitConverter]::ToUInt32($bytes,$symbol) -ne 0) { continue }
    $start = $strings + [BitConverter]::ToUInt32($bytes,$symbol+4)
    $end = [Array]::IndexOf($bytes,[byte]0,[int]$start)
    $method = $ascii.GetString($bytes,$start,$end-$start)
    if ($method -cmatch '^\?Draw(DisplayListModel|BackfaceOutline)@CQP2EditorViewport@@') {
        $found += $Matches[1]
        $ascii.GetBytes('Test').CopyTo($bytes,$start+1)
    }
}
if (($found | Sort-Object) -join ',' -cne 'BackfaceOutline,DisplayListModel') {
    throw 'Expected the two item drawing dependencies'
}
[IO.File]::WriteAllBytes((Join-Path $root "draw-$Variant.obj"),$bytes)
