[CmdletBinding()]
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [string]$Name,
    [string]$NdkPath,
    [string]$SdkPath,
    [string]$JavaHome
)

$ErrorActionPreference = 'Stop'
$RepoRoot = Split-Path -Parent $PSScriptRoot
$OutLib64 = Join-Path $RepoRoot 'output\system\lib64'

# --- Shared build helpers (kept in sync with build.ps1). ---
# Expects $RepoRoot / $NdkPath / $SdkPath / $JavaHome context; NDK/SDK/JDK are
# auto-detected unless the caller already set $NdkPath / $SdkPath / $JavaHome.

# --- Toolchain auto-detection ---

function Find-NdkPath {
    foreach ($v in 'ANDROID_NDK_HOME', 'ANDROID_NDK_ROOT', 'ANDROID_NDK') {
        $p = [Environment]::GetEnvironmentVariable($v)
        if ($p -and (Test-Path -LiteralPath $p)) { return $p }
    }
    $sdkRoots = @(
        [Environment]::GetEnvironmentVariable('ANDROID_SDK_ROOT'),
        [Environment]::GetEnvironmentVariable('ANDROID_HOME'),
        (Join-Path $env:LOCALAPPDATA 'Android\Sdk'),
        'C:\Android\Sdk',
        'D:\Android\Sdk'
    ) | Where-Object { $_ -and (Test-Path -LiteralPath $_) }
    foreach ($sdk in $sdkRoots) {
        $ndkDir = Join-Path $sdk 'ndk'
        if (-not (Test-Path -LiteralPath $ndkDir)) { continue }
        $hit = Get-ChildItem -LiteralPath $ndkDir -Directory -ErrorAction SilentlyContinue |
            Sort-Object Name -Descending | Select-Object -First 1
        if ($hit) { return $hit.FullName }
    }
    foreach ($base in 'C:\Android\ndk', 'D:\Android\ndk') {
        if (-not (Test-Path -LiteralPath $base)) { continue }
        $hit = Get-ChildItem -LiteralPath $base -Directory -ErrorAction SilentlyContinue |
            Sort-Object Name -Descending | Select-Object -First 1
        if ($hit) { return $hit.FullName }
    }
    foreach ($drive in 'C:\', 'D:\') {
        $hit = Get-ChildItem -Path ($drive + 'android-ndk-r*') -Directory -ErrorAction SilentlyContinue |
            Sort-Object Name -Descending | Select-Object -First 1
        if ($hit) { return $hit.FullName }
    }
    return $null
}

function Assert-Ndk {
    if (-not $NdkPath -or -not (Test-Path -LiteralPath $NdkPath)) {
        throw 'NDK not found. Pass -NdkPath or set ANDROID_NDK_HOME / ANDROID_NDK_ROOT.'
    }
}

function Find-SdkPath {
    foreach ($v in 'ANDROID_SDK_ROOT', 'ANDROID_HOME') {
        $p = [Environment]::GetEnvironmentVariable($v)
        if ($p -and (Test-Path -LiteralPath $p)) { return $p }
    }
    foreach ($p in 'D:\SDK', 'C:\Android\Sdk', 'D:\Android\Sdk',
                   (Join-Path $env:LOCALAPPDATA 'Android\Sdk')) {
        if (Test-Path -LiteralPath $p) { return $p }
    }
    return $null
}

function Assert-Sdk {
    if (-not $SdkPath -or -not (Test-Path -LiteralPath $SdkPath)) {
        throw 'Android SDK not found. Pass -SdkPath or set ANDROID_SDK_ROOT / ANDROID_HOME.'
    }
}

function Find-JavaHome {
    if ($env:JAVA_HOME -and (Test-Path -LiteralPath (Join-Path $env:JAVA_HOME 'bin\javac.exe'))) {
        return $env:JAVA_HOME
    }
    $roots = @(
        (Join-Path $env:ProgramFiles 'Java'),
        (Join-Path $env:ProgramFiles 'Eclipse Adoptium'),
        (Join-Path $env:ProgramFiles 'Microsoft'),
        (Join-Path $env:ProgramFiles 'Zulu'),
        (Join-Path $env:LOCALAPPDATA 'Programs\Eclipse Adoptium')
    )
    foreach ($r in $roots) {
        if (-not (Test-Path -LiteralPath $r)) { continue }
        $cands = Get-ChildItem -LiteralPath $r -Directory -ErrorAction SilentlyContinue |
            Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'bin\javac.exe') } |
            Sort-Object Name -Descending
        foreach ($c in $cands) {
            if ((Test-Path -LiteralPath (Join-Path $c.FullName 'bin\jar.exe')) -and
                (Test-Path -LiteralPath (Join-Path $c.FullName 'bin\java.exe'))) {
                return $c.FullName
            }
        }
    }
    return $null
}

