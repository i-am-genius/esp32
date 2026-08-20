$ErrorActionPreference = 'Stop'

$sourceFiles = Get-ChildItem -LiteralPath "$PSScriptRoot\..\src" -Filter '*.cpp'
$sourceText = ($sourceFiles | ForEach-Object {
  Get-Content -Raw -LiteralPath $_.FullName
}) -join "`n"
$configText = Get-Content -Raw -LiteralPath "$PSScriptRoot\..\src\config.h"

if ($sourceText -match 'LED_ON\s*\(' -or
    $sourceText -match 'digitalWrite\s*\(\s*LED_PIN\s*,\s*HIGH\s*\)' -or
    $configText -match '#define\s+LED_ON') {
  throw 'GPIO4 still has a runtime path that drives it HIGH.'
}

'PASS: GPIO4 has no HIGH path.'
