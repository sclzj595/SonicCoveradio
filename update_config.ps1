$yml = Get-Content "g:\GitLocal\lzjGlobalVideo\backend-springboot\src\main\resources\application.yml" -Raw
$yml = $yml -replace 'poll-interval-ms: 1000', "poll-interval-ms: 5000`n    cache:`n      enabled: `$${PLAY_SYNC_CACHE_ENABLED:false}`"
Set-Content "g:\GitLocal\lzjGlobalVideo\backend-springboot\src\main\resources\application.yml" -Value $yml -Encoding UTF8
