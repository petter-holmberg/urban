# Run in an x64 Native Tools Command Prompt for Visual Studio.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'Run from an x64 Native Tools Command Prompt for Visual Studio.'
}
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64') {
    throw 'The dependencies and Urban projects target x64. Select the x64 developer environment.'
}
if (-not (Get-Command cmake.exe -ErrorAction SilentlyContinue)) {
    throw 'Install CMake (3.16 or newer), or the Visual Studio C++ CMake tools component.'
}

$manifest = Import-PowerShellDataFile (Join-Path $PSScriptRoot 'dependencies.psd1')
$root = Join-Path $PSScriptRoot 'dependencies'
$downloads = Join-Path $root 'downloads'
New-Item -ItemType Directory -Path $downloads -Force | Out-Null
foreach ($name in 'SFML', 'MikMod') {
    $package = $manifest[$name]
    $archive = Join-Path $downloads "$name.zip"
    if (-not (Test-Path -LiteralPath $archive)) {
        Invoke-WebRequest -UseBasicParsing -Uri $package.Url -OutFile $archive
    }
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $package.SHA256) {
        throw "$archive has an unexpected SHA256; remove this archive and retry."
    }
    Expand-Archive -LiteralPath $archive -DestinationPath $root -Force
}

$source = Join-Path $root ("mikmod-" + $manifest.MikMod.Commit + '\libmikmod')
foreach ($configuration in 'Debug', 'Release') {
    $build = Join-Path $root "build-mikmod-$configuration"
    $install = Join-Path $root "mikmod\$configuration"
    & cmake -S $source -B $build -G 'NMake Makefiles' "-DCMAKE_BUILD_TYPE=$configuration" `
        "-DCMAKE_INSTALL_PREFIX=$install" -DENABLE_SHARED=ON -DENABLE_STATIC=OFF `
        -DENABLE_DSOUND=OFF -DENABLE_WASAPI=OFF -DENABLE_WINMM=ON
    if ($LASTEXITCODE -ne 0) { throw "MikMod $configuration configuration failed." }
    & cmake --build $build --target mikmod
    if ($LASTEXITCODE -ne 0) { throw "MikMod $configuration build failed." }
    # Upstream's install/all targets also require Unix makeinfo for documentation.
    foreach ($folder in 'bin', 'lib', 'include') {
        New-Item -ItemType Directory -Path (Join-Path $install $folder) -Force | Out-Null
    }
    Copy-Item (Join-Path $build 'libmikmod.dll') (Join-Path $install 'bin')
    Copy-Item (Join-Path $build 'mikmod.lib') (Join-Path $install 'lib')
    Copy-Item (Join-Path $source 'include\mikmod.h') (Join-Path $install 'include')
    Copy-Item (Join-Path $source 'COPYING.LESSER') $install
}
Write-Host 'Dependencies ready. Open Urban.sln or run msbuild Urban.sln /p:Configuration=Release /p:Platform=x64'
