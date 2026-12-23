param(
    [Parameter(Mandatory)][string]$Sdk,
    [Parameter(Mandatory)][string]$Jdk,
    [Parameter(Mandatory)][string]$Python,
    [Parameter(Mandatory)][string]$BaseApk,
    [Parameter(Mandatory)][string]$ArtworkOverlay,
    [Parameter(Mandatory)][string]$NativeDir,
    [string]$EngineRoot,
    [string]$SigningDir,
    [string]$OutputDir,
    [ValidateRange(1, 2099999999)][int]$VersionCode = 11,
    [string]$VersionName = '1.0.10-HD.9.2'
)

$ErrorActionPreference = 'Stop'
$work = Split-Path -Parent $PSScriptRoot
if (-not $EngineRoot) {
    $EngineRoot = Join-Path $work 'engine-source\OnscripterYuri-08f744b31cc1907b66a15f0402e62321a131ed81'
}

function Invoke-Tool([string]$Path, [object[]]$Arguments) {
    & $Path @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw ((Split-Path -Leaf $Path) + ' exited with code ' + $LASTEXITCODE)
    }
}

$Sdk = (Resolve-Path -LiteralPath $Sdk).Path
$Jdk = (Resolve-Path -LiteralPath $Jdk).Path
$env:JAVA_HOME = $Jdk
$javaBin = Join-Path $Jdk 'bin'
$buildTools = Join-Path $Sdk 'build-tools\36.0.0'
$platform = Join-Path $Sdk 'platforms\android-36\android.jar'
$aapt = Join-Path $buildTools 'aapt2.exe'
$zipalign = Join-Path $buildTools 'zipalign.exe'
$signer = Join-Path $buildTools 'apksigner.bat'
$manifest = Join-Path $PSScriptRoot 'app\AndroidManifest.xml'
$res = Join-Path $PSScriptRoot 'app\res'
$packScript = Join-Path $PSScriptRoot 'tools\pack-hd.py'
$sdlSource = Join-Path $EngineRoot 'src\onsyuri_android\app\java\org\libsdl\app'

$artifactName = 'Tsukihime-HD'
$dest = Join-Path $work 'dist'
$build = Join-Path $work ('build\apk-' + $artifactName)
if ($OutputDir) {
    $dest = [IO.Path]::GetFullPath($OutputDir)
    $build = Join-Path $dest 'intermediate'
}
$classes = Join-Path $build 'classes'
$generated = Join-Path $build 'generated'
$dex = Join-Path $build 'dex'
$sdlStage = Join-Path $build 'sdl-java'
$signing = if ($SigningDir) {
    foreach ($name in @('tsukihime-release.p12','tsukihime-key-password.txt')) {
        if (-not (Test-Path -LiteralPath (Join-Path $SigningDir $name) -PathType Leaf)) {
            throw "Missing release signing file $name"
        }
    }
    (Resolve-Path -LiteralPath $SigningDir).Path
} else { Join-Path $work 'signing' }
New-Item -ItemType Directory -Path $classes,$generated,$dex,$sdlStage,$dest,$signing -Force | Out-Null

# SDL's JNI bindings are unchanged. The app does not need AppCompat's UI.
foreach ($file in (Get-ChildItem -LiteralPath $sdlSource -Filter '*.java' -File)) {
    $target = Join-Path $sdlStage $file.Name
    if ($file.Name -eq 'SDLActivity.java') {
        $source = Get-Content -LiteralPath $file.FullName -Raw
        if (-not $source.Contains('extends AppCompatActivity')) { throw 'Unexpected SDL Activity version.' }
        $source.Replace('import androidx.appcompat.app.AppCompatActivity;', '').Replace(
            'extends AppCompatActivity', 'extends Activity') |
            Set-Content -LiteralPath $target -Encoding utf8NoBOM
    } elseif ($file.Name -eq 'SDLAudioManager.java') {
        $source = Get-Content -LiteralPath $file.FullName -Raw
        $track = '    protected static AudioTrack mAudioTrack;'
        $play = '                mAudioTrack.play();'
        if (-not ($source.Contains($track) -and $source.Contains($play))) {
            throw 'Unexpected SDL audio source version.'
        }
        $volumeControl = @'
    protected static AudioTrack mAudioTrack;
    private static volatile float gameVolume = 1.0f;

    public static void setGameVolume(float volume) {
        gameVolume = volume;
        AudioTrack track = mAudioTrack;
        if (track != null) track.setVolume(volume);
    }
'@
        $source.Replace($track, $volumeControl).Replace($play,
            "                mAudioTrack.setVolume(gameVolume);"+ [Environment]::NewLine + $play) |
            Set-Content -LiteralPath $target -Encoding utf8NoBOM
    } else {
        Copy-Item -LiteralPath $file.FullName -Destination $target -Force
    }
}

