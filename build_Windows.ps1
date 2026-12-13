param(
    [switch]$Zip,
    [switch]$InstallDependencies,
    [string]$MsysRoot = 'C:\msys64',
    [string]$InnoCompiler = $env:INNO_SETUP_COMPILER
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$Bash = Join-Path $MsysRoot 'usr\bin\bash.exe'
if (-not (Test-Path $Bash)) { throw 'Install MSYS2 first, or pass -MsysRoot.' }
if (-not $InnoCompiler) {
    $Command = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($Command) { $InnoCompiler = $Command.Source }
    else {
        $InnoCompiler = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") |
            Where-Object { Test-Path $_ } | Select-Object -First 1
    }
}
if (-not $InnoCompiler -or -not (Test-Path $InnoCompiler)) {
    throw 'Install Inno Setup 6.3+ or pass -InnoCompiler C:\path\ISCC.exe.'
}
function Quote-Bash([string]$Value) { return "'" + $Value.Replace("'", "'\''") + "'" }
function Convert-ToMsysPath([string]$Value) {
    $Result = & $Bash -lc ('cygpath -u -- ' + (Quote-Bash $Value))
    if ($LASTEXITCODE -ne 0 -or -not $Result) { throw "Cannot convert path: $Value" }
    return (($Result -join "`n").Trim())
}
if ($InstallDependencies) {
    & $Bash -lc 'pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja'
    if ($LASTEXITCODE -ne 0) { throw 'MSYS2 dependency installation failed. Update MSYS2 first.' }
}
$UnixRoot = Convert-ToMsysPath $Root
$BuildCommand = 'bash ' + (Quote-Bash "$UnixRoot/packaging/build-windows.sh") + ' ' + (Quote-Bash $UnixRoot)
& $Bash -lc $BuildCommand
if ($LASTEXITCODE -ne 0) { throw 'Windows compilation or runtime staging failed.' }
$Stage = Join-Path $Root 'out\windows-stage'
$Version = (Get-Content (Join-Path $Root 'out\build\windows-package\package-version.txt') -Raw).Trim()
if ($Version -notmatch '^\d+(\.\d+){1,3}$') { throw 'Invalid project version' }
$Output = Join-Path $Root 'installers'
New-Item -ItemType Directory -Force $Output | Out-Null
& $InnoCompiler "/DMyAppVersion=$Version" "/DSourceDir=$Stage" "/DOutputDir=$Output" (Join-Path $Root 'packaging\CircuitDreams.iss')
if ($LASTEXITCODE -ne 0) { throw 'Inno Setup compilation failed.' }
$Installer = Join-Path $Output "CircuitDreams-$Version-Windows-x86_64-Setup.exe"
if (-not (Test-Path $Installer)) { throw 'Installer output is missing' }
if ($Zip) {
    # Portable ZIP: executable and its dependent DLLs remain together in bin.
    Compress-Archive -Path "$Stage\*" -DestinationPath (Join-Path $Output "CircuitDreams-$Version-Windows-x86_64.zip") -Force
}
$Lines = Get-ChildItem $Output -File | Where-Object { $_.Extension -in '.exe', '.zip', '.deb', '.AppImage' } |
    Sort-Object Name | ForEach-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant() + '  ' + $_.Name }
$Lines | Set-Content (Join-Path $Output 'SHA256SUMS') -Encoding Ascii
Write-Host "Created: $Installer"
