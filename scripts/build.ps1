[CmdletBinding()]
param(
    [string]$NdkPath,
    [string]$SdkPath,
    [string]$JavaHome
)

$ErrorActionPreference = 'Stop'
$RepoRoot = Split-Path -Parent $PSScriptRoot
$buildPlugin = Join-Path $PSScriptRoot 'build_plugin.ps1'

$pluginDirs = @(Get-ChildItem -LiteralPath (Join-Path $RepoRoot 'plugins') -Directory |
    Where-Object {
        $_.Name -like 'libNyako_*' -and
        (Test-Path -LiteralPath (Join-Path $_.FullName 'Android.mk'))
    })

if ($pluginDirs.Count -eq 0) {
    throw "No plugins found under $RepoRoot\plugins"
}

Write-Host "Nyako SDK: building $($pluginDirs.Count) plugin(s)"
foreach ($dir in $pluginDirs) {
    $short = $dir.Name -replace '^libNyako_', ''
    Write-Host "=== $($dir.Name) ==="
    $forward = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $buildPlugin, $short)
    if ($NdkPath)  { $forward += @('-NdkPath',  $NdkPath) }
    if ($SdkPath)  { $forward += @('-SdkPath',  $SdkPath) }
    if ($JavaHome) { $forward += @('-JavaHome', $JavaHome) }
    & powershell @forward
    if ($LASTEXITCODE -ne 0) {
        throw "Plugin build failed: $($dir.Name)"
    }
}

Write-Host '=== all plugins built ==='
Get-ChildItem -LiteralPath (Join-Path $RepoRoot 'output') -Recurse -File -ErrorAction SilentlyContinue |
    Sort-Object FullName | ForEach-Object { Write-Host "   $($_.FullName)" }
