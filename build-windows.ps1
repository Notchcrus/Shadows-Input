param(
    [string]$OutputDir = "",
    [string]$Generator = "",
    [string]$Toolset = "v143,version=14.44"
)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$obsVersion = "33.0.3"
if (-not $OutputDir) { $OutputDir = Join-Path $root "dist" }
$OutputDir = [System.IO.Path]::GetFullPath($OutputDir)
function Run-Native([string]$exe, [string[]]$a) {
    & $exe @a
    if ($LASTEXITCODE -ne 0) { throw "$exe failed with code $LASTEXITCODE" }
}
if ($env:OS -ne "Windows_NT") { throw "Windows x64 required." }
Get-Command git,cmake -ErrorAction Stop | Out-Null

# Use the exact official OBS tag, not the old plugintemplate default SDK.
$work = Join-Path $root ".build-obs-33.0.3"
if (-not (Test-Path (Join-Path $work ".git"))) {
    if (Test-Path $work) { throw "Incomplete OBS checkout: rename or remove $work and retry." }
    Run-Native "git" @("clone","--depth","1","--branch",$obsVersion,"--recursive","https://github.com/obsproject/obs-studio.git",$work)
}
$tagCommit = & git -C $work rev-parse "refs/tags/$obsVersion^{commit}"
if ($LASTEXITCODE -ne 0) { throw "OBS tag $obsVersion is missing." }
$headCommit = & git -C $work rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $headCommit -ne $tagCommit) { throw "OBS checkout must be at tag $obsVersion." }
Run-Native "git" @("-C",$work,"submodule","update","--init","--recursive","--depth","1")

# Append an isolated add_subdirectory call to our private checkout.
# No files in the installed OBS directory are touched.
$top = Join-Path $work "CMakeLists.txt"
$marker = "# SHADOWS_INPUT_EXTERNAL_SOURCE"
if (-not (Select-String -Path $top -SimpleMatch $marker -Quiet)) {
    Add-Content -Path $top -Encoding utf8 -Value @'

# SHADOWS_INPUT_EXTERNAL_SOURCE
if(DEFINED SHADOWS_INPUT_SOURCE_DIR)
  add_subdirectory("${SHADOWS_INPUT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/shadows-input-build")
endif()
'@
 } else {
    # Migrate checkouts made by the first development build.
    $topText = Get-Content $top -Raw
    $oldLine = 'add_subdirectory("${SHADOWS_INPUT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/shadows-input-build" EXCLUDE_FROM_ALL)'
    $newLine = 'add_subdirectory("${SHADOWS_INPUT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/shadows-input-build")'
    if ($topText.Contains($oldLine)) { Set-Content -Path $top -Value $topText.Replace($oldLine,$newLine) -Encoding utf8 }
}
# On a runner where VS has moved to a newer release, select the installed
# Visual Studio generator from CMake's advertised list, retaining the v143 toolset.
if (-not $Generator) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio/Installer/vswhere.exe"
    if (Test-Path $vswhere) {
        $installation = (& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json | Out-String) | ConvertFrom-Json
        if ($installation) {
            $major = ([version]$installation[0].installationVersion).Major
            $help = cmake --help | Out-String
            $match = [regex]::Match($help,"(?m)^\s*\*?\s*(Visual Studio $major \d{4})\s*=")
            if ($match.Success) { $Generator = $match.Groups[1].Value }
        }
    }
}
if (-not $Generator) { $Generator = "Visual Studio 18 2026" }
$stage = Join-Path $work "build_x64/shadows-input-package"
Push-Location $work
try {
    Run-Native "cmake" @("--preset","windows-x64","-G",$Generator,"-T",$Toolset,
        "-DENABLE_BROWSER=OFF","-DENABLE_SCRIPTING=OFF","-DENABLE_VST=OFF",
        "-DCMAKE_COMPILE_WARNING_AS_ERROR=OFF",
        "-DSHADOWS_INPUT_SOURCE_DIR=$root","-DSHADOWS_INPUT_PACKAGE_DIR=$stage")
    # The module lives in a nested CMake project. Build its actual generated
    # Visual Studio project rather than asking MSBuild to guess its location.
    $buildDir = Join-Path $work "build_x64"
    $packageProject = Get-ChildItem -LiteralPath $buildDir -Recurse -File -Filter "shadows-input-package.vcxproj" | Select-Object -First 1
    if (-not $packageProject) { throw "CMake did not generate shadows-input-package.vcxproj." }
    $msbuild = $null
    $cacheLine = Select-String -Path (Join-Path $buildDir "CMakeCache.txt") -Pattern '^CMAKE_VS_MSBUILD_COMMAND:[^=]+=(.+)
} finally { Pop-Location }

$dll = Join-Path $stage "shadows-input/shadows-input.dll"
if (-not (Test-Path $dll)) { throw "Plugin DLL not found: $dll" }
New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
Copy-Item (Join-Path $stage "shadows-input") -Destination $OutputDir -Recurse -Force
foreach($f in @("install-windows.ps1","INSTALL.cmd","layout-editor.html","README-RU.md","LICENSE","layouts")){
    Copy-Item (Join-Path $root $f) -Destination $OutputDir -Recurse -Force
}
# Store exact build provenance and plugin checksum in the distribution.
$hash = (Get-FileHash (Join-Path $OutputDir "shadows-input/shadows-input.dll") -Algorithm SHA256).Hash
@{plugin="Shadows Input";plugin_version="1.0.0";obs_version=$obsVersion;obs_commit=$headCommit;architecture="x64";generator=$Generator;toolset=$Toolset;dll_sha256=$hash} |
    ConvertTo-Json | Set-Content (Join-Path $OutputDir "build-info.json") -Encoding utf8
Write-Host "Build complete: $OutputDir"
 | Select-Object -First 1
    if ($cacheLine) { $msbuild = $cacheLine.Matches[0].Groups[1].Value }
    if (-not $msbuild -or -not (Test-Path $msbuild)) {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio/Installer/vswhere.exe"
        $msbuild = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
    }
    if (-not $msbuild -or -not (Test-Path $msbuild)) { throw "Could not locate MSBuild.exe." }
    Run-Native $msbuild @($packageProject.FullName,"/m","/p:Configuration=RelWithDebInfo","/p:Platform=x64","/verbosity:minimal")
} finally { Pop-Location }

$dll = Join-Path $stage "shadows-input/shadows-input.dll"
if (-not (Test-Path $dll)) { throw "Plugin DLL not found: $dll" }
New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
Copy-Item (Join-Path $stage "shadows-input") -Destination $OutputDir -Recurse -Force
foreach($f in @("install-windows.ps1","INSTALL.cmd","layout-editor.html","README-RU.md","LICENSE","layouts")){
    Copy-Item (Join-Path $root $f) -Destination $OutputDir -Recurse -Force
}
# Store exact build provenance and plugin checksum in the distribution.
$hash = (Get-FileHash (Join-Path $OutputDir "shadows-input/shadows-input.dll") -Algorithm SHA256).Hash
@{plugin="Shadows Input";plugin_version="1.0.0";obs_version=$obsVersion;obs_commit=$headCommit;architecture="x64";generator=$Generator;toolset=$Toolset;dll_sha256=$hash} |
    ConvertTo-Json | Set-Content (Join-Path $OutputDir "build-info.json") -Encoding utf8
Write-Host "Build complete: $OutputDir"