$compiled = Join-Path $build 'compiled-resources.zip'
$linked = Join-Path $build 'resources.apk'
$minimumSdk = 22
Invoke-Tool $aapt @('compile','--dir',$res,'-o',$compiled)
$linkOptions = @('link','-I',$platform,'--manifest',$manifest,'--java',$generated,
    '--min-sdk-version',"$minimumSdk",'--target-sdk-version','36',
    '--version-code',"$VersionCode",'--version-name',$VersionName,'-o',$linked,$compiled)
Invoke-Tool $aapt $linkOptions

$appJava = Join-Path $PSScriptRoot 'app\java'
$sources = @(Get-ChildItem -LiteralPath $appJava,$sdlStage,$generated -Recurse -File -Filter '*.java' |
    ForEach-Object { $_.FullName })
Invoke-Tool (Join-Path $javaBin 'javac.exe') (@(
    '-encoding','UTF-8','--release','8','-classpath',$platform,'-d',$classes
) + $sources)
$jar = Join-Path $build 'bytecode.jar'
Invoke-Tool (Join-Path $javaBin 'jar.exe') @('--create','--file',$jar,'-C',$classes,'.')
Invoke-Tool (Join-Path $buildTools 'd8.bat') @('--min-api',"$minimumSdk",'--lib',$platform,'--output',$dex,$jar)

$unsigned = Join-Path $build 'unsigned.apk'
$aligned = Join-Path $build 'aligned.apk'
$inventory = Join-Path $dest ($artifactName + '-resources.json')
$packArgs = @($packScript, '--base-apk',$BaseApk, '--artwork-overlay',$ArtworkOverlay,
    '--linked',$linked, '--dex',$dex, '--native-dir',$NativeDir, '--output',$unsigned, '--report',$inventory)
Invoke-Tool $Python $packArgs
Invoke-Tool $zipalign @('-P','16','-f','4',$unsigned,$aligned)
Remove-Item -LiteralPath $unsigned -Force

$key = Join-Path $signing 'tsukihime-release.p12'
$secret = Join-Path $signing 'tsukihime-key-password.txt'
$alias = 'tsukihime-local-release'
if ((Test-Path -LiteralPath $key) -and -not (Test-Path -LiteralPath $secret)) {
    throw 'Existing release key is missing its password file. Do not generate a replacement.'
}
if (-not (Test-Path -LiteralPath $key)) {
    if ($SigningDir) { throw "Release key unavailable" }
    if (Test-Path -LiteralPath $secret) {
        throw 'A signing password file exists without its keystore. Restore the associated keystore.'
    }
    $random = [byte[]]::new(32)
    [Security.Cryptography.RandomNumberGenerator]::Fill($random)
    Set-Content -LiteralPath $secret -Value ([Convert]::ToHexString($random)) -NoNewline -Encoding utf8NoBOM
    Invoke-Tool (Join-Path $javaBin 'keytool.exe') @(
        '-genkeypair','-keystore',$key,'-storetype','PKCS12','-alias',$alias,'-keyalg','RSA',
        '-keysize','3072','-validity','10000','-dname','CN=Tsukihime Android Local Release',
        '-storepass:file',$secret,'-keypass:file',$secret
    )
}

$apk = Join-Path $dest ($artifactName + '.apk')
Invoke-Tool $signer @('sign','--ks',$key,'--ks-key-alias',$alias,'--ks-pass',("file:" + $secret),
    '--v1-signing-enabled','true','--v2-signing-enabled','true',
    '--v3-signing-enabled','true','--v4-signing-enabled','false','--out',$apk,$aligned)
Invoke-Tool $zipalign @('-c','-P','16','4',$apk)
Remove-Item -LiteralPath $aligned -Force
$verification = Join-Path $dest ($artifactName + '-signature.txt')
& $signer verify --verbose --print-certs $apk | Tee-Object -FilePath $verification
if ($LASTEXITCODE -ne 0) { throw 'APK signature verification failed.' }
Invoke-Tool $Python @($packScript,'--verify',$apk,'--report',$inventory)
& $aapt dump badging $apk | Set-Content -LiteralPath (Join-Path $dest ($artifactName + '-badging.txt')) -Encoding utf8NoBOM
if ($LASTEXITCODE -ne 0) { throw 'Unable to read signed APK metadata.' }
$hash = Get-FileHash -Algorithm SHA256 -LiteralPath $apk
$size = (Get-Item -LiteralPath $apk).Length
@(
    "$($hash.Hash.ToLowerInvariant())  $($artifactName).apk"
    "$size bytes"
) | Set-Content -LiteralPath (Join-Path $dest ($artifactName + '-SHA256.txt')) -Encoding utf8NoBOM
Write-Output "$size bytes | $($hash.Hash.ToLowerInvariant()) | $apk"





