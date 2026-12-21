param(
    [Parameter(Mandatory)][string]$Sdk,
    [Parameter(Mandatory)][string]$Python,
    [string]$Ndk,
    [string]$EngineRoot,
    [string]$OutputDir,
    [string[]]$Abis = @('arm64-v8a','armeabi-v7a','x86_64')
)

$ErrorActionPreference = 'Stop'
$work = Split-Path -Parent $PSScriptRoot
if (-not $Ndk) { $Ndk = Join-Path $Sdk 'ndk\28.2.13676358' }
if (-not $EngineRoot) {
    $EngineRoot = Join-Path $work 'engine-source\OnscripterYuri-08f744b31cc1907b66a15f0402e62321a131ed81'
}
$EngineRoot = (Resolve-Path -LiteralPath $EngineRoot).Path
$Sdk = (Resolve-Path -LiteralPath $Sdk).Path
$Ndk = (Resolve-Path -LiteralPath $Ndk).Path

$cmakeBin = Join-Path $Sdk 'cmake\3.22.1\bin'
$cmake = Join-Path $cmakeBin 'cmake.exe'
$ninja = Join-Path $cmakeBin 'ninja.exe'
$toolchain = Join-Path $Ndk 'build\cmake\android.toolchain.cmake'
$strip = Join-Path $Ndk 'toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-strip.exe'
$output = if ($OutputDir) { [IO.Path]::GetFullPath($OutputDir) } else { Join-Path $work 'build\native' }
$wrapper = Join-Path $output 'source'
$ports = Join-Path $EngineRoot 'thirdparty\port'

$required = @(
    'SDL2-2.26.3\CMakeLists.txt',
    'SDL2_image-2.6.3\external\jpeg\CMakeLists.txt',
    'SDL2_ttf-2.20.2\external\freetype\CMakeLists.txt',
    'SDL2_mixer-2.6.3\CMakeLists.txt',
    'lua-5.4.4\src\lua.h',
    'bzip2-1.0.8\bzlib.h'
)
foreach ($path in $required) {
    if (-not (Test-Path -LiteralPath (Join-Path $ports $path))) { throw "Missing pinned engine dependency $path" }
}
# The variant includes the patched 1.0.10 engine source snapshot.
New-Item -ItemType Directory -Path $wrapper -Force | Out-Null
$upstream = Join-Path $EngineRoot 'src\onsyuri_android\app\cpp\CMakeLists.txt'
$cmakeText = Get-Content -LiteralPath $upstream -Raw
# Keep each ABI's intermediate build separate and keep the pinned upstream source intact.
$cmakeText = $cmakeText.Replace(
    'set(ONSYURI_DIR ${CMAKE_SOURCE_DIR}/../../../..)',
    'set(ONSYURI_DIR "${TSUKIHIME_ENGINE}")'
).Replace('${ONSYURI_DIR}/build_android','${CMAKE_CURRENT_BINARY_DIR}/engine')
$cmakeText += [Environment]::NewLine + 'target_sources(onsyuri PRIVATE "$' + '{TSUKIHIME_ENGINE}/src/onsyuri/ONScripter_standing_hd.cpp")'
$cmakeText | Set-Content -LiteralPath (Join-Path $wrapper 'CMakeLists.txt') -Encoding utf8NoBOM

$enginePath = $EngineRoot.Replace('\','/')
$toolchainPath = $toolchain.Replace('\','/')
$ninjaPath = $ninja.Replace('\','/')
$libraries = @(
    'libSDL2.so','libSDL2_ttf.so','libSDL2_image.so','libSDL2_mixer.so',
    'libjpeg.so','libbz2.so','liblua.so','libonsyuri.so'
)
foreach ($abi in $Abis) {
    $outputAbi = Join-Path $output ('cmake-' + $abi)
    $configuration = @(
        '-S',$wrapper,'-B',$outputAbi,'-G','Ninja',"-DCMAKE_MAKE_PROGRAM=$ninjaPath",
        "-DCMAKE_TOOLCHAIN_FILE=$toolchainPath","-DTSUKIHIME_ENGINE=$enginePath",
        "-DANDROID_ABI=$abi",'-DANDROID_PLATFORM=android-22','-DANDROID_STL=c++_static',
        '-DCMAKE_BUILD_TYPE=Release','-DSDL_TEST=OFF','-DSDL_TESTS=OFF',
        '-DSDL2TTF_HARFBUZZ=OFF','-DSDL2TTF_FREETYPE=ON','-DFT_DISABLE_BZIP2=ON',
        '-DFT_DISABLE_PNG=ON','-DFT_DISABLE_BROTLI=ON','-DFT_DISABLE_HARFBUZZ=ON',
        '-DSDL2MIXER_MIDI=OFF','-DSDL2MIXER_MP3=OFF'
    )
    & $cmake @configuration
    if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed for $abi." }
    & $cmake --build $outputAbi --target onsyuri --parallel 3
    if ($LASTEXITCODE -ne 0) { throw "Native build failed for $abi." }

    $dest = (New-Item -ItemType Directory -Path (Join-Path $output ('libs\' + $abi)) -Force).FullName
    foreach ($name in $libraries) {
        $candidates = @(Get-ChildItem -LiteralPath $outputAbi -Filter $name -File -Recurse)
        if ($candidates.Count -ne 1) {
            throw "Expected one $name for $abi. Found $($candidates.Count)."
        }
        $target = Join-Path $dest $name
        Copy-Item -LiteralPath $candidates[0].FullName -Destination $target -Force
        & $strip --strip-unneeded $target
        if ($LASTEXITCODE -ne 0) { throw "Unable to strip $name for $abi." }
    }
    Write-Output "Built Android API 22 native libraries for $abi"
}


