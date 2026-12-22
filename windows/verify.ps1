param([string]$File, [string]$Sum, [string]$Name)
# Sum is either the expected SHA-256 itself or the URL of a checksum file
$ErrorActionPreference = 'Stop'
$hex = '\b[0-9a-fA-F]{64}\b'
if ($Sum -notmatch '^[0-9a-fA-F]{64}$') {
  $tmp = "$File.sha256"
  curl.exe -L --fail --silent --show-error -o $tmp $Sum
  $lines = @(Get-Content $tmp)
  Remove-Item $tmp
  if ($Name) { $lines = @($lines | Where-Object { $_ -match ('\s\*?' + [regex]::Escape($Name) + '\s*$') }) }
  $m = $lines | Select-String -Pattern $hex | Select-Object -First 1
  if (-not $m) { Write-Output "No checksum found for $File"; exit 1 }
  $Sum = $m.Matches[0].Value
}
if ((Get-FileHash -Algorithm SHA256 $File).Hash -ne $Sum) { Write-Output "SHA-256 mismatch: $File"; exit 1 }
