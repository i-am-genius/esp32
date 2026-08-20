$ErrorActionPreference = 'Stop'

$webServer = Get-Content -Raw -LiteralPath "$PSScriptRoot\..\src\web_server.cpp"
$requiredPatterns = @(
  'server\.on\s*\(\s*"/stream"',
  'multipart/x-mixed-replace; boundary=frame',
  'takeStreamPhoto\s*\(',
  '<img src=''/stream'''
)

foreach ($pattern in $requiredPatterns) {
  if ($webServer -notmatch $pattern) {
    throw "Missing stream contract: $pattern"
  }
}

'PASS: MJPEG stream route and preview are present.'
