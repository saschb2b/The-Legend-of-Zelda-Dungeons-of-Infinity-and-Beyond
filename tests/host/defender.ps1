# Read-only inspection of a Windows build on an ephemeral GitHub runner. Never start the sample.
param([Parameter(Mandatory)][string]$Directory)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $Directory).Path
$base = 'Dungeons-of-Infinity-and-Beyond-Windows'
$setup = Join-Path $root "$base-Setup.exe"
$zip = Join-Path $root "$base.zip"
$game = 'Dungeons of Infinity and Beyond.exe'
$sdk = 'EOSSDK-Win64-Shipping.dll'
$work = Join-Path $env:RUNNER_TEMP ("inspect-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
$scanner = Join-Path $env:ProgramFiles 'Windows Defender\MpCmdRun.exe'
$platform = Join-Path $env:ProgramData 'Microsoft\Windows Defender\Platform'
if (Test-Path $platform) {
    $latest = Get-ChildItem "$platform\*\MpCmdRun.exe" | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($latest) { $scanner = $latest.FullName }
}
if (!(Test-Path $scanner)) { throw 'Microsoft Defender is unavailable' }
& $scanner -SignatureUpdate -MMPC
if ($LASTEXITCODE -ne 0) { throw 'Defender could not refresh its security intelligence' }
$status = Get-MpComputerStatus
if (!$status.AMServiceEnabled -or !$status.AntivirusEnabled -or !$status.AntivirusSignatureVersion -or
    $status.AntivirusSignatureAge -gt 1) { throw 'Defender is unavailable or out of date' }
Write-Host "Defender engine $($status.AMEngineVersion), definitions $($status.AntivirusSignatureVersion)"

# This diagnostic mode checks archives and paths otherwise excluded by the runner image.
# It returns findings in the output. It does not change Windows settings or real-time protection.
function Inspect-File([string]$Path) {
    $name = Split-Path $Path -Leaf
    $hash = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    Write-Host "$name SHA256 $hash"
    $lines = & $scanner -Scan -ScanType 3 -File $Path -DisableRemediation 2>&1
    $result = $LASTEXITCODE
    $lines | ForEach-Object { Write-Host "Defender: $_" }
    if ($result -ne 0 -or !($lines -match 'found no threats') -or
        (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $hash) {
        throw "No clean scan for $name (exit $result)"
    }
}

# Check the payload separately too, even if an outer archive was flagged.
$failed = @()
foreach ($path in @($setup, $zip)) {
    try { Inspect-File $path } catch { $failed += $_.Exception.Message }
}
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    foreach ($name in @($game, $sdk)) {
        $path = Join-Path $work $name
        $entry = $archive.GetEntry($name)
        if (!$entry -or $entry.Length -gt 256MB) { throw "Missing or unexpected $name" }
        [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $path)
        try { Inspect-File $path } catch { $failed += $_.Exception.Message }
    }
} finally {
    $archive.Dispose()
}
if ($failed.Count) { throw ($failed -join [Environment]::NewLine) }
Write-Host 'Four completed Defender scans. No detection in this build with these definitions.'
