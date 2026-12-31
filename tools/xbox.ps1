# Called by xbox.py on a Windows machine with VS 2022 and the UWP tools.
param($Work, $GameVersion, $PackageVersion, $Publisher, $Compiler, $Python)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$root = (Get-Location).Path
$port = "$Work\port"
$built = "$Work\built"
$stage = "$Work\app"

# Use the Store ABI, including the UWP CRT. Never fall back to desktop libraries.
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio 2022 with the UWP C++ tools.' }
$bat = "$vs\VC\Auxiliary\Build\vcvarsall.bat"
& cmd.exe /d /c "`"$bat`" x64 store >nul && set" | ForEach-Object {
    if ($_ -match '^([^=]+)=(.*)$') { Set-Item -LiteralPath "Env:$($Matches[1])" -Value $Matches[2] }
}
if ($env:VSCMD_ARG_app_plat -ne 'UWP') { throw 'Could not load the UWP build environment.' }
$runtime = 'Microsoft.VCLibs.x64.14.00.appx'
$library = Join-Path $env:ExtensionSdkDir "Microsoft.VCLibs\14.0\Appx\Retail\x64\$runtime"
Copy-Item -LiteralPath $library -Destination "$Work\$runtime"
& $Python -X utf8 "$port\tools\construir.py" --juego $root --llvm "$Work\$Compiler" --sdl "$Work\sdl\x64" --sale $built --version $GameVersion

# Stage an explicit list. The original, user files and signing keys never go into the package.
New-Item -Type Directory "$stage\Mosaicos", "$stage\licencias", "$Work\registros" | Out-Null
Copy-Item -LiteralPath "$built\beyond.exe", "$Work\sdl\x64\bin\SDL2.dll" -Destination $stage
foreach ($file in 'opengl32.dll', 'libgallium_wgl.dll', 'z-1.dll', 'dxil.dll') {
    Copy-Item -LiteralPath "$Work\mesa\x64\bin\$file" -Destination $stage
}
Copy-Item -LiteralPath "$port\package\datos" -Destination $stage -Recurse
Copy-Item -LiteralPath "$root\LICENSE" -Destination "$stage\LICENSE.txt"
Copy-Item -Path "$root\platforms\licenses\*.txt", "$Work\sdl\lic\SDL-LICENSE.txt", "$Work\mesa\lic\MESA-LICENSE.rst", "$Work\mesa\lic\DXIL-LICENSE.txt", "$root\docs\XBOX.txt" -Destination "$stage\licencias"
& "$port\tools\imagenes.ps1" -Paquete $stage
# Use the game's own title on the wide tile and loading screen.
$logo = [Drawing.Image]::FromFile("$root\game\setup\title.png")
foreach ($file in 'Wide310x150Logo.png', 'SplashScreen.png') {
    $width = if ($file -eq 'SplashScreen.png') { 1240 } else { 620 }
    $height = [int]($width * 150 / 310)
    $image = [Drawing.Bitmap]::new($width, $height)
    $draw = [Drawing.Graphics]::FromImage($image)
    $draw.Clear([Drawing.Color]::FromArgb(16, 22, 48))
    $draw.InterpolationMode = 'HighQualityBicubic'
    $draw.DrawImage($logo, [int]($width/62), [int]($height * 0.045), [int]($width * 60/62), [int]($height * 0.91))
    $image.Save("$stage\Mosaicos\$file", [Drawing.Imaging.ImageFormat]::Png)
    $draw.Dispose()
    $image.Dispose()
}
$logo.Dispose()

[xml]$manifest = Get-Content -LiteralPath "$port\package\Package.appxmanifest" -Raw
$manifest.Package.Identity.Name = 'DungeonsOfInfinityAndBeyond'
$manifest.Package.Identity.Publisher = $Publisher
$manifest.Package.Identity.Version = $PackageVersion
$manifest.Package.Properties.PublisherDisplayName = 'Dungeons of Infinity and Beyond'
# First start gets the original from PortMaster. No inbound or private network access.
$network = $manifest.CreateElement('Capability', $manifest.DocumentElement.NamespaceURI)
$network.SetAttribute('Name', 'internetClient')
$null = $manifest.Package.Capabilities.AppendChild($network)
$manifest.Save("$stage\AppxManifest.xml")
& makeappx.exe pack /o /h SHA256 /d $stage /p "$Work\Beyond.msix"

# Developer Mode accepts a test signature. A stable publisher and package name keep LocalState across upgrades.
$cert = New-SelfSignedCertificate -Type Custom -Subject $Publisher -KeyUsage DigitalSignature -KeyExportPolicy NonExportable -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddYears(5) -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3','2.5.29.19={text}')
try {
    & signtool.exe sign /fd SHA256 /sha1 $cert.Thumbprint "$Work\Beyond.msix"
    & makeappx.exe unpack /o /p "$Work\Beyond.msix" /d "$Work\verified"
    if ((Get-FileHash "$Work\verified\beyond.exe").Hash -ne (Get-FileHash "$built\beyond.exe").Hash) {
        throw 'The packaged program differs from this build.'
    }
} finally {
    Remove-Item -LiteralPath $cert.PSPath -DeleteKey
}
