# Install only to a new, separate LMB runtime with its own verified profile copy.
param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$Lmb,
    [Parameter(Mandatory)][string]$Data,
    [Parameter(Mandatory)][string]$Built,
    [Parameter(Mandatory)][string]$Destination
)
$ErrorActionPreference = 'Stop'
if (Get-Process larp,vodka -ErrorAction SilentlyContinue) { throw 'Exit LMB and Vodka before copying saves.' }
$Game = (Resolve-Path -LiteralPath $Game).Path
$Lmb = (Resolve-Path -LiteralPath $Lmb).Path
$Data = (Resolve-Path -LiteralPath $Data).Path
$Built = (Resolve-Path -LiteralPath $Built).Path
$Destination = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Destination)
if (Test-Path -LiteralPath $Destination) { throw 'Choose a new location for the preview.' }
foreach ($root in $Game,$Lmb,$Data,$Built) {
    if ($Destination.StartsWith($root.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)) { throw 'Keep the preview outside the input folders.' }
}
foreach ($dir in "$Lmb\bin",$Data,"$Built\core","$Built\experiments") {
    if (((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        (Get-ChildItem -LiteralPath $dir -Force -Recurse -Attributes ReparsePoint)) { throw "Unexpected link in $dir" }
}
if ((Get-FileHash -LiteralPath "$Game\game_scarlett_master.exe").Hash -ne 'e95020b2fa4a721db3df59fdecf75621730ac559d8835252f6c3b658d5a08993') { throw 'Expected game build 1.0.2.1.' }
if ((Get-FileHash -LiteralPath "$Lmb\bin\larp.exe").Hash -ne 'b5c223483973cadf346830588501bda7d236e008aa8fbc70b55db7ea39efda3d') { throw 'Expected LMB 0.8.1.' }
if ((Test-Path "$Lmb\bin\xinput1_4.dll") -or (Test-Path "$Lmb\bin\vise_core.dll")) { throw 'Select a standalone LMB copy without VISE.' }
if (!(Get-ChildItem -LiteralPath $Data -Directory | Where-Object { Test-Path -LiteralPath "$($_.FullName)\saves" })) { throw 'Select the data folder containing your account folder.' }
$files = @('MoreOutfits.asi','WardrobePages.asi','rpf\pack\story000\story000_script.rpf',
    'loose\twocar-garages\story000\data\itemdatabase\catalog_sp.rpf',
    'loose\moreoutfits\story000\data\itemdatabase\catalog_shop_sp.rpf',
    'loose\moreoutfits\story000\data\itemdatabase\catalog_price_sp.rpf',
    'loose\moreoutfits\story000\data\itemdatabase\catalog_unlocks_sp.zmt')
$inputs = @{}
foreach ($file in $files) {
    $part = if ($file -eq 'WardrobePages.asi' -or $file.EndsWith('.zmt')) { 'experiments' } else { 'core' }
    $inputs[$file] = "$Built\$part\$file"
}
foreach ($dll in 'ViceHook.dll','vicerpf_mods.dll') { $inputs[$dll] = "$Lmb\mods\$dll" }
foreach ($source in $inputs.Values) { if (!(Test-Path -LiteralPath $source -PathType Leaf)) { throw "Missing $source" } }
foreach ($plugin in 'MoreOutfits.asi','WardrobePages.asi') {
    if ((Get-FileHash -LiteralPath $inputs[$plugin]).Hash -ne (Get-FileHash -LiteralPath "$PSScriptRoot\build\$plugin").Hash) { throw "Wrong plugin $plugin" }
}
New-Item -ItemType Directory -Path $Destination | Out-Null
function Copy-PreviewTree([string]$From,[string]$To) {
    Copy-Item -LiteralPath $From -Destination $To -Recurse -Force
    foreach ($file in Get-ChildItem -LiteralPath $From -Recurse -File -Force) {
        $copy = $To + $file.FullName.Substring($From.Length)
        if ((Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath $copy).Hash) { throw "Copy failed for $copy" }
    }
}
New-Item -ItemType Directory -Path "$Destination\runtime" | Out-Null
Copy-PreviewTree "$Lmb\bin" "$Destination\runtime\bin"
Copy-PreviewTree $Data "$Destination\data"
foreach ($file in $inputs.Keys) {
    $to = "$Destination\runtime\mods\$file"
    New-Item -ItemType Directory -Path (Split-Path $to) -Force | Out-Null
    Copy-Item -LiteralPath $inputs[$file] -Destination $to
    if ((Get-FileHash -LiteralPath $to).Hash -ne (Get-FileHash -LiteralPath $inputs[$file]).Hash) { throw "Copy failed for $file" }
}
Set-Content -LiteralPath "$Destination\game.txt" -Value $Game -Encoding UTF8
Copy-Item -LiteralPath "$PSScriptRoot\Play-Preview.ps1" -Destination $Destination
Write-Output "Installed in $Destination. Use Play-Preview.ps1 there. Your original data and game are unchanged."
