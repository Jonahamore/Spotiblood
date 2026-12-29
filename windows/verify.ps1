param([switch]$Network)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path (Join-Path $PSScriptRoot '..\out\Spotiblood.exe')).Path
$modes = @('--test','--smoke','--snap','--test-tray')
if ($Network) { $modes += '--check-network' }
$modes += @('--bench') * 9
foreach ($mode in $modes) {
    $p = Start-Process -FilePath $exe -ArgumentList $mode -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru -Wait
    if ($p.ExitCode -ne 0) { throw "$mode failed ($($p.ExitCode)). See test-output." }
}
Get-Content -LiteralPath (Join-Path $PSScriptRoot 'test-output\tests.txt'),(Join-Path $PSScriptRoot 'test-output\smoke.txt')
$lines = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'test-output\bench.csv') -Tail 9
$ms = $lines | ForEach-Object { [double]($_.Split(',')[0]) } | Sort-Object
"Median time to first frame (ms) = $($ms[4])"