function Find-JavaBin {
    param([string]$Tool)
    if ($JavaHome) {
        $p = Join-Path $JavaHome "bin\$Tool.exe"
        if (Test-Path -LiteralPath $p) { return $p }
    }
    $cmd = Get-Command $Tool -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    throw "'$Tool' not found — pass -JavaHome or put a JDK bin on PATH"
}

function Find-AndroidJar {
    $platformsRoot = Join-Path $SdkPath 'platforms'
    if (-not (Test-Path -LiteralPath $platformsRoot)) { return $null }
    $dirs = Get-ChildItem -LiteralPath $platformsRoot -Directory -Filter 'android-*' -ErrorAction SilentlyContinue |
        Sort-Object -Property Name -Descending
    foreach ($d in $dirs) {
        $jar = Join-Path $d.FullName 'android.jar'
        if (Test-Path -LiteralPath $jar) { return $jar }
    }
    foreach ($ver in 36, 35, 34, 33, 32, 31, 30, 29, 28) {
        $jar = Join-Path $platformsRoot "android-$ver\android.jar"
        if (Test-Path -LiteralPath $jar) { return $jar }
    }
    return $null
}

function Find-D8Jar {
    $buildToolsRoot = Join-Path $SdkPath 'build-tools'
    $dirs = Get-ChildItem -LiteralPath $buildToolsRoot -Directory -ErrorAction SilentlyContinue
    if (-not $dirs) { return $null }
    $best = $dirs | Sort-Object -Property Name -Descending | Select-Object -First 1
    $jar = Join-Path $best.FullName 'lib\d8.jar'
    if (Test-Path -LiteralPath $jar) { return $jar }
    foreach ($d in ($dirs | Sort-Object -Property Name -Descending)) {
        $jar = Join-Path $d.FullName 'lib\d8.jar'
        if (Test-Path -LiteralPath $jar) { return $jar }
    }
    return $null
}

# Kotlin 2.4.10 compile-only jars from the Gradle cache (mirrors suite build-java.py).
function Get-SingleJar {
    param([string]$Root)
    $hits = @(Get-ChildItem -LiteralPath $Root -Recurse -Filter '*.jar' -File -ErrorAction SilentlyContinue)
    if ($hits.Count -eq 0) { return $null }
    return ($hits | Sort-Object FullName -Descending | Select-Object -First 1).FullName
}

function Find-KotlinJars {
    $cache = Join-Path $env:USERPROFILE '.gradle\caches\modules-2\files-2.1'
    if (-not (Test-Path -LiteralPath $cache)) { return $null }
    $k = 'org.jetbrains.kotlin'
    $jars = [ordered]@{
        Compiler    = Get-SingleJar (Join-Path $cache "$k\kotlin-compiler-embeddable\2.4.10")
        Stdlib      = Get-SingleJar (Join-Path $cache "$k\kotlin-stdlib\2.4.10")
        Script      = Get-SingleJar (Join-Path $cache "$k\kotlin-script-runtime\2.4.10")
        Reflect     = Get-SingleJar (Join-Path $cache "$k\kotlin-reflect")
        Annotations = Get-SingleJar (Join-Path $cache 'org.jetbrains\annotations')
        Coroutines  = Get-SingleJar (Join-Path $cache 'org.jetbrains.kotlinx\kotlinx-coroutines-core-jvm')
    }
    if (-not $jars.Compiler -or -not $jars.Stdlib) { return $null }
    [pscustomobject]$jars
}

