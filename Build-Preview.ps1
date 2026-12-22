# Local build only. Neither a live mods directory nor save data is an output.
param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$ViceRpf,
    [string]$GarageCatalog,
    [Parameter(Mandatory)][string]$Output
)
$ErrorActionPreference = 'Stop'
$Game = (Resolve-Path -LiteralPath $Game).Path
$ViceRpf = (Resolve-Path -LiteralPath $ViceRpf).Path
$garageArgs = @()
$auditArgs = @('--standalone')
if ($GarageCatalog) {
    $garageArgs = @('--garage', (Resolve-Path -LiteralPath $GarageCatalog).Path)
    $auditArgs = @()
}
$Output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
if ((Test-Path -LiteralPath $Output) -or $Output.StartsWith($Game.TrimEnd('\') + '\',[StringComparison]::OrdinalIgnoreCase)) {
    throw 'Choose an unused folder outside the game.'
}
$exe = Join-Path $Game 'game_scarlett_master.exe'
if ((Get-FileHash -LiteralPath $exe).Hash -ne 'e95020b2fa4a721db3df59fdecf75621730ac559d8835252f6c3b658d5a08993') {
    throw 'This preview supports story 1.0.2.1 only.'
}
New-Item -ItemType Directory -Path $Output | Out-Null
$archives = Join-Path $Output 'archives'
$tools = Join-Path $PSScriptRoot 'tools'
python -B -u "$tools\test_build.py" $ViceRpf $archives --game $Game @garageArgs
if ($LASTEXITCODE) { throw 'Archive build failed.' }
$core = Join-Path $Output 'core'
New-Item -ItemType Directory -Path $core | Out-Null
Copy-Item -LiteralPath "$archives\rpf" -Destination $core -Recurse
Copy-Item -LiteralPath "$PSScriptRoot\build\MoreOutfits.asi","$PSScriptRoot\INSTALL-TEST.md" -Destination $core
foreach ($name in 'catalog_sp','catalog_shop_sp','catalog_price_sp') {
    $folder = if ($name -eq 'catalog_sp') { 'twocar-garages' } else { 'moreoutfits' }
    $target = "$core\loose\$folder\story000\data\itemdatabase"
    New-Item -ItemType Directory -Force -Path $target | Out-Null
    Copy-Item -LiteralPath "$archives\loose\story000\data\itemdatabase\$name.rpf" -Destination $target
}
python -B -u "$tools\audit_package.py" $ViceRpf $Game $core $Output @auditArgs
if ($LASTEXITCODE) { throw 'Package audit failed. Do not use this build.' }
$extras = Join-Path $Output 'experiments'
New-Item -ItemType Directory -Path $extras | Out-Null
Copy-Item -LiteralPath "$PSScriptRoot\build\WardrobePages.asi" -Destination $extras
& $ViceRpf extract "$Game\pack\story000\story000.rpf" -p data/itemdatabase/catalog_unlocks_sp.zmt -o "$Output\original" --exe $exe
if ($LASTEXITCODE) { throw 'Could not read the original unlock table.' }
python -B "$tools\unlock_probe.py" "$Output\original\story000.rpf\data\itemdatabase\catalog_unlocks_sp.zmt" "$extras\loose\moreoutfits\story000\data\itemdatabase\catalog_unlocks_sp.zmt"
if ($LASTEXITCODE) { throw 'Unlock table check failed.' }
Write-Output "Verified local preview in $Output. No game files or saves were installed."
