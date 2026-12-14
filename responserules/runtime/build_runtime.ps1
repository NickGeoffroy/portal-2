# Run in a fresh PowerShell process. Uses the same VC10 headers and libraries as the Win32 server.
param(
    [string]$SdkRoot = "$env:TEMP\portal2-win7-sdk-71\tools",
    [string]$GameBin = "C:\Portal2\bin",
    [string]$ServerObjectDirectory,
    [string]$BuildDirectory,
    [switch]$BuildOnly
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$work = if ($BuildDirectory) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDirectory) }
        else { Join-Path $env:TEMP ("portal2-rr-" + [guid]::NewGuid().ToString("N")) }
New-Item -ItemType Directory -Path $work | Out-Null
Write-Host "Build directory $work"
function Assert-BuildStep([string]$step) {
    if ($LASTEXITCODE -ne 0) { throw "$step failed with exit code $LASTEXITCODE" }
}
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
    $flags=@('/nologo','/c','/MT','/O2','/Gy','/GF','/Zc:sizedDealloc-','/Zc:threadSafeInit-','/DWIN32','/D_WIN32','/DNDEBUG','/DCOMPILER_MSVC','/DCOMPILER_MSVC32','/DLIBNAME=responserules_runtime',"/I$root\public","/I$root\public\tier0","/I$root\public\tier1","/I$root\common")
    if (!$BuildOnly) {
        Copy-Item "$GameBin\tier0.dll","$GameBin\vstdlib.dll","$GameBin\filesystem_stdio.dll" -Destination $work
    }
    $libpath="$root\lib\public"
    $linkFlags=@('/nologo','/SAFESEH','/MACHINE:X86','/SUBSYSTEM:CONSOLE','/OPT:REF',"/LIBPATH:$libpath",'tier1.lib','tier0.lib','vstdlib.lib','mathlib.lib','user32.lib','advapi32.lib','kernel32.lib')

    $reference = "$libpath\responserules_runtime.lib"
    $candidate = "$work\responserules_runtime.lib"
    $sources = @("criteriaset", "response_system", "response_types", "response_types_internal", "rr_response", "rr_speechconcept", "rrrlib") |
        ForEach-Object { "$PSScriptRoot\$_.cpp" }
    $sources += "$root\common\debug_lib_check.cpp"
    $probeSources = @("$PSScriptRoot\..\tests\runtime_probe.cpp", "$root\tier2\interval.cpp")
    if ($BuildOnly) { $probeSources = @() }
    & $compiler @flags @sources @probeSources > compile.log
    Get-Content compile.log
    Assert-BuildStep 'Compile runtime and probe'

    $members = @($sources | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) + '.obj' })
    # Only freshly compiled objects go into this archive. The reference library
    # is linked separately below to generate the expected probe output.
    & $librarian /nologo /machine:x86 "/out:$candidate" @members
    Assert-BuildStep 'Assemble source library'
    $builtMembers = @(& $librarian /nologo /list $candidate | ForEach-Object { Split-Path -Leaf $_ })
    Assert-BuildStep 'List candidate objects'
    if (Compare-Object $members $builtMembers) { throw 'Unexpected candidate archive layout' }
    if ($BuildOnly) { return }

    foreach ($variant in 'reference','candidate') {
        $library = if ($variant -eq 'reference') { $reference } else { $candidate }
        & $linker @linkFlags "/out:$variant.exe" runtime_probe.obj interval.obj $library
        Assert-BuildStep "Link $variant probe"
        & "$work\$variant.exe" $variant (Join-Path (Split-Path $GameBin) 'portal2') | Where-Object { $_ -notmatch '^CDynamicFunction:' } |
            Set-Content "$variant.txt" -Encoding ASCII
        Assert-BuildStep "Run $variant probe"
    }
    $expected = Get-Content reference.txt
    $actual = Get-Content candidate.txt
    if ($expected.Count -lt 72 -or ($expected -join "\n") -cne ($actual -join "\n")) {
        Compare-Object $expected $actual -CaseSensitive -SyncWindow 0 | Out-Host
        throw 'Response runtime comparison failed'
    }
    Write-Host "Matched all $($expected.Count) lines of probe output."
    if ($ServerObjectDirectory) {
        # Replay the existing MSBuild link using isolated output files.
        $logs = @(Get-ChildItem "$ServerObjectDirectory\*\link.command.1.tlog")
        if ($logs.Count -ne 1) { throw 'Expected one server link log' }
        $lines = Get-Content $logs[0].FullName -Encoding Unicode
        if (($lines -match '^\^').Count -ne 1 -or $lines[1] -notmatch '/SAFESEH\b') {
            throw 'Expected a single SafeSEH server link'
        }
        $argsText = $lines[1..($lines.Count-1)] -join [Environment]::NewLine
        foreach ($pair in @{OUT='dll'; MAP='map'; PDB='pdb'; IMPLIB='lib'}.GetEnumerator()) {
            $option = '/' + $pair.Key + ':'
            $pattern = $option + '"[^"]+"'
            if ($argsText -notmatch $pattern) { throw "Missing $option" }
            $argsText = $argsText -replace $pattern, ($option + '"' + $work + '\server.' + $pair.Value + '"')
        }
        $pattern = '(?im)^\.\.\\\.\.\\lib\\public\\responserules_runtime\.lib\r?$'
        if ($argsText -notmatch $pattern) { throw 'Cannot identify server runtime input' }
        $argsText = $argsText -replace $pattern, ('"' + $candidate + '"')
        # Older server link logs predate the playtest manager in server_portal2.vpc.
        $playtestObject = Join-Path $ServerObjectDirectory 'playtest_manager.obj'
        if ($argsText -notmatch '\bplaytest_manager\.obj\b' -and (Test-Path -LiteralPath $playtestObject)) {
            $argsText += [Environment]::NewLine + '"' + (Resolve-Path -LiteralPath $playtestObject).Path + '"'
        }
        Set-Content server.rsp $argsText -Encoding ASCII
        Set-Location "$root\game\server"
        & $linker "@$work\server.rsp" > "$work\server-link.log"
        Get-Content "$work\server-link.log" -Tail 15
        Assert-BuildStep 'Relink server'
        Get-FileHash "$work\server.dll"
    }
}
finally {
    Pop-Location
    $env:INCLUDE = $oldInclude
    $env:LIB = $oldLib
}
