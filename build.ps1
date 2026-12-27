# SPDX-License-Identifier: LicenseRef-MITNC-1.0
[CmdletBinding()]
param(
    [string] $Zig = 'zig',
    [switch] $Test,
    [switch] $Package
)
$ErrorActionPreference = 'Stop'
$compiler = (Get-Command $Zig -CommandType Application -ErrorAction Stop).Source
$buildDir = Join-Path $PSScriptRoot 'build'
$distDir = Join-Path $PSScriptRoot 'dist'
$version = '1.0.0'

function Invoke-OrbitBuild([string] $Source, [string] $Name) {
    $flags = @('c++', '-target', 'x86_64-windows-gnu', '-std=c++17',
        '-fno-exceptions', '-fno-rtti', '-nostdlib++', '-O2', '-s', '-municode',
        '-Wl,--subsystem,windows', '-DUNICODE', '-D_UNICODE', '-DNOMINMAX',
        '-Isrc', $Source, 'build/orbit.res', '-o', "build/$Name.exe",
        '-ld3d11', '-ldxgi', '-ldcomp', '-lole32', '-luuid', '-lwindowscodecs',
        '-luser32', '-lgdi32', '-lshell32', '-lwinmm', '-ldwmapi', '-ladvapi32', '-ld3dcompiler_47')
    & $compiler @flags
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed for $Source" }
}

function Invoke-OrbitCheck([string] $Name, [string[]] $Arguments = @()) {
    $options = @{
        FilePath = (Join-Path $buildDir "$Name.exe")
        WorkingDirectory = $buildDir
        WindowStyle = 'Hidden'
        PassThru = $true
    }
    if ($Arguments) { $options.ArgumentList = $Arguments }
    $process = Start-Process @options
    if (-not $process.WaitForExit(60000)) {
        $process.Kill()
        throw "$Name test timed out"
    }
    if ($process.ExitCode -ne 0) { throw "$Name test failed. See the logs in build/" }
}

Push-Location -LiteralPath $PSScriptRoot
$previousHome = $env:CODEX_HOME
try {
    $null = New-Item -Path $buildDir -ItemType Directory -Force
    & $compiler rc /fo build/orbit.res orbit.rc
    if ($LASTEXITCODE -ne 0) { throw 'Failed to compile resources' }
    Invoke-OrbitBuild 'src/main.cpp' 'Orbit'
    Write-Output "Built $buildDir\Orbit.exe"
    if ($Test) {
        $env:CODEX_HOME = Join-Path $buildDir 'mock-home'
        $null = New-Item -Path $env:CODEX_HOME -ItemType Directory -Force
        Invoke-OrbitBuild 'tests/stability.cpp' 'Stability'
        Invoke-OrbitBuild 'tests/integration.cpp' 'Integration'
        Invoke-OrbitCheck 'Orbit' @('/shots')
        Invoke-OrbitCheck 'Stability'
        Invoke-OrbitCheck 'Integration'
        foreach ($testName in 'models','rotation','long_run') {
            & python "tests/$testName.py"
            if ($LASTEXITCODE -ne 0) { throw "Test failed in $testName.py" }
        }
        Write-Output 'Tests passed'
    }
    if ($Package) {
        $null = New-Item -Path $distDir -ItemType Directory -Force
        $zipName = "Orbit-v$version-windows-x64.zip"
        $archive = Join-Path $distDir $zipName
        $files = @('build/Orbit.exe','LICENSE','ASSET_NOTICES.md','docs/START_HERE.txt')
        Compress-Archive -LiteralPath $files -DestinationPath $archive -Force
        $digest = (Get-FileHash -Algorithm SHA256 -LiteralPath $archive).Hash.ToLowerInvariant()
        [IO.File]::WriteAllText("$archive.sha256", "$digest  $zipName" + [Environment]::NewLine, [Text.Encoding]::ASCII)
        Write-Output "Packaged $archive"
    }
} finally {
    $env:CODEX_HOME = $previousHome
    Pop-Location
}
