param([string]$PackageDir=$PSScriptRoot,[string]$PortableObsRoot="")
$ErrorActionPreference="Stop"
if (Get-Process obs64 -ErrorAction SilentlyContinue) { throw "Close OBS Studio before installation." }
$src=Join-Path $PackageDir "shadows-input"
$dll=Join-Path $src "shadows-input.dll"
$meta=Join-Path $PackageDir "build-info.json"
if (-not (Test-Path $dll) -or -not (Test-Path $meta)) { throw "Compiled OBS 33.0.3 package missing. Run BUILD.cmd or download the CI artifact first." }
$m=Get-Content $meta -Raw | ConvertFrom-Json
if ($m.obs_version -ne "33.0.3" -or $m.architecture -ne "x64") { throw "Wrong target version or architecture." }
if ((Get-FileHash $dll -Algorithm SHA256).Hash -ne $m.dll_sha256) { throw "Plugin checksum mismatch." }
if ($PortableObsRoot) {
    $base=[System.IO.Path]::GetFullPath($PortableObsRoot)
    if (-not (Test-Path (Join-Path $base "bin/64bit/obs64.exe"))) { throw "Portable OBS executable not found." }
    $dst=Join-Path $base "plugins/shadows-input"
} else {
    $dst=Join-Path $env:ProgramData "obs-studio/plugins/shadows-input"
}
New-Item -ItemType Directory -Path $dst -Force | Out-Null
Copy-Item $dll -Destination $dst -Force
Copy-Item (Join-Path $src "data") -Destination $dst -Recurse -Force
Write-Host "Installed: $dst"
Write-Host "Open OBS Studio 33.0.3 -> Sources -> + -> Shadows Input."

