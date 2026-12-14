[CmdletBinding(DefaultParameterSetName='Candidate')]
param(
    [Parameter(Mandatory)][string]$Preview,
    [string]$GameRoot = 'C:\Portal2',
    [Parameter(ParameterSetName='Steam')][switch]$UseSteamPhysics,
    [Parameter(ParameterSetName='Candidate')][string]$PhysicsDll,
    [string]$SteamGameRoot = (Join-Path ${env:ProgramFiles(x86)} 'Steam\steamapps\common\Portal 2'),
    [ValidateRange(1,3600)][int]$TimeoutSeconds = 180
)

# Work on a private copy. Keep the executable directory separate from the
# game so testing a different physics DLL never replaces the runtime DLL.
$ErrorActionPreference = 'Stop'
$source = Get-Item -LiteralPath $Preview
if ($source.Extension -ne '.vmf' -or $source.PSIsContainer) { throw 'Expected an exported VMF file' }
$game = (Resolve-Path -LiteralPath $GameRoot).Path
$mod = Join-Path $game 'portal2'
$tools = Join-Path $game 'bin'
$instances = Join-Path $game 'sdk_content\maps\instances'
$physics = Join-Path $tools 'vphysics.dll'
if ($UseSteamPhysics) { $physics = Join-Path $SteamGameRoot 'bin\vphysics.dll' }
if ($PhysicsDll) { $physics = (Resolve-Path -LiteralPath $PhysicsDll).Path }
foreach ($inputPath in $instances,$physics,"$mod\gameinfo.txt") {
    if (!(Test-Path -LiteralPath $inputPath)) { throw "Missing $inputPath" }
}
$work = Join-Path ([IO.Path]::GetTempPath()) "portal2-preview-$([guid]::NewGuid().ToString('N'))"
$bin = Join-Path $work 'bin'
New-Item -ItemType Directory -Path $work,$bin | Out-Null
Write-Host "Compiler output $work"
Get-ChildItem -LiteralPath $tools -File | Where-Object { $_.Name -ne 'vphysics.dll' } |
    Copy-Item -Destination $bin
Copy-Item -LiteralPath $physics -Destination "$bin\vphysics.dll"
Write-Host "Physics $physics $((Get-FileHash -LiteralPath $physics).Hash)"
Copy-Item -LiteralPath $instances -Destination "$work\instances" -Recurse
Copy-Item -LiteralPath $source.FullName -Destination "$work\preview.vmf"

function Invoke-PreviewCompiler([string]$Name, [string[]]$Options) {
    $stdout = "$work\$Name.log"
    $stderr = "$work\$Name.err"
    $arguments = $Options | ForEach-Object { '"' + $_ + '"' }
    $process = Start-Process -FilePath "$bin\$Name.exe" -WorkingDirectory $bin -WindowStyle Hidden `
        -ArgumentList $arguments -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru
    try {
        # Retain the native process handle so Windows PowerShell 5.1 can
        # still read the exit code after a timed wait.
        $null = $process.Handle
        if (!$process.WaitForExit($TimeoutSeconds * 1000)) {
            if (!$process.HasExited) { $process.Kill() }
            $process.WaitForExit()
            throw "$Name timed out after $TimeoutSeconds seconds. See $work\preview.log"
        }
        $process.WaitForExit()
        if ($process.ExitCode -ne 0) { throw "$Name failed with exit code $($process.ExitCode). See $stdout and $stderr" }
        Write-Host "$Name completed"
    } finally {
        $process.Dispose()
    }
}

$previous = $env:VPROJECT
try {
    $env:VPROJECT = $mod
    Invoke-PreviewCompiler 'vbsp' @('-entity_limit','1750','-game',$mod,"$work\preview.vmf")
    Invoke-PreviewCompiler 'vvis' @('-game',$mod,"$work\preview.bsp")
    Invoke-PreviewCompiler 'vrad' @('-final','-staticproppolys','-staticproplighting','-textureshadows','-hdr','-game',$mod,"$work\preview.bsp")
    $bsp = Get-Item -LiteralPath "$work\preview.bsp"
    if (!$bsp.Length) { throw 'Empty BSP file' }
    $bsp
} finally {
    $env:VPROJECT = $previous
}
