# Run only from the separate preview folder produced by Install-Preview.ps1.
$ErrorActionPreference = 'Stop'
if (Get-Process larp,vodka -ErrorAction SilentlyContinue) { throw 'Exit LMB and Vodka before launching.' }
if ($env:LARP_CONFIG -or $env:LARP_MODS_DIR) { throw 'Use a clean PowerShell session without LARP_CONFIG or LARP_MODS_DIR.' }
$game = Get-Content -LiteralPath "$PSScriptRoot\game.txt" -First 1
$bin = "$PSScriptRoot\runtime\bin"
$mods = "$PSScriptRoot\runtime\mods"
$env:LARP_DATA_DIR = "$PSScriptRoot\data"
foreach ($dir in "$PSScriptRoot\runtime",$env:LARP_DATA_DIR) {
    if (((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        (Get-ChildItem -LiteralPath $dir -Recurse -Force -Attributes ReparsePoint)) { throw 'Unexpected link in preview.' }
}
foreach ($file in 'ViceHook.dll','vicerpf_mods.dll','MoreOutfits.asi','WardrobePages.asi',
        'rpf\pack\story000\story000_script.rpf','loose\twocar-garages\story000\data\itemdatabase\catalog_sp.rpf',
        'loose\moreoutfits\story000\data\itemdatabase\catalog_shop_sp.rpf',
        'loose\moreoutfits\story000\data\itemdatabase\catalog_price_sp.rpf',
        'loose\moreoutfits\story000\data\itemdatabase\catalog_unlocks_sp.zmt') {
    if (!(Test-Path -LiteralPath "$mods\$file" -PathType Leaf)) { throw "Incomplete preview. Missing $file" }
}
if ((Get-FileHash -LiteralPath "$game\game_scarlett_master.exe").Hash -ne 'e95020b2fa4a721db3df59fdecf75621730ac559d8835252f6c3b658d5a08993') { throw 'Unsupported game version.' }
if ((Get-FileHash -LiteralPath "$bin\larp.exe").Hash -ne 'b5c223483973cadf346830588501bda7d236e008aa8fbc70b55db7ea39efda3d') { throw 'Unsupported LMB version.' }
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
foreach ($log in 'MoreOutfits','ViceHook') {
    if (Test-Path -LiteralPath "$mods\$log.log") { Rename-Item -LiteralPath "$mods\$log.log" -NewName "$log-$stamp.log" }
}
$env:LARP_SHADER_REPLACE = "$bin\shader-replace"
Write-Output "Playing on the preview copy at $env:LARP_DATA_DIR"
$proc = Start-Process -FilePath "$bin\larp.exe" -ArgumentList 'run',('"{0}\game_scarlett_master.exe"' -f $game),'--console','series-s','--execute' -WorkingDirectory $game -RedirectStandardError "$PSScriptRoot\$stamp.log" -RedirectStandardOutput "$PSScriptRoot\$stamp.out.txt" -PassThru -NoNewWindow
while (!$proc.WaitForExit(1000)) {
    if (!(Test-Path -LiteralPath "$mods\MoreOutfits.log")) { continue }
    $status = Get-Content -LiteralPath "$mods\MoreOutfits.log" -Raw
    if ($status -match 'MoreOutfits STOP') { Write-Warning 'Initialization failed. Exit without saving.'; break }
    if ($status -match 'ACTIVE 31 -> 53') { Write-Output 'Wardrobe registry active.'; break }
}
$proc.WaitForExit()