function Convert-BinToHeader {
    param([string]$BinPath, [string]$HeaderPath, [string]$Var, [string]$Suffix = 'BIN')
    $bytes = [System.IO.File]::ReadAllBytes($BinPath)
    $sb = [System.Text.StringBuilder]::new($bytes.Length * 4 + 256)
    [void]$sb.AppendLine('// Auto-generated - do not edit')
    [void]$sb.AppendLine("#ifndef ${Var}_${Suffix}_H")
    [void]$sb.AppendLine("#define ${Var}_${Suffix}_H")
    [void]$sb.AppendLine("static const unsigned char ${Var}_data[] = {")
    [void]$sb.AppendLine([string]::Join(',', $bytes))
    [void]$sb.AppendLine('};')
    [void]$sb.AppendLine("static const unsigned int ${Var}_len = $($bytes.Length);")
    [void]$sb.AppendLine('#endif')
    [System.IO.File]::WriteAllText($HeaderPath, $sb.ToString(),
        [System.Text.UTF8Encoding]::new($false))
}

function Convert-DexToHeader {
    param([string]$DexPath, [string]$HeaderPath, [string]$Var)
    Convert-BinToHeader -BinPath $DexPath -HeaderPath $HeaderPath -Var $Var -Suffix 'DEX'
}

function Invoke-JavaDexCompile {
    param([string]$SrcDir, [string]$OutDir, [string]$HeaderPath, [string]$Var,
          [string]$DexOutputName = 'plugin.dex', [string]$MinApi = '26')
    $androidJar = Find-AndroidJar
    if (-not $androidJar) { Write-Host '      SKIP: no android.jar'; return $false }
    $d8Jar = Find-D8Jar
    if (-not $d8Jar) { Write-Host '      SKIP: no d8'; return $false }
    $javaBin = Find-JavaBin 'java'
    $javacBin = Find-JavaBin 'javac'

    $javaFiles = @(Get-ChildItem -LiteralPath $SrcDir -Recurse -Filter '*.java' |
        Select-Object -ExpandProperty FullName)
    $ktFiles = @(Get-ChildItem -LiteralPath $SrcDir -Recurse -Filter '*.kt' |
        Select-Object -ExpandProperty FullName)
    if ($javaFiles.Count -eq 0 -and $ktFiles.Count -eq 0) {
        Write-Host "      SKIP: no .java/.kt in $SrcDir"; return $false
    }
    $useKotlin = $ktFiles.Count -gt 0
    $kotlinJars = $null
    if ($useKotlin) {
        $kotlinJars = Find-KotlinJars
        if (-not $kotlinJars) {
            Write-Host '      SKIP: Kotlin sources present but Gradle-cache Kotlin 2.4.10 jars not found'
            return $false
        }
    }

    $tmp = Join-Path $OutDir 'tmp_classes'
    if (Test-Path -LiteralPath $OutDir) { Remove-Item -LiteralPath $OutDir -Recurse -Force }
    if (Test-Path -LiteralPath $tmp)    { Remove-Item -LiteralPath $tmp -Recurse -Force }
    New-Item -ItemType Directory -Path $OutDir, $tmp -Force | Out-Null
    # Prebuilt compile-only API jar. Never embed framework API classes in the plugin DEX.
    $apiJar = Join-Path $RepoRoot 'prebuilt\nyako-api.jar'
    if (-not (Test-Path -LiteralPath $apiJar)) {
        throw "nyako-api.jar not found: $apiJar"
    }

    $moduleClassPath = "$androidJar;$apiJar"
    if ($useKotlin) { $moduleClassPath = "$moduleClassPath;$($kotlinJars.Stdlib)" }

    if ($useKotlin) {
        # Kotlin first, then Java — Java may reference Kotlin classes (mirrors suite build-java.py).
        # K2 receives BOTH source sets when Kotlin is present so Kotlin can reference Java classes.
        $compilerCp = @($kotlinJars.Compiler, $kotlinJars.Stdlib, $kotlinJars.Script,
                        $kotlinJars.Reflect, $kotlinJars.Annotations, $kotlinJars.Coroutines) -join ';'
        & $javaBin -cp $compilerCp org.jetbrains.kotlin.cli.jvm.K2JVMCompiler `
            -no-stdlib -no-reflect -jvm-target 11 -classpath $moduleClassPath -d $tmp @($ktFiles + $javaFiles)
        if ($LASTEXITCODE -ne 0) {
            if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
            throw 'Kotlin compile failed'
        }
        $moduleClassPath = "$moduleClassPath;$tmp"
    }

    if ($javaFiles.Count -gt 0) {
        & $javacBin --release 11 -encoding UTF-8 -cp $moduleClassPath -d $tmp @javaFiles
        if ($LASTEXITCODE -ne 0) {
            & $javacBin -source 1.8 -target 1.8 -encoding UTF-8 -cp $moduleClassPath -d $tmp @javaFiles
            if ($LASTEXITCODE -ne 0) {
                if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
                throw 'javac failed'
            }
        }
    }

    $classFiles = @(Get-ChildItem -LiteralPath $tmp -Recurse -Filter '*.class' |
        Select-Object -ExpandProperty FullName)
    if ($classFiles.Count -eq 0) {
        if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
        throw 'No .class files produced'
    }
    $d8Inputs = @($classFiles)
    if ($useKotlin) { $d8Inputs += @($kotlinJars.Stdlib, $kotlinJars.Annotations) }
    & $javaBin -cp $d8Jar com.android.tools.r8.D8 --release --min-api $MinApi --lib $androidJar `
        --classpath $apiJar --output "$OutDir\" @d8Inputs
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath (Join-Path $OutDir 'classes.dex'))) {
        Write-Host '      ERROR: d8 failed'
        if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
        return $false
    }
    Move-Item -LiteralPath (Join-Path $OutDir 'classes.dex') -Destination (Join-Path $OutDir $DexOutputName) -Force
    Remove-Item -LiteralPath $tmp -Recurse -Force
    if ($HeaderPath) {
        Convert-DexToHeader -DexPath (Join-Path $OutDir $DexOutputName) -HeaderPath $HeaderPath -Var $Var
        $size = (Get-Item -LiteralPath (Join-Path $OutDir $DexOutputName)).Length
        Write-Host "      -> $HeaderPath ($size bytes)"
    }
    return $true
}

# Scan one plugin directory: dex/*.java|*.kt -> compiled header, *.dex -> header,
# *.apk -> res header, assets/zip/<stem>/** -> packed <stem>.zip asset header,
# assets/* -> per-file asset header.
function Invoke-PluginDexScan {
    param([string]$PluginDir)
    $mod = ($PluginDir | Split-Path -Leaf) -replace '^lib', ''
    $mod = $mod.ToLowerInvariant()
    $srcDex = Join-Path $PluginDir 'dex'
    if (Test-Path -LiteralPath $srcDex) {
        $out  = Join-Path $PluginDir 'dex_out'
        $hdr  = Join-Path $PluginDir 'plugin_dex.h'
        $var  = "${mod}_plugin_dex"
        Write-Host "      [java/kotlin] $mod : $srcDex -> $hdr"
        Invoke-JavaDexCompile -SrcDir $srcDex -OutDir $out -HeaderPath $hdr -Var $var | Out-Null
        if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Recurse -Force }
    }
    # src/ -> <business>_dex.h (extra business dex, mirrors suite build-java.py; e.g.
    # libNyako_extra -> extra.dex -> extra_dex.h, symbol extra_dex_data/_len).
    # The header derives from the plugin's business name (libNyako_ prefix stripped),
    # matching the *.dex name the plugin cpp references.
    $srcDir = Join-Path $PluginDir 'src'
    if (Test-Path -LiteralPath $srcDir) {
        $business = ((Split-Path -Leaf $PluginDir) -replace '^libNyako_', '').ToLowerInvariant()
        $srcOut = Join-Path $PluginDir 'src_out'
        Write-Host "      [src] $mod : $srcDir -> ${business}_dex.h"
        Invoke-JavaDexCompile -SrcDir $srcDir -OutDir $srcOut `
            -DexOutputName "$business.dex" -MinApi '28' | Out-Null
        $builtDex = Join-Path $srcOut "$business.dex"
        if (Test-Path -LiteralPath $builtDex) {
            $var = ($business -replace '[^a-zA-Z0-9]', '_') + '_dex'
            $hdr = Join-Path $PluginDir "${business}_dex.h"
            Convert-DexToHeader -DexPath $builtDex -HeaderPath $hdr -Var $var
            Write-Host "            ${var}_data / ${var}_len ($((Get-Item -LiteralPath $builtDex).Length) bytes)"
        }
        if (Test-Path -LiteralPath $srcOut) { Remove-Item -LiteralPath $srcOut -Recurse -Force }
    }
    Get-ChildItem -LiteralPath $PluginDir -Filter '*.dex' -File -ErrorAction SilentlyContinue | ForEach-Object {
        $base = $_.BaseName
        $var  = ($base -replace '[^a-zA-Z0-9]', '_') + '_dex'
        $hdr  = Join-Path $PluginDir "${base}_dex.h"
        Write-Host "      [dex] $mod : $($_.FullName) -> $hdr"
        Convert-DexToHeader -DexPath $_.FullName -HeaderPath $hdr -Var $var
        Write-Host "            ${var}_data / ${var}_len ($($_.Length) bytes)"
    }
    # Resource APKs may live in the plugin root or in res/*.apk. Both become
    # <stem>_res.h with <stem>_res_data / <stem>_res_len.
    $resApkDirs = @($PluginDir, (Join-Path $PluginDir 'res'))
    foreach ($resDir in $resApkDirs) {
        if (-not (Test-Path -LiteralPath $resDir)) { continue }
        Get-ChildItem -LiteralPath $resDir -Filter '*.apk' -File -ErrorAction SilentlyContinue | ForEach-Object {
            $base = $_.BaseName
            $var  = ($base -replace '[^a-zA-Z0-9]', '_') + '_res'
            $hdr  = Join-Path $PluginDir "${base}_res.h"
            Write-Host "      [res] $mod : $($_.FullName) -> $hdr"
            Convert-BinToHeader -BinPath $_.FullName -HeaderPath $hdr -Var $var -Suffix 'RES'
            Write-Host "            ${var}_data / ${var}_len ($($_.Length) bytes)"
        }
    }
    # assets/zip/<stem>/** becomes <PluginDir>/<stem>.zip then <stem>_asset.h, so
    # a multi-file bundle ships as ONE asset (e.g. hardwarefix's "haptics.zip").
    $zipSrcDir = Join-Path $PluginDir 'assets\zip'
    if (Test-Path -LiteralPath $zipSrcDir) {
        Add-Type -AssemblyName System.IO.Compression.FileSystem | Out-Null
        Get-ChildItem -LiteralPath $zipSrcDir -Directory -ErrorAction SilentlyContinue | ForEach-Object {
            $stem = $_.Name
            $zip  = Join-Path $PluginDir "$stem.zip"
            $hdr  = Join-Path $PluginDir "${stem}_asset.h"
            $var  = ($stem -replace '[^a-zA-Z0-9]', '_') + '_asset'
            [System.IO.Compression.ZipFile]::CreateFromDirectory($_.FullName, $zip,
                [System.IO.Compression.CompressionLevel]::Optimal, $false)
            if (-not (Test-Path -LiteralPath $zip)) {
                Write-Host "      SKIP: failed to pack $($_.FullName)"
                return
            }
            Write-Host "      [asset-zip] $mod : $($_.FullName) -> $hdr"
            Convert-BinToHeader -BinPath $zip -HeaderPath $hdr -Var $var -Suffix 'ASSET'
            Remove-Item -LiteralPath $zip -Force
            Write-Host "            ${var}_data / ${var}_len ($((Get-Item -LiteralPath $hdr).Length) bytes)"
        }
    }
    $assetDir = Join-Path $PluginDir 'assets'
    if (Test-Path -LiteralPath $assetDir) {
        Get-ChildItem -LiteralPath $assetDir -File -ErrorAction SilentlyContinue | ForEach-Object {
            $base = $_.BaseName
            $var  = ($base -replace '[^a-zA-Z0-9]', '_') + '_asset'
            $hdr  = Join-Path $PluginDir "${base}_asset.h"
            Write-Host "      [asset] $mod : $($_.FullName) -> $hdr"
            Convert-BinToHeader -BinPath $_.FullName -HeaderPath $hdr -Var $var -Suffix 'ASSET'
            Write-Host "            ${var}_data / ${var}_len ($($_.Length) bytes)"
        }
    }
}

function Invoke-NdkBuild {
    param([string]$NdkPath, [int]$Jobs, [string[]]$ExtraArgs = @())
    $ndkBuild = Join-Path $NdkPath 'ndk-build.cmd'
    if (-not (Test-Path -LiteralPath $ndkBuild)) { $ndkBuild = Join-Path $NdkPath 'ndk-build' }
    & $ndkBuild -j $Jobs NDK_APPLICATION_MK=jni/Application.mk @ExtraArgs
    if ($LASTEXITCODE -ne 0) { throw "ndk-build failed (exit $LASTEXITCODE)" }
}

function Remove-BuildIntermediates {
    param([switch]$KeepObj)
    foreach ($d in 'obj', 'libs', 'dex', 'build_classes') {
        $p = Join-Path $RepoRoot $d
        if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force }
    }
    Get-ChildItem -LiteralPath (Join-Path $RepoRoot 'plugins') -Directory |
        Where-Object { $_.Name -like 'libNyako_*' } | ForEach-Object {
            foreach ($d in 'dex_out', 'src_out', 'tmp_classes') {
                $t = Join-Path $_.FullName $d
                if (Test-Path -LiteralPath $t) { Remove-Item -LiteralPath $t -Recurse -Force }
            }
        }
}

if (-not $NdkPath)  { $NdkPath = Find-NdkPath }
if (-not $SdkPath)  { $SdkPath = Find-SdkPath }
if (-not $JavaHome) { $JavaHome = Find-JavaHome }
Assert-Ndk
Assert-Sdk

Write-Host "NDK:      $NdkPath"
Write-Host "SDK:      $SdkPath"
Write-Host "JavaHome: $JavaHome"

$pluginDir = $null
foreach ($candidate in "libNyako_example_$Name", "libNyako_hook_$Name", "libNyako_$Name", $Name) {
    $p = Join-Path $RepoRoot "plugins\$candidate"
    if (Test-Path -LiteralPath $p) { $pluginDir = $p; break }
}
if (-not $pluginDir) { throw "Plugin not found: $Name" }

$pluginMod = Split-Path -Leaf $pluginDir
$pluginShort = ($pluginMod -replace '^lib', '').ToLowerInvariant()

$mk = Join-Path $pluginDir 'Android.mk'
if (-not (Test-Path -LiteralPath $mk)) { throw "Android.mk not found in $pluginDir" }
$ndkModule = $null
foreach ($line in Get-Content -LiteralPath $mk) {
    if ($line -match '^\s*LOCAL_MODULE\s*:=\s*(\S+)') { $ndkModule = $Matches[1]; break }
}
if (-not $ndkModule) { throw "LOCAL_MODULE not found in $mk" }

Write-Host "[1/3] scanning $pluginShort for DEX/res/asset sources..."
Invoke-PluginDexScan -PluginDir $pluginDir

$jobs = [Math]::Min(8, [int]$env:NUMBER_OF_PROCESSORS)
if ($jobs -lt 1) { $jobs = 1 }

Write-Host "[2/3] building native: $ndkModule ..."
Invoke-NdkBuild -NdkPath $NdkPath -Jobs $jobs -ExtraArgs @($ndkModule)

Write-Host "[3/3] collecting -> $OutLib64"
New-Item -ItemType Directory -Path $OutLib64 -Force | Out-Null
$soFile = Join-Path $RepoRoot "libs\arm64-v8a\lib$ndkModule.so"
if (-not (Test-Path -LiteralPath $soFile)) {
    $soFile = Join-Path $RepoRoot "obj\local\arm64-v8a\lib$ndkModule.so"
}
if (Test-Path -LiteralPath $soFile) {
    $destPath = Join-Path $OutLib64 "lib$ndkModule.so"
    Copy-Item -LiteralPath $soFile -Destination $destPath -Force
    Write-Host "   $((Get-Item -LiteralPath $destPath).Name) ($([Math]::Round((Get-Item -LiteralPath $destPath).Length / 1KB, 1)) KB)"
} else {
    throw "lib$ndkModule.so not found"
}

Remove-BuildIntermediates

Write-Host "=== done: $ndkModule ==="
Get-ChildItem -LiteralPath (Join-Path $RepoRoot 'output') -Recurse -File -ErrorAction SilentlyContinue |
    Sort-Object FullName | ForEach-Object { Write-Host "   $($_.FullName)" }